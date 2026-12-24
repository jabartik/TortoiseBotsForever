// Standalone test of the `.bot dungeon` rule and catalogue (forever/src/host/player/TbDungeonTelePure.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I forever/src forever/tools/test_dungeon_tele.cpp -o /tmp/test_dungeon_tele && /tmp/test_dungeon_tele
#include "host/player/TbDungeonTelePure.h"

#include <cstdio>
#include <initializer_list>
#include <iterator>
#include <string>
#include <string_view>
#include <unordered_map>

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

    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
