#!/usr/bin/env python3
"""Wiring pins for the dungeon-finder fill.

The core calls cannot run without a server, so these pin the shape of the live side; the decisions themselves are tested
standalone by forever/tools/test_lfg_fill_policy.cpp. Each assertion fails on the source before the fill:
  1 `.tb lfg` is a row of the GM-gated `.tb` table and its WorldScript is registered by AddSC_tortoisebots
  2 the option-OFF build answers `engine-not-built` and registers no script
  3 the service is a `host/TbHost*.cpp` file, which CMake compiles only with TORTOISEBOTS_SLICE1
  4 the four AiPlayerbot.RandomBotLft* keys are read from the engine's config members, not from sConfigMgr
  5 the cadence is TB's: 5-60 s and at most 5 bots per pass
  6 the decisions come from host/TbLfgFillPure.h
  7 the fill never touches the core's dungeon finder (sLFGMgr, JoinLfg, UpdateProposal, UpdateRoleCheck)
  8 a bot joins only through BotMgr::GroupWith, gets the group's LFG bit and the kit role, and is let go with Ungroup + SetFree
  9 the player entry is the caller's own character only (join refused without a player sender)
 10 the header names no core or legacy type, so both builds and the OFF stub can include it
 11 the role commit is `.tb role`'s: stored role, snapshots, kit rebuild, then follow of the new master
 12 the fill brings its own claims into the player's dungeon copy through the group-summon service, once per code logged
 13 the entry under a fill survives a takedown during GroupWith/SetBotRole (PixelOfChaos, !1415): played below
 14 a bot that joined takes no second seat, and a taken down listing without a bot leaves the queue: played below
"""
import pathlib
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SRC = ROOT / "forever/src"
SERVICE_PATH = SRC / "host/TbHostLfgFill.cpp"
HEADER_PATH = SRC / "host/TbHostLfgFill.h"
PURE_PATH = SRC / "host/TbLfgFillPure.h"
OFF_PATH = SRC / "host/TbH3Off.cpp"
SCRIPTS_PATH = SRC / "TbScripts.cpp"
ORDERS_PATH = SRC / "host/TbOrders.cpp"
API_PATH = SRC / "host/TbOrdersApi.h"
CMAKE_PATH = ROOT / "CMakeLists.txt"


def read(path):
    return pathlib.Path(path).read_text()


def strip_comments(source):
    source = re.sub(r"/\*.*?\*/", "", source, flags=re.S)
    return re.sub(r"//[^\n]*", "", source)


# The three world scripts that complain at a start when the engine's settings are not loaded.
START_SCRIPTS = (("GroupFinderWorldScript", SRC / "host/TbHostGroupFinder.cpp"), ("LfgFillWorldScript", SERVICE_PATH),
                 ("BotLfgWorldScript", SRC / "host/TbHostBotLfg.cpp"))


def start_hooks(cls, path):
    """The script's real start hooks, whichever of the two it overrides."""
    source = read(path)
    body = source[source.index("class %s" % cls):]
    body = body[:body.index("\n};")]
    found = re.findall(r"\n    void On(?:WorldInitialized|Startup)\(\) override\n    \{\n.*?\n    \}(?=\n)", body, re.S)
    assert found, "%s overrides no start hook" % cls
    return "".join(found)


