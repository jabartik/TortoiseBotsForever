// Standalone test of the `.bot dungeon` rule and catalogue (forever/src/host/player/TbDungeonTelePure.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I forever/src forever/tools/test_dungeon_tele.cpp -o /tmp/test_dungeon_tele && /tmp/test_dungeon_tele
#include "host/player/TbDungeonTelePure.h"

#include <cstdio>
#include <initializer_list>
#include <iterator>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace d = TortoiseBots::dtele;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

namespace
{
d::Dungeon const* Row(std::string_view key)
{
    for (d::Dungeon const& row : d::kDungeons)
        if (std::string_view(row.key) == key)
            return &row;
    return nullptr;
}

// One trip's order, played pass by pass: what each bot looks like, and what the summon answers when it is asked.
struct Play
{
    std::unordered_map<int, d::BotLook> looks;
    std::unordered_map<int, d::BotBring> answers;
    std::unordered_map<int, int> asked;
    std::vector<d::Pending<int>> pending;
    d::Outcome out;

    void Add(int id, char const* name, d::BotLook look, d::BotBring answer = { true, "", "", false, false })
    {
        pending.push_back({ id, name });
        looks[id] = look;
        answers[id] = answer;
    }
    void Pass(d::CallerPlace place = d::CallerPlace::Entrance, bool waitOver = false,
        d::CallerState state = d::CallerState::Ready)
    {
        d::TripPass(pending, out, place, waitOver, state, [this](int id) { return looks[id]; },
            [this](int id) { ++asked[id]; return answers[id]; });
    }
};

d::BotLook Far() { return d::BotLook{ true, false, false, true, false }; }
d::BotLook Loading() { return d::BotLook{ true, true, false, true, false }; }

// A caller on an enabled server with a full, well-composed group and no wait.
d::Facts Ready()
{
    d::Facts f;
    f.enabled = true;
    f.minGroup = 5;
    f.group = d::Composition{ 5, 1, 1, 3 };
    return f;
}
}