def start_harness():
    scripts = "".join("namespace s%d {\nint loads = 0;\nvoid LoadConfig() { ++loads; }\n"
                      "struct Script : WorldScript {%s\n};\n}\n" % (index, start_hooks(cls, path))
                      for index, (cls, path) in enumerate(START_SCRIPTS))
    return r"""
#include <cstdio>
#include <string>
#include <vector>

std::vector<std::string> g_errors;
struct LogStub {
    void outError(char const*, char const* text) const { g_errors.push_back(text); }
};
LogStub sLog;

bool g_ready = false;
bool g_moduleEnabled = true;
namespace engine {
bool Built() { return true; }
bool ConfigReady() { return g_ready; }
}
struct BotMgr {
    static BotMgr& Instance() { static BotMgr mgr; return mgr; }
    bool Enabled() const { return g_moduleEnabled; }
};
struct WorldScript {
    virtual ~WorldScript() = default;
    virtual void OnWorldInitialized() { }
    virtual void OnStartup() { }
};

__SCRIPTS__
// The main script (TbScripts.cpp): it reads the engine's settings in its OnWorldInitialized.
struct MainScript : WorldScript {
    bool readable = true;
    void OnWorldInitialized() override { g_ready = readable; }
};

// One start in the core's order: every OnWorldInitialized, then every OnStartup. No order between scripts is assumed.
void Start(char const* name, bool moduleEnabled, bool readable, bool mainFirst)
{
    g_errors.clear();
    g_ready = false;
    g_moduleEnabled = moduleEnabled;
    s0::loads = s1::loads = s2::loads = 0;
    s0::Script finder;
    s1::Script fill;
    s2::Script crews;
    MainScript world;
    world.readable = readable;
    std::vector<WorldScript*> order = { &finder, &fill, &crews };
    order.insert(mainFirst ? order.begin() : order.end(), &world);
    for (WorldScript* script : order)
        script->OnWorldInitialized();
    for (WorldScript* script : order)
        script->OnStartup();
    std::printf("%s|%d|%d,%d,%d\n", name, int(g_errors.size()), s0::loads, s1::loads, s2::loads);
    for (std::string const& error : g_errors)
        std::printf("error|%s\n", error.c_str());
}

int main()
{
    Start("good-main-last", true, true, false);
    Start("good-main-first", true, true, true);
    Start("never-read", true, false, false);
    Start("module-off", false, false, false);
    return 0;
}
""".replace("__SCRIPTS__", scripts)


# The live functions, cut from the service and played against stand-ins for the core; the policy headers are the real ones.
PLAYED = ("void ReleaseClaims(Entry& entry, char const* why)", "bool ClaimedByAnother(ObjectGuid bot, Entry const& self)",
          "void DropLostClaims(Entry& entry, Player* player)", "void Fill(Entry& entry, Player* player, std::uint32_t& budget)",
          "void Update(std::uint32_t diff)", "ListingFill StartListingFill(", "void CancelListingFill(Player* player)")


def takedown_harness():
    service = read(SERVICE_PATH)
    state = service[service.index("struct Claim\n"):]
    state = state[:state.index("} // namespace")]
    result = re.search(r"^struct ListingFill\n\{.*?\n\};\n", read(HEADER_PATH), re.M | re.S).group(0)
    bodies = []
    for head in PLAYED:
        start = service.index("\n" + head) + 1
        bodies.append(service[start:service.index("\n}\n", start) + 3])
    return (r"""
#include "forever/src/host/TbGroupFinderPure.h"
#include "forever/src/host/TbLfgFillPure.h"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

struct ObjectGuid {
    std::uint64_t value = 0;
    std::uint64_t GetCounter() const { return value; }
    bool operator==(ObjectGuid const& other) const { return value == other.value; }
    bool operator!=(ObjectGuid const& other) const { return value != other.value; }
};
struct Group {
    std::vector<ObjectGuid> members;
    std::size_t GetMembersCount() const { return members.size(); }
    bool isRaidGroup() const { return false; }
    bool IsLeader(ObjectGuid guid) const { return guid.value == 1; }
    void SetLfgRoles(ObjectGuid, std::uint8_t) { }
};
struct Player {
    ObjectGuid guid;
    Group* group = nullptr;
    ObjectGuid GetGUID() const { return guid; }
    std::string GetName() const { return "p" + std::to_string(guid.value); }
    Group* GetGroup() const { return group; }
    std::uint32_t GetLevel() const { return 40; }
    std::uint32_t GetTeam() const { return 469; }
    bool IsBeingTeleported() const { return false; }
    bool IsInWorld() const { return true; }
    void* GetSession() { return this; }
};
Player g_players[16];
Group g_group;
namespace ObjectAccessor {
Player* FindPlayer(ObjectGuid guid) { return &g_players[guid.value]; }
Player* FindConnectedPlayer(ObjectGuid guid) { return &g_players[guid.value]; }
}

std::function<void()> g_during;   // runs inside the first join, as the core's listing hook does
std::string g_joinError;
bool g_roleWorks = true;
int g_asked = 0, g_dead = 0, g_released = 0;

std::vector<ObjectGuid> g_bots;
void Join(ObjectGuid guid)
{
    if (g_players[guid.value].group)
        return;   // as GroupWith: a member is answered "" and not added again
    g_group.members.push_back(guid);
    g_players[guid.value].group = &g_group;
}

struct BotMgr {
    static BotMgr& Instance() { static BotMgr mgr; return mgr; }
    std::vector<ObjectGuid> BotGuids() { return g_bots; }
    std::vector<Player*> BotsOfMaster(ObjectGuid) { return {}; }
    Player* FindBot(ObjectGuid guid) { return &g_players[guid.value]; }
    ObjectGuid MasterOf(ObjectGuid) { return {}; }
    std::string GroupWith(ObjectGuid bot, ObjectGuid player)
    {
        ++g_asked;
        if (g_joinError.empty()) {
            if (g_group.members.empty())
                Join(player);
            Join(bot);
        }
        if (g_during) {
            std::function<void()> const once = g_during;
            g_during = nullptr;
            once();
        }
        return g_joinError;
    }
    void Ungroup(ObjectGuid) { }
    void SetMaster(ObjectGuid, ObjectGuid) { }
    void SetFree(ObjectGuid, bool) { }
};
namespace h3 {
bool SetBotRole(Player*, std::uint8_t, std::string&, std::string&) { return g_roleWorks; }
}

namespace TortoiseBots {
namespace lfg {
constexpr std::size_t MAX_GROUP_SIZE = 5;
""" + result + state + r"""
void LogLine(std::string const&) { }
void LogComplete(Entry const&) { }
std::string BotName(ObjectGuid guid) { return std::to_string(guid.value); }
std::string ClassName(Player*) { return "warrior"; }
bool EnsureConfigured() { return true; }
std::uint32_t XpMobLevel(Entry const&, Player*) { return 0; }
void ReleaseClaim(Player*, Claim const&, char const*) { ++g_released; }
void ReleaseClaimsAboveCap(Entry&, Player*, std::uint32_t) { }
std::vector<std::uint8_t> FilledRoles(Entry const& entry, Player*)
{
    std::vector<std::uint8_t> filled;
    for (Claim const& claim : entry.claims)
        filled.push_back(claim.role);
    return filled;
}
std::vector<std::string> NeedNames(Entry const&, Player*) { return {}; }
lfgfill::CandidateFacts BotFacts(Player* bot, bool claimed, bool owned)
{
    lfgfill::CandidateFacts facts;
    facts.inWorld = facts.free = facts.hasBrain = facts.alive = true;
    facts.grouped = bot->group != nullptr;
    facts.claimed = claimed;
    facts.owned = owned;
    facts.level = 40;
    facts.team = 469;
    facts.classId = 1;
    // One tank, one healer, then damage dealers, so two places in one pass go to two bots.
    facts.naturalRoles = bot->guid.value == 10 ? lfgfill::RoleTank
        : bot->guid.value == 11 ? lfgfill::RoleHealer : lfgfill::RoleDps;
    return facts;
}
// The bring holds the entry too: count a call on an entry the map no longer has.
void BringClaimsIntoPlayerInstance(Entry& entry, Player*)
{
    bool held = false;
    for (auto const& pair : S().entries)
        held = held || &pair.second == &entry;
    if (!held)
        ++g_dead;
}
""" + "\n".join(bodies) + r"""
void Print(char const* name, char const* step)
{
    std::size_t claims = 0;
    bool listed = false;
    for (auto const& pair : S().entries) {
        claims = pair.second.claims.size();
        listed = pair.second.listing;
    }
    std::printf("%s|%s|asked %d entries %zu claims %zu listed %d dead %d released %d\n", name, step, g_asked,
        S().entries.size(), claims, int(listed), g_dead, g_released);
}

ListingFill Post() { return StartListingFill(&g_players[1], 7, "Stockade", lfgfill::RoleDps, 5, {}); }

void Play(char const* name, std::function<void()> during, std::string const& joinError, bool roleWorks)
{
    S() = State{};
    S().configured = S().enabled = true;
    S().intervalMs = 1000;
    S().maxPerPass = 2;   // the first pass has room for a second bot
    g_group.members.clear();
    for (std::uint64_t i = 0; i < 16; ++i)
        g_players[i] = Player{ { i }, nullptr };
    g_asked = g_dead = g_released = 0;
    g_joinError = joinError;
    g_roleWorks = roleWorks;
    g_bots = { {10}, {11}, {12}, {13}, {14} };
    Post();
    g_during = during;
    Update(1000);
    Print(name, "fill");
    S().maxPerPass = 1;
    Update(1000);
    Print(name, "next");
    g_players[1].group = nullptr;
    Update(1000);
    Print(name, "left");
}
// A fresh state with a posted listing and the named free bots.
void Start(std::vector<ObjectGuid> const& bots, std::uint32_t maxPerPass)
{
    S() = State{};
    S().configured = S().enabled = true;
    S().intervalMs = 1000;
    S().maxPerPass = maxPerPass;
    g_group.members.clear();
    for (std::uint64_t i = 0; i < 16; ++i)
        g_players[i] = Player{ { i }, nullptr };
    g_asked = g_dead = g_released = 0;
    g_joinError.clear();
    g_roleWorks = true;
    g_bots = bots;
    Post();
}

// Three bots for four seats, with room for all of them in one pass.
void PlayFewBots()
{
    Start({ {10}, {11}, {12} }, 5);
    Update(1000);
    Print("few-bots", "fill");
}

// The listing comes down inside the first join; later that bot is gone from the party. A queued player's entry has no
// listing and no claim either, and stays.
void PlayLostAfterTakedown()
{
    Start({ {10}, {11}, {12} }, 1);
    g_during = [] { CancelListingFill(&g_players[1]); };
    Update(1000);
    Print("lost", "fill");
    g_players[10].group = nullptr;
    Update(1000);
    Print("lost", "gone");

    Start({}, 1);
    S().entries.clear();
    Entry queued;
    queued.player = g_players[1].guid;
    queued.role = lfgfill::RoleDps;
    groupfinder::ArmTimer(queued.timer, S().intervalMs);
    S().entries.emplace(queued.player.GetCounter(), queued);
    Update(1000);
    Update(1000);
    Print("queued", "waits");
}
} // namespace lfg
} // namespace TortoiseBots

int main()
{
    using namespace TortoiseBots::lfg;
    auto const down = [] { CancelListingFill(&g_players[1]); };
    Play("normal", nullptr, "", true);
    Play("delisted", down, "", true);
    Play("reposted", [] { CancelListingFill(&g_players[1]); Post(); }, "", true);
    Play("delisted-join-refused", down, "no", true);
    Play("delisted-role-refused", down, "", false);
    PlayFewBots();
    PlayLostAfterTakedown();
    return 0;
}
""")