int main()
{
    // Every key and alias word belongs to one row: a word that names two rows cannot be looked up unambiguously.
    // case: catalogue_keys_and_aliases_are_unique_across_rows
    {
        std::unordered_map<std::string, std::size_t> owner;
        bool unique = true;
        for (std::size_t i = 0; i < std::size(d::kDungeons); ++i)
        {
            d::Dungeon const& row = d::kDungeons[i];
            std::string const words = std::string(row.key) + " " + row.aliases;
            std::size_t pos = 0;
            while (pos < words.size())
            {
                std::size_t const end = words.find(' ', pos);
                std::string const word = words.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
                pos = end == std::string::npos ? words.size() : end + 1;
                if (word.empty())
                    continue;
                auto const [it, inserted] = owner.emplace(word, i);
                if (!inserted && it->second != i)
                {
                    unique = false;
                    std::printf("FAIL duplicate catalogue word '%s' in rows '%s' and '%s'\n", word.c_str(),
                        d::kDungeons[it->second].key, row.key);
                }
            }
        }
        CHECK(unique);
    }

    // Find resolves the key, an alias, both folded spellings of the display name, the map id and a unique prefix.
    // case: find_by_key_alias_name_map_and_prefix
    {
        CHECK(Row("zf") != nullptr);
        CHECK(Row("dm") != nullptr);
        CHECK(Row("rfc") != nullptr);
        CHECK(Row("brd") != nullptr);
        CHECK(d::Find("zf") == Row("zf"));
        CHECK(d::Find("ZF") == Row("zf"));
        CHECK(d::Find("farrak") == Row("zf"));
        CHECK(d::Find("vc") == Row("dm"));
        CHECK(d::Find("ragefire") == Row("rfc"));
        CHECK(d::Find("Zul'Farrak") == Row("zf"));
        CHECK(d::Find("zul farrak") == Row("zf"));
        CHECK(d::Find("The Deadmines") == Row("dm"));
        CHECK(d::Find("209") == Row("zf"));
        CHECK(d::Find("389") == Row("rfc"));
        CHECK(d::Find("0209") == Row("zf"));
        CHECK(d::Find("zulf") == Row("zf"));
        CHECK(d::Find("zul f") == Row("zf"));
        CHECK(d::Find("br") == Row("brd"));
    }

    // Nothing, an unknown word, an unknown map id, and a prefix naming two rows all answer nullptr.
    // case: find_unknown_and_ambiguous_prefix
    {
        CHECK(d::Find("zul") == nullptr);
        CHECK(d::Find("aq") == nullptr);
        CHECK(d::Find("ruin") == nullptr);
        CHECK(d::Find("d") == nullptr);
        CHECK(d::Find("no-such-dungeon") == nullptr);
        CHECK(d::Find("") == nullptr);
        CHECK(d::Find("99999") == nullptr);
    }

    // A list row names the key, level band, kind, landing and display name.
    // case: list_line_format
    {
        CHECK(d::ListLine(*Row("rfc")) == "TortoiseBots: dungeon list: rfc 13 18 dungeon stone Ragefire Chasm");
        CHECK(d::ListLine(*Row("aq20")) == "TortoiseBots: dungeon list: aq20 60 60 raid entrance Ruins of Ahn'Qiraj");
        CHECK(d::ListLine(*Row("lordaeron")) == "TortoiseBots: dungeon list: lordaeron 0 0 dungeon entrance Ruins of Lordaeron");
        d::Dungeon row;
        row.key = "test";
        row.name = "Test Hall";
        row.minLevel = 1;
        row.maxLevel = 9;
        row.raid = true;
        row.stone = 1;
        CHECK(d::ListLine(row) == "TortoiseBots: dungeon list: test 1 9 raid stone Test Hall");
    }

    // Every refusal comes in the order the player is told: switch, caller state, battleground, group size, roles, wait.
    // case: decide_refusal_order
    {
        d::Facts f = Ready();
        f.enabled = false;
        f.inCombat = true;
        f.dead = true;
        f.inFlight = true;
        f.teleporting = true;
        f.inBattleground = true;
        f.group = d::Composition{};
        f.cooldownLeftS = 30;
        CHECK(d::Decide(f) == d::Refusal::Disabled);

        f.enabled = true;
        CHECK(d::Decide(f) == d::Refusal::InCombat);

        f.inCombat = false;
        CHECK(d::Decide(f) == d::Refusal::Dead);

        f.dead = false;
        CHECK(d::Decide(f) == d::Refusal::InFlight);

        f.inFlight = false;
        CHECK(d::Decide(f) == d::Refusal::Teleporting);

        f.teleporting = false;
        CHECK(d::Decide(f) == d::Refusal::Battleground);

        f.inBattleground = false;
        CHECK(d::Decide(f) == d::Refusal::GroupTooSmall);

        f.group = d::Composition{ 5, 0, 0, 5 };
        CHECK(d::Decide(f) == d::Refusal::GroupRoles);

        f.group = d::Composition{ 5, 1, 0, 4 };
        CHECK(d::Decide(f) == d::Refusal::GroupRoles);

        f.group = d::Composition{ 5, 0, 1, 4 };
        CHECK(d::Decide(f) == d::Refusal::GroupRoles);

        f.group = d::Composition{ 5, 1, 1, 2 };
        CHECK(d::Decide(f) == d::Refusal::GroupRoles);

        f.group = d::Composition{ 5, 1, 1, 3 };
        CHECK(d::Decide(f) == d::Refusal::OnCooldown);

        f.cooldownLeftS = 0;
        CHECK(d::Decide(f) == d::Refusal::None);
    }

    // One member's role: what the player named, else his talents (a holy priest who ticked nothing heals), tank before
    // healer before damage. Five members with one tank and one healer pass, and so do forty with four and ten.
    // case: member_role_named_else_built
    {
        CHECK(d::MemberRoleBit(0, 2) == 2);
        CHECK(d::MemberRoleBit(0, 1) == 1);
        CHECK(d::MemberRoleBit(4, 2) == 4);
        CHECK(d::MemberRoleBit(0, 6) == 2);
        CHECK(d::MemberRoleBit(0, 0) == 4);
        d::Facts f = Ready();
        f.group = d::Composition{ 5, 1, 1, 3 };
        CHECK(d::Decide(f) == d::Refusal::None);
        f.group = d::Composition{ 40, 4, 10, 26 };
        CHECK(d::Decide(f) == d::Refusal::None);
    }

    // The group threshold and the role mix can each be turned off; zero members is allowed when both are off.
    // case: group_threshold_and_roles
    {
        d::Facts f = Ready();
        f.group = d::Composition{ 4, 0, 0, 4 };
        CHECK(d::Decide(f) == d::Refusal::GroupTooSmall);

        f.minGroup = 4;
        CHECK(d::Decide(f) == d::Refusal::GroupRoles);

        f.requireRoles = false;
        CHECK(d::Decide(f) == d::Refusal::None);

        f.minGroup = 5;
        CHECK(d::Decide(f) == d::Refusal::GroupTooSmall);

        f.minGroup = 0;
        f.group = d::Composition{};
        CHECK(d::Decide(f) == d::Refusal::None);

        f.requireRoles = true;
        CHECK(d::Decide(f) == d::Refusal::GroupRoles);
    }

    // A GameMaster skips the switch, the group rules and the wait, never the caller's own state rules.
    // case: gm_exemptions_keep_state_rules
    {
        d::Facts f = Ready();
        f.gm = true;
        f.enabled = false;
        f.group = d::Composition{};
        f.minGroup = 5;
        f.requireRoles = true;
        f.cooldownLeftS = 120;
        CHECK(d::Decide(f) == d::Refusal::None);

        f.inCombat = true;
        CHECK(d::Decide(f) == d::Refusal::InCombat);

        f.inCombat = false;
        f.dead = true;
        CHECK(d::Decide(f) == d::Refusal::Dead);

        f.dead = false;
        f.inFlight = true;
        CHECK(d::Decide(f) == d::Refusal::InFlight);

        f.inFlight = false;
        f.teleporting = true;
        CHECK(d::Decide(f) == d::Refusal::Teleporting);

        f.teleporting = false;
        f.inBattleground = true;
        CHECK(d::Decide(f) == d::Refusal::Battleground);

        f.inBattleground = false;
        CHECK(d::Decide(f) == d::Refusal::None);
    }

    // The wait is whole seconds rounded up from the remaining milliseconds; zero, an unset stamp or an expired wait is 0.
    // case: cooldown_left_edges
    {
        CHECK(d::CooldownLeft(1000, 500, 0) == 0);
        CHECK(d::CooldownLeft(1000, 0, 60) == 0);
        CHECK(d::CooldownLeft(999, 1000, 60) == 0);
        CHECK(d::CooldownLeft(1000, 1000, 60) == 60);
        CHECK(d::CooldownLeft(1001, 1000, 60) == 60);
        CHECK(d::CooldownLeft(2500, 1000, 60) == 59);
        CHECK(d::CooldownLeft(1000 + 58000, 1000, 60) == 2);
        CHECK(d::CooldownLeft(1000 + 58001, 1000, 60) == 2);
        CHECK(d::CooldownLeft(1000 + 59000, 1000, 60) == 1);
        CHECK(d::CooldownLeft(1000 + 59001, 1000, 60) == 1);
        CHECK(d::CooldownLeft(1000 + 59999, 1000, 60) == 1);
        CHECK(d::CooldownLeft(1000 + 60000, 1000, 60) == 0);
        CHECK(d::CooldownLeft(1000 + 60001, 1000, 60) == 0);
        CHECK(d::CooldownLeft(1000, 1000, 1) == 1);
        CHECK(d::CooldownLeft(1500, 1000, 1) == 1);
        CHECK(d::CooldownLeft(2000, 1000, 1) == 0);
        CHECK(d::CooldownLeft(3000, 1000, 2) == 0);
        CHECK(d::kCooldownCapS == 3600);
        CHECK(d::kLandingTimeoutMs == 60000);
    }

    // Every refusal has a stable code and a non-empty sentence; None has code ok and no sentence.
    // case: every_refusal_has_code_and_message
    {
        d::Facts f = Ready();
        f.group = d::Composition{ 3, 0, 0, 3 };
        f.minGroup = 5;
        f.cooldownLeftS = 7;
        CHECK(std::string_view(d::CodeOf(d::Refusal::Disabled)) == "disabled");
        CHECK(std::string_view(d::CodeOf(d::Refusal::InCombat)) == "in-combat");
        CHECK(std::string_view(d::CodeOf(d::Refusal::Dead)) == "dead");
        CHECK(std::string_view(d::CodeOf(d::Refusal::InFlight)) == "in-flight");
        CHECK(std::string_view(d::CodeOf(d::Refusal::Teleporting)) == "teleporting");
        CHECK(std::string_view(d::CodeOf(d::Refusal::Battleground)) == "in-battleground");
        CHECK(std::string_view(d::CodeOf(d::Refusal::GroupTooSmall)) == "group-too-small");
        CHECK(std::string_view(d::CodeOf(d::Refusal::GroupRoles)) == "group-roles");
        CHECK(std::string_view(d::CodeOf(d::Refusal::OnCooldown)) == "on-cooldown");
        for (d::Refusal refusal : { d::Refusal::Disabled, d::Refusal::InCombat, d::Refusal::Dead, d::Refusal::InFlight,
                                    d::Refusal::Teleporting, d::Refusal::Battleground, d::Refusal::GroupTooSmall,
                                    d::Refusal::GroupRoles, d::Refusal::OnCooldown })
        {
            CHECK(!std::string_view(d::CodeOf(refusal)).empty());
            CHECK(!d::TextOf(refusal, f).empty());
        }
        CHECK(d::TextOf(d::Refusal::Disabled, f).find("TortoiseBots.Player.DungeonTeleport") != std::string::npos);
        CHECK(d::TextOf(d::Refusal::OnCooldown, f).find("7 s") != std::string::npos);
        CHECK(std::string_view(d::CodeOf(d::Refusal::None)) == "ok");
        CHECK(d::TextOf(d::Refusal::None, f).empty());
    }

    // The player's order meets a bot the automatic catch-up has just moved (its 30 s wait runs, the bot is still loading): the
    // order stands until the bot can be read, then brings it like the others. The order never asks about that wait.
    // case: order_waits_for_a_bot_between_two_places
    {
        Play play;
        play.Add(1, "Tank", Far());
        play.Add(2, "Hunter", Loading());
        play.Add(3, "Rogue", d::BotLook{});          // not in the world
        play.Pass();
        CHECK(play.out.summoned == 1);
        CHECK(play.pending.size() == 2);
        CHECK(play.asked[2] == 0 && play.asked[3] == 0);
        CHECK(play.out.failed.empty());
        play.looks[2] = Far();
        play.looks[3] = Far();
        play.Pass();
        play.Pass();
        CHECK(play.out.summoned == 3);
        CHECK(play.asked[2] == 1 && play.asked[3] == 1);
        CHECK(play.pending.empty());
        CHECK(d::OutcomeLine("zf", play.out) == "TortoiseBots: dungeon zf: 3 bot(s) summoned");
    }

    // A bot still not there when the wait is over is named once.
    // case: order_names_a_bot_that_never_became_ready
    {
        Play play;
        play.Add(2, "Hunter", Loading());
        play.Add(3, "Rogue", d::BotLook{});
        play.Pass(d::CallerPlace::Entrance, true);
        play.Pass(d::CallerPlace::Entrance, true);
        CHECK(play.pending.empty());
        CHECK(play.out.failed.size() == 2);
        CHECK(d::OutcomeLine("zf", play.out) == "TortoiseBots: dungeon zf: 0 bot(s) summoned; "
                                                "Hunter was not summoned: it is still being teleported; "
                                                "Rogue was not summoned: it is not in the world");
    }

    // A refusal that only says "not yet" is asked again; any other is final, in plain words, and said once.
    // case: order_refusals_are_said_once_in_plain_words
    {
        Play play;
        play.Add(1, "Mage", Far(), d::BotBring{ false, "in-combat", "one of the two is in combat", true, false });
        play.Add(2, "Hunter", Far(), d::BotBring{ false, "pet-loading", "Hunter's pet is still loading: try again in a moment", false, false });
        for (int i = 0; i < 5; ++i)
            play.Pass();
        CHECK(play.asked[1] == 1);
        CHECK(play.asked[2] == 5);
        CHECK(play.out.failed.size() == 1);
        CHECK(play.out.failed[0] == "Mage was not summoned: it is in combat");
        play.answers[2] = d::BotBring{ true, "", "", false, false };
        play.Pass();
        CHECK(play.pending.empty());
        CHECK(play.out.summoned == 1);
        CHECK(d::PlainReason({ false, "in-combat", "x", false, false }) == "you are in combat");
        CHECK(d::PlainReason({ false, "dead", "x", false, true }) == "it is dead");
        CHECK(d::PlainReason({ false, "dead", "x", false, false }) == "you are dead");
        CHECK(d::PlainReason({ false, "in-flight", "x", false, false }) == "it or you are on a taxi");
        CHECK(d::PlainReason({ false, "dest-aboard", "x", false, false }) == "you are on a moving platform");
        CHECK(d::PlainReason({ false, "teleport-refused", "x", false, false }) == "the server refused the teleport");
        CHECK(d::PlainReason({ false, "not-in-group", "the core would refuse it", false, false }) == "the core would refuse it");
    }

    // The summon right is `.bot summon`'s own: a stranger's order moves nothing.
    // case: order_gives_no_new_right
    {
        Play play;
        d::BotLook stranger = Far();
        stranger.mayBring = false;
        d::BotLook running = stranger;
        running.inRun = true;
        play.Add(1, "Other", stranger);
        play.Add(2, "Runner", running);
        play.Pass();
        CHECK(play.asked[1] == 0 && play.asked[2] == 0);
        CHECK(play.out.failed.size() == 2);
        CHECK(play.out.failed[0] == "Other was not summoned: it is not yours to summon");
        CHECK(play.out.failed[1] == "Runner was not summoned: it is in a running dungeon run");
    }

    // A bot already beside the caller says nothing; a caller who has left the landing map is followed by no summon.
    // case: order_beside_and_caller_left
    {
        Play play;
        d::BotLook beside = Far();
        beside.beside = true;
        play.Add(1, "Tank", beside);
        play.Pass();
        CHECK(play.pending.empty() && play.asked[1] == 0);
        CHECK(d::OutcomeLine("zf", play.out).empty());
        play.Add(2, "Hunter", Far());
        play.Add(3, "Healer", beside);
        play.Pass(d::CallerPlace::Left);
        CHECK(play.asked[2] == 0 && play.asked[3] == 0 && play.pending.empty());
        CHECK(play.out.failed.size() == 1);
        CHECK(d::OutcomeLine("zf", play.out).find("Healer") == std::string::npos);
        play.out = d::Outcome{};
        play.Add(2, "Loading bot", Loading());
        play.Pass();
        CHECK(play.pending.size() == 1 && play.out.failed.empty());
        play.Pass(d::CallerPlace::Left);
        CHECK(play.pending.empty() && play.asked[2] == 0);
        CHECK(d::OutcomeLine("zf", play.out) == "TortoiseBots: dungeon zf: 0 bot(s) summoned; "
                                                "Loading bot was not summoned: you left the dungeon entrance before it was ready");
        CHECK(d::kBotWaitMs == 30000);
    }

    // case: caller_location_table
    {
        using Place = d::CallerPlace;
        constexpr std::uint32_t outside = 0;
        constexpr std::uint32_t dungeon = 36;
        struct LocationCase
        {
            char const* name;
            std::uint32_t map;
            float landingYd;
            std::optional<d::PortalDistances> portal;
            Place expected;
        };
        LocationCase const cases[] = {
            { "stone",             outside,    0, d::PortalDistances{ 160, 160 }, Place::Entrance },
            { "on the way",        outside,   80, d::PortalDistances{  80, 160 }, Place::Entrance },
            { "Blink destination", outside,   60, d::PortalDistances{ 100, 160 }, Place::Entrance },
            { "portal",            outside,  160, d::PortalDistances{   0, 160 }, Place::Entrance },
            { "within portal cap",  outside,  360, d::PortalDistances{ 200, 160 }, Place::Entrance },
            { "beyond both caps",   outside,  361, d::PortalDistances{ 201, 160 }, Place::Left },
            { "inside",            dungeon,  900, d::PortalDistances{ 900, 160 }, Place::Inside },
            { "same-map inn",      outside, 1200, d::PortalDistances{1040, 160 }, Place::Left },
            { "another map",             1,    0, d::PortalDistances{ 160, 160 }, Place::Left },
            { "dead at stone",     outside,    0, d::PortalDistances{ 160, 160 }, Place::Entrance },
            { "ghost at graveyard",outside,  900, d::PortalDistances{ 740, 160 }, Place::Left },
            { "no portal, nearby", outside,   40, std::nullopt, Place::Entrance },
            { "no portal, away",   outside,   41, std::nullopt, Place::Left },
        };
        for (LocationCase const& row : cases)
        {
            Place const place = d::PlaceOfCaller(row.map, outside, dungeon, row.landingYd, row.portal);
            if (place != row.expected)
                std::printf("Unexpected caller place for %s\n", row.name);
            CHECK(place == row.expected);
        }
    }

    // case: dead_and_flying_callers_wait_while_nearby
    {
        for (auto const state : { d::CallerState::Dead, d::CallerState::InFlight })
        {
            Play play;
            play.Add(1, "Bot", Far());
            play.Pass(d::CallerPlace::Entrance, false, state);
            CHECK(play.asked[1] == 0 && play.pending.size() == 1);
            play.Pass(d::CallerPlace::Entrance, true, state);
            CHECK(play.asked[1] == 0 && play.pending.empty());
            CHECK(play.out.failed.size() == 1);
            CHECK(d::OutcomeLine("zf", play.out).find(state == d::CallerState::Dead ? "you are dead" : "you are on a taxi") != std::string::npos);
        }
        Play play;
        play.Add(1, "Bot", Far());
        play.Pass(d::CallerPlace::Entrance, false, d::CallerState::Dead);
        play.Pass(d::CallerPlace::Entrance);
        CHECK(play.asked[1] == 1 && play.out.summoned == 1);
        play.Add(2, "Late", Far());
        play.Pass(d::CallerPlace::Left, false, d::CallerState::Dead);
        CHECK(play.asked[2] == 0 && play.pending.empty());
        CHECK(d::OutcomeLine("zf", play.out).find("you left the dungeon entrance") != std::string::npos);
    }

    // case: same_map_hearth_ends_the_order
    {
        constexpr std::uint32_t outdoorMap = 1;
        std::uint32_t const dungeonMap = Row("zf")->mapId;
        Play play;
        play.Add(1, "Bot", Loading());
        play.Pass(d::PlaceOfCaller(outdoorMap, outdoorMap, dungeonMap, d::kNearbyYards / 2));
        CHECK(play.pending.size() == 1);
        play.looks[1] = Far();
        d::CallerPlace const hearth = d::PlaceOfCaller(outdoorMap, outdoorMap, dungeonMap, d::kNearbyYards * 2);
        play.Pass(hearth);
        play.Pass(hearth);
        CHECK(play.asked[1] == 0 && play.pending.empty());
        CHECK(play.out.failed.size() == 1);
        CHECK(d::OutcomeLine("zf", play.out).find("you left the dungeon entrance") != std::string::npos);
    }

    // case: entering_the_dungeon_waits_for_portal_follow
    {
        constexpr std::uint32_t outdoorMap = 1;
        std::uint32_t const dungeonMap = Row("zf")->mapId;
        Play play;
        play.Add(1, "Bot", Far());
        d::CallerPlace const inside = d::PlaceOfCaller(dungeonMap, outdoorMap, dungeonMap, d::kNearbyYards * 2);
        play.Pass(inside);
        CHECK(play.asked[1] == 0 && play.pending.size() == 1 && play.out.failed.empty());
        play.looks[1].beside = true;
        play.Pass(inside);
        CHECK(play.asked[1] == 0 && play.pending.empty());
        CHECK(d::OutcomeLine("zf", play.out).empty());
    }

    // A bot kicked while it was waited for is not brought, and nothing is said about it.
    // case: order_drops_a_kicked_bot_silently
    {
        Play play;
        play.Add(2, "Hunter", Loading());
        play.Pass();
        CHECK(play.pending.size() == 1);
        play.looks[2] = Far();
        play.looks[2].gone = !d::StillOrdered(false, 1, 1);     // kicked after 10 s
        play.Pass();
        CHECK(play.asked[2] == 0);
        CHECK(play.pending.empty());
        CHECK(d::OutcomeLine("zf", play.out).empty());
    }

    // The caller left the group: no bot of the order is in it any more, loading or not, also at the end of the wait.
    // case: order_ends_silently_when_the_caller_left_the_group
    {
        Play play;
        d::BotLook loading = Loading();
        loading.gone = true;
        d::BotLook away;
        away.gone = true;
        play.Add(2, "Hunter", loading);
        play.Add(3, "Rogue", away);
        play.Pass(d::CallerPlace::Entrance, true);
        CHECK(play.pending.empty() && play.asked[2] == 0 && play.asked[3] == 0);
        CHECK(d::OutcomeLine("zf", play.out).empty());
    }

    // A later order that names the bot takes it over; the older one brings it nowhere.
    // case: order_gives_way_to_a_newer_order
    {
        CHECK(d::StillOrdered(true, 7, 7));
        CHECK(!d::StillOrdered(true, 7, 8));
        CHECK(!d::StillOrdered(false, 7, 7));
        CHECK(d::StillOrdered(true, 7, 3) && d::StillOrdered(true, 7, 0));    // never claimed by this trip
        Play play;
        d::BotLook taken = Far();
        taken.gone = !d::StillOrdered(true, 7, 8);
        play.Add(2, "Hunter", taken);
        play.Pass();
        CHECK(play.asked[2] == 0 && play.pending.empty());
        CHECK(d::OutcomeLine("zf", play.out).empty());
    }

    // Two players in one group, one own bot each, order one after the other: neither order takes the other's own bot, so both come.
    // case: order_of_a_second_player_leaves_the_first_players_own_bot
    {
        std::unordered_map<int, std::uint64_t> newest;
        Play a, b;
        for (Play* play : { &a, &b })
        {
            play->Add(1, "Abot", Far());
            play->Add(2, "Bbot", Far());
        }
        a.looks[2].mayBring = false;
        b.looks[1].mayBring = false;
        d::Claim(newest, 1, a.pending, [&a](int id) { return a.looks[id].mayBring; });
        d::Claim(newest, 2, b.pending, [&b](int id) { return b.looks[id].mayBring; });
        for (int id : { 1, 2 })
        {
            a.looks[id].gone = !d::StillOrdered(true, 1, newest[id]);
            b.looks[id].gone = !d::StillOrdered(true, 2, newest[id]);
        }
        a.Pass();
        b.Pass();
        CHECK(a.asked[1] == 1 && a.asked[2] == 0);
        CHECK(b.asked[2] == 1 && b.asked[1] == 0);
        CHECK(a.out.summoned == 1 && b.out.summoned == 1);
    }

    // No summon out of a battleground or arena, as `.bot summon`; the line says why.
    // case: order_leaves_a_bot_in_a_battleground
    {
        Play play;
        d::BotLook fighting = Far();
        fighting.battleground = true;
        play.Add(1, "Owned bot", fighting);
        fighting.mayBring = false;
        play.Add(2, "Pool bot", fighting);
        d::BotLook loading = Loading();
        loading.battleground = true;
        play.Add(3, "Loading bot", loading);
        play.Pass();
        CHECK(play.pending.size() == 1 && play.pending[0].id == 3);
        CHECK(play.asked[1] == 0 && play.asked[2] == 0 && play.asked[3] == 0);
        CHECK(play.out.failed.size() == 2);
        CHECK(play.out.failed[0] == "Owned bot was not summoned: it is in a battleground");
        CHECK(play.out.failed[1] == "Pool bot was not summoned: it is in a battleground");
        play.looks[3] = Far();
        play.Pass();
        CHECK(play.pending.empty() && play.asked[3] == 1);
    }

    // A bot that is not his is not waited for, and a raid's line stays short.
    // case: order_names_at_most_ten_bots
    {
        Play play;
        d::BotLook stranger = Loading();
        stranger.mayBring = false;
        for (int i = 0; i < 12; ++i)
            play.Add(i, "Bot", stranger);
        play.Pass();
        CHECK(play.pending.empty() && play.out.failed.size() == 12);
        std::string const line = d::OutcomeLine("zf", play.out);
        std::string const entry = "Bot was not summoned";
        std::size_t named = 0;
        for (std::size_t at = line.find(entry); at != std::string::npos; at = line.find(entry, at + entry.size()))
            ++named;
        CHECK(named == 10);
        CHECK(line.find("; and 2 more were not summoned") != std::string::npos);
    }

    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