class Wiring(unittest.TestCase):
    def setUp(self):
        self.service = read(SERVICE_PATH)
        self.header = read(HEADER_PATH)
        self.pure = read(PURE_PATH)
        self.off = read(OFF_PATH)
        self.scripts = read(SCRIPTS_PATH)
        self.orders = read(ORDERS_PATH)
        self.api = read(API_PATH)
        self.cmake = read(CMAKE_PATH)

    def test_command_is_registered(self):
        self.assertIn('{ "lfg",    TortoiseBots::lfg::HandleLfg,   rbac::RBAC_PERM_COMMAND_GM, Console::Yes }', self.scripts)
        self.assertIn("TortoiseBots::lfg::RegisterScripts();", self.scripts)
        self.assertIn('WorldScript("tortoisebots_lfg_fill")', self.service)
        self.assertIn("void RegisterScripts()", self.service)
        self.assertIn("new LfgFillWorldScript();", self.service)

    def test_the_start_question_waits_for_every_world_initialized(self):
        # The main script reads the engine's settings in its OnWorldInitialized; asked in ours, a good start
        # logged the error.
        world = strip_comments(self.service[self.service.index("class LfgFillWorldScript"):
                                            self.service.index("lfgfill::CandidateFacts BotFacts(")])
        self.assertNotIn("OnWorldInitialized", world)
        start = world[world.index("void OnStartup() override"):world.index("void OnUpdate(")]
        self.assertIn("if (!engine::ConfigReady())", start)
        self.assertIn("TortoiseBots: Group Finder fill: the engine configuration is not loaded;", start)
        self.assertIn("else\n            LoadConfig();", start)

    def test_played_start_complains_only_when_the_settings_were_never_read(self):
        if shutil.which("g++") is None:
            raise unittest.SkipTest("no g++")
        with tempfile.TemporaryDirectory(prefix="tb-start-") as build:
            source = pathlib.Path(build) / "start.cpp"
            source.write_text(start_harness())
            binary = pathlib.Path(build) / "start"
            compiled = subprocess.run(["g++", "-std=c++17", "-Wall", "-Werror", str(source), "-o", str(binary)],
                                      capture_output=True, text=True)
            self.assertEqual(0, compiled.returncode, compiled.stderr)
            played = subprocess.run([str(binary)], capture_output=True, text=True, check=True).stdout.splitlines()
        starts = [line for line in played if not line.startswith("error|")]
        # name | error lines | LoadConfig calls of finder, fill, crews
        self.assertEqual(["good-main-last|0|1,1,1", "good-main-first|0|1,1,1", "never-read|3|0,0,0", "module-off|0|0,0,0"],
                         starts)
        errors = [line[len("error|"):] for line in played if line.startswith("error|")]
        row = next(line for line in read(ROOT / "docs/server/log-messages.md").splitlines()
                   if "no bot lists a group until it is" in line)
        self.assertEqual(sorted(re.findall(r"`(TortoiseBots: [^`]*is not loaded[^`]*)`", row)), sorted(errors))

    def test_off_build_answers_and_registers_nothing(self):
        self.assertIn("bool HandleLfg(ChatHandler* handler, Trinity::ChatCommands::Tail args)", self.off)
        self.assertIn('NotBuilt(handler, args, "lfg")', self.off)
        self.assertIn("void RegisterScripts() { }", self.off)

    def test_service_is_slice_only(self):
        # CMake excludes host/TbHost*.cpp from the default glob and adds them in the TORTOISEBOTS_SLICE1 branch.
        self.assertIn('EXCLUDE REGEX "/forever/src/(slice/[^/]*|host/TbHost[^/]*)\\\\.cpp$"', self.cmake)
        self.assertRegex(SERVICE_PATH.name, r"^TbHost")

    def test_config_keys_are_the_engine_members(self):
        for member in ("randomBotLftEnabled", "randomBotLftUpdateInterval", "randomBotLftMaxFillsPerInterval",
                       "randomBotLftAllowRoleBorrow"):
            self.assertIn("sPlayerbotAIConfig." + member, self.service, member)
        self.assertNotRegex(self.service, r'sConfigMgr->Get(?:Bool|Int|Float|String)Default\("AiPlayerbot\.RandomBotLft')
        # The engine's config has no default for `enabled`; the keys are read only once it loaded.
        self.assertIn("engine::ConfigReady()", self.service)
        self.assertIn("sPlayerbotAIConfig.enabled && sPlayerbotAIConfig.randomBotLftEnabled", self.service)

    def test_cadence_is_tbs(self):
        self.assertIn("std::clamp<std::uint32_t>(sPlayerbotAIConfig.randomBotLftUpdateInterval, 5000, 60000)", self.service)
        self.assertIn("std::clamp<std::uint32_t>(sPlayerbotAIConfig.randomBotLftMaxFillsPerInterval, 0, 5)", self.service)
        self.assertIn("s.elapsedMs += diff;", self.service)

    def test_decisions_come_from_the_pure_policy(self):
        for call in ("lfgfill::MissingSlots", "lfgfill::PickCandidate", "lfgfill::ShouldRelease",
                     "lfgfill::CandidateFacts", "lfgfill::CoreRoleBits", "lfgfill::RoleOf"):
            self.assertIn(call, self.service, call)
        self.assertIn('#include "host/TbLfgFillPure.h"', self.service)

    def test_core_dungeon_finder_is_not_used(self):
        for forbidden in ("sLFGMgr", "JoinLfg(", "UpdateProposal(", "UpdateRoleCheck("):
            self.assertNotIn(forbidden, strip_comments(self.service), forbidden)

    def test_grouping_and_release_paths(self):
        self.assertIn("BotMgr::Instance().GroupWith(", self.service)
        self.assertIn("h3::SetBotRole(", self.service)
        self.assertIn("group->SetLfgRoles(botGuid, lfgfill::CoreRoleBits(need));", self.service)
        self.assertIn("group->SetLfgRoles(entry.player, lfgfill::CoreRoleBits(entry.role) | lfgfill::CoreRoleLeader);", self.service)
        self.assertIn("BotMgr::Instance().Ungroup(", self.service)
        self.assertIn("BotMgr::Instance().SetFree(", self.service)
        # The group is made through the core's own invite/accept path (BotMgr::GroupWith), never by editing a group.
        self.assertNotIn("AddMember(", strip_comments(self.service))
        self.assertNotIn("AddInvite(", strip_comments(self.service))
        self.assertNotIn("Group::Create", strip_comments(self.service))

    def test_join_needs_the_callers_character(self):
        self.assertIn("h3::SenderPlayer(handler)", self.service)
        self.assertIn('"needs-player"', self.service)
        # `.tb lfg` is a GM command; the queue entry belongs to the sender's own character, never a named real player's.
        self.assertNotIn("h3::FindOnline(", strip_comments(self.service))

    def test_header_is_core_free_for_both_builds(self):
        for forbidden in ("Group.h", "Player.h", "playerbot/", "ObjectGuid.h", "Define.h"):
            self.assertNotIn(forbidden, strip_comments(self.header), forbidden)
        self.assertIn('#include "ChatCommand.h"', self.header)

    def test_player_entry_is_the_callers_own_character(self):
        player_cmd = read(SRC / "host/player/TbPlayerCmd.cpp")
        self.assertIn('#include "host/TbHostLfgFill.h"', player_cmd)
        self.assertIn("return lfg::HandlePlayerLfg(player, AfterFirstWord(rest));", player_cmd)
        self.assertIn(".bot lfg join <dungeon id> <tank|healer|dps> | status | leave", player_cmd)
        self.assertIn("bool HandlePlayerLfg(Player* who, std::string_view tail);", self.header)
        self.assertIn("TortoiseBots::player::Say(", self.service)
        self.assertIn('TortoiseBots::player::Refuse(who, "lfg", code, detail)', self.service)
        # The player entry has no name argument: the queue entry is always the caller's own character.
        self.assertNotIn("h3::FindOnline(", strip_comments(self.service))

    def test_role_commit_is_the_tb_role_commit(self):
        self.assertIn("uint8 BotNaturalRoles(Player* bot);", self.api)
        self.assertIn("bool SetBotRole(Player* bot, uint8 role, std::string& code, std::string& detail, bool follow = true);", self.api)
        self.assertIn("ApplyRoleSpec(bot, write, engineNow, code, detail)", self.orders)
        self.assertIn("PlayerbotAIStorage::Instance().SetPlayerForcedRole(guid, eff.role);", self.orders)
        self.assertIn("sPlayerbotDbStore.InvalidateStrategySnapshots(ai);", self.orders)
        self.assertIn("ApplyKit(ai, eff.roleSet ? eff.role : ai->GetForcedRole(), eff.roleSet);", self.orders)
        self.assertIn('ai->SetMovementStrategy("follow");', self.orders)
        self.assertIn("TortoiseBots::slice::hybrid::PlanTankOrder(", self.orders)


    def test_fill_claims_are_queryable_by_player(self):
        # #1270: the commander bind asks whether this fill still claims a bot for the caller's entry.
        self.assertIn("bool FillClaimsBotFor(ObjectGuid const& player, ObjectGuid const& bot);", self.header)
        self.assertIn("bool FillClaimsBotFor(ObjectGuid const& player, ObjectGuid const& bot)", self.service)
        self.assertIn("S().entries.find(player.GetCounter())", self.service)
        self.assertIn("claim.bot == bot", self.service)

    def test_claims_are_brought_into_the_players_instance(self):
        # A claim outside its player's dungeon copy is brought in after the fill, through the same group-summon service `.bot summon`
        # uses (requireMaster off: the fill bot is grouped, not the requester's own bot; joinDestParty claims an unowned copy).
        self.assertIn("BringClaimsIntoPlayerInstance(entry, player);", self.service)
        self.assertLess(self.service.index("Fill(entry, player, budget);"),
                        self.service.index("BringClaimsIntoPlayerInstance(entry, player);"))
        self.assertIn("RequestGroupSummon(player, bot, conditions,", self.service)
        self.assertIn("/*requireMaster*/ false, /*joinDestParty*/ true);", self.service)
        self.assertIn("bot->GetMapId() == player->GetMapId() && bot->GetInstanceId() == player->GetInstanceId()", self.service)
        self.assertIn("bot->GetGroup() != group", self.service)
        self.assertIn("conditions.cooldown = 20;", self.service)
        # The reason is logged once per code, and a summon already on its cooldown is on its way, not a refusal.
        self.assertIn("outcome.code != claim.bringRefusal", self.service)
        self.assertIn('outcome.code != "on-cooldown"', self.service)

    def test_fill_revalidates_its_entry_after_grouping(self):
        # PixelOfChaos, !1415: GroupWith and SetBotRole run core code under the fill, which can take the listing down.
        # Played: that entry is never erased under the pass, the bot that joined keeps its claim, nobody else is asked,
        # and the entry leaves once the claim is released. The pick index stays bounds-checked.
        self.assertIn("std::size_t(choice.index) >= facts.size()", self.service)
        self.assertIn("std::size_t(choice.index) >= pool.size()", self.service)
        if shutil.which("g++") is None:
            raise unittest.SkipTest("no g++")
        with tempfile.TemporaryDirectory(prefix="tb-takedown-") as build:
            source = pathlib.Path(build) / "takedown.cpp"
            source.write_text(takedown_harness())
            binary = pathlib.Path(build) / "takedown"
            compiled = subprocess.run(["g++", "-std=c++17", "-Wall", "-I", str(ROOT), str(source), "-o", str(binary)],
                                      capture_output=True, text=True)
            self.assertEqual(0, compiled.returncode, compiled.stderr)
            played = subprocess.run([str(binary)], capture_output=True, text=True, check=True, timeout=60).stdout
        rows = dict((tuple(row[:2]), row[2]) for row in (line.split("|") for line in played.splitlines()))
        expected = {
            "normal": ("asked 2 entries 1 claims 2 listed 1 dead 0 released 0",
                       "asked 3 entries 1 claims 3 listed 1 dead 0 released 0",
                       "asked 3 entries 0 claims 0 listed 0 dead 0 released 3"),
            "delisted": ("asked 1 entries 1 claims 1 listed 0 dead 0 released 0",) * 2
                        + ("asked 1 entries 0 claims 0 listed 0 dead 0 released 1",),
            # Posted again inside the join: the entry stays listed, and the timer starts anew before the next bot.
            "reposted": ("asked 1 entries 1 claims 1 listed 1 dead 0 released 0",
                         "asked 2 entries 1 claims 2 listed 1 dead 0 released 0",
                         "asked 2 entries 0 claims 0 listed 0 dead 0 released 2"),
            "delisted-join-refused": ("asked 1 entries 0 claims 0 listed 0 dead 0 released 0",) * 3,
            "delisted-role-refused": ("asked 1 entries 0 claims 0 listed 0 dead 0 released 0",) * 3,
        }
        for name, steps in expected.items():
            for step, row in zip(("fill", "next", "left"), steps):
                self.assertEqual(row, rows.get((name, step)), name + " " + step)
        # A bot that joined takes no second seat: three bots fill three of the four.
        self.assertEqual("asked 3 entries 1 claims 3 listed 1 dead 0 released 0", rows.get(("few-bots", "fill")))
        # A taken down listing that loses its last bot leaves; a queued entry without a listing stays.
        self.assertEqual("asked 1 entries 1 claims 1 listed 0 dead 0 released 0", rows.get(("lost", "fill")))
        self.assertEqual("asked 1 entries 0 claims 0 listed 0 dead 0 released 0", rows.get(("lost", "gone")))
        self.assertEqual("asked 0 entries 1 claims 0 listed 0 dead 0 released 0", rows.get(("queued", "waits")))

if __name__ == "__main__":
    unittest.main()
