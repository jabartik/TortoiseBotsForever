"""Wiring checks for the loot-walk wake guard (MoveToLootAction).

The route rule and the throttle/scope helpers are pure in ai/playerbot/policy/combat/MoveOutCollisionPolicy.h and
tested in C++ by tools/test_loot_walk_wake_policy.cpp. This file pins what the policy cannot see: in dungeons and raids
(bot-led or player-led) the bot's own walk to loot reads the idle packs once, judges the real route (GetPathTo) before
MoveNear/MoveTo, abandons the loot on the same stack and failure memory (next corpse at once, no chat line) or holds a
refused won-roll fetch 20 s while the corpse stays queued, keeps an ordered loot (a real player-order peek, commander or
the run's own loot row) and the open world on the old walk, asks a walk under way again at most once a second (the
guarded sleep is capped at 1 s and the running spline is not relaunched), and stops and drops it when a pack wandered
into the way (only the spline the walk launched). Three small behaviour cases extract and run the real stack and policy
code: a won roll with full bags is guarded and waits 20 s, three ordered corpses survive a sweep in between, and a patrol
that steps in after 1.5 s is caught and stops the own spline only.

Run: python3 -m unittest tools/test_loot_walk_wake_wiring.py
"""
import pathlib
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
MOVEMENT_CPP = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
MOVEMENT_H = (ROOT / "ai/playerbot/strategy/actions/MovementActions.h").read_text()
POLICY = (ROOT / "ai/playerbot/policy/combat/MoveOutCollisionPolicy.h").read_text()
LOOT_STACK = (ROOT / "ai/playerbot/LootObjectStack.cpp").read_text()
CHANGELOG = (ROOT / "CHANGELOG.md").read_text()
DOCS = (ROOT / "docs/play/dungeons-and-raids.md").read_text()

EXECUTE_SIG = "bool MoveToLootAction::Execute(Event& event)"


def braces(text, sig):
    start = text.index(sig)
    open_at = text.index("{", start)
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
    raise AssertionError("unbalanced body of " + sig)


def block_at(text, anchor):
    start = text.index(anchor, text.index(EXECUTE_SIG))
    open_at = text.index("{", start + len(anchor))
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_at:i + 1]
    raise AssertionError("unbalanced block at " + anchor)


def class_body(text, name):
    start = text.index("class " + name)
    open_at = text.index("{", start)
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_at:i + 1]
    raise AssertionError("unbalanced class " + name)


def function_body(source, name):
    match = re.search(r"^[A-Za-z_][^\n;{}]*\b" + re.escape(name) + r"\s*\([^)]*\)\s*(?:const\s*)?\{", source, re.M)
    if not match:
        raise AssertionError("function " + name + " not found")
    start = source.index("{", match.end() - 1)
    depth = 0
    for index in range(start, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    raise AssertionError("unbalanced body of " + name)


def run_cpp(test, source):
    if shutil.which("g++") is None:
        test.skipTest("no g++")
    with tempfile.NamedTemporaryFile("w", suffix=".cpp", delete=False) as f:
        f.write(source)
        src_path = f.name
    exe_path = src_path[:-4]
    try:
        with subprocess.Popen(["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", str(ROOT),
                               src_path, "-o", exe_path],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) as build:
            out = build.communicate(timeout=60)[0]
            test.assertEqual(build.returncode, 0, out)
        with subprocess.Popen([exe_path], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) as run:
            out = run.communicate(timeout=60)[0]
            test.assertEqual(run.returncode, 0, out)
            test.assertIn("OK", out)
    finally:
        pathlib.Path(src_path).unlink(missing_ok=True)
        pathlib.Path(exe_path).unlink(missing_ok=True)


STACK_HARNESS = r"""#include <cstdint>
#include <cstdio>
#include <ctime>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "forever/src/host/TbPartyChatPure.h"
#include "ai/playerbot/policy/loot/LootRollPolicy.h"
#include "ai/playerbot/policy/combat/MoveOutCollisionPolicy.h"

using uint32 = uint32_t;
using namespace ai;

struct ObjectGuid {
    uint64_t raw = 0;
    bool IsEmpty() const { return raw == 0; }
    bool operator<(ObjectGuid const& other) const { return raw < other.raw; }
};

static time_t g_now = 1000;
static time_t FakeTime() { return g_now; }
#define time(x) FakeTime()

namespace TortoiseBots {
struct HireLifecycle {
    static HireLifecycle& Instance() { static HireLifecycle h; return h; }
    bool IsHired(ObjectGuid) { return true; }
};
inline bool HireMayLoot(bool hired, bool) { return hired; }
}
struct PlayerbotAIConfig { bool hireLoot = true; };
static PlayerbotAIConfig sPlayerbotAIConfig;

struct Player {
    ObjectGuid guid;
    ObjectGuid GetGUID() const { return guid; }
    std::string GetName() const { return "bot"; }
};

struct LootTarget {
    ObjectGuid guid;
    bool playerOrder;
    LootTarget(ObjectGuid g, bool p = false) : guid(g), playerOrder(p) {}
    bool operator<(LootTarget const& other) const { return guid < other.guid; }
};
struct LootTargetList : std::set<LootTarget> {};
struct LootObject { ObjectGuid guid; };

struct StubStack
{
    static constexpr uint32 MAX_APPROACH_FAILURES = 3;
    static constexpr time_t APPROACH_FAILURE_TTL = 120;
    static constexpr uint32 MAX_LOOT_OBJECT_COUNT = 10;
    Player* bot = nullptr;
    LootTargetList availableLoot;
    std::map<ObjectGuid, std::pair<uint32, time_t> > approachFailures;
    std::map<ObjectGuid, time_t> playerOrders;
    std::map<ObjectGuid, time_t> wonLootFetches;
    std::map<ObjectGuid, time_t> wonLootHolds;
    std::map<ObjectGuid, std::map<uint32, time_t> > playerLeaves;

    bool Contains(ObjectGuid guid) const
    {
        return availableLoot.find(LootTarget(guid)) != availableLoot.end();
    }

@MEMBERS@

@EXTRAS@

    std::vector<LootObject> OrderByDistance(float = 0) { return {}; }
};

@SCENARIO@
"""


def stack_harness(scenario):
    methods = [
        ("bool", "IsAbandoned", "(ObjectGuid guid)"),
        ("void", "Abandon", "(ObjectGuid guid)"),
        ("void", "NotePlayerOrder", "(ObjectGuid guid)"),
        ("bool", "TakePlayerOrder", "(ObjectGuid guid)"),
        ("void", "NoteWonLootFetch", "(ObjectGuid guid)"),
        ("bool", "TakeWonLootFetch", "(ObjectGuid guid)"),
        ("void", "Dequeue", "(ObjectGuid guid)"),
        ("void", "Remove", "(ObjectGuid guid)"),
        ("bool", "Add", "(ObjectGuid guid, bool playerOrder)"),
    ]
    members = "\n\n".join(
        "    %s %s%s %s" % (ret, name, params, function_body(LOOT_STACK, name))
        for ret, name, params in methods)
    extras = []
    if "LootObjectStack::HasPlayerOrder" in LOOT_STACK:
        extras.append("    bool HasPlayerOrder(ObjectGuid guid) const " + function_body(LOOT_STACK, "HasPlayerOrder"))
    else:
        # Old behaviour: the walk check read the queued LootTarget's playerOrder flag.
        extras.append("    bool HasPlayerOrder(ObjectGuid guid) const {\n"
                      "        auto i = availableLoot.find(LootTarget(guid));\n"
                      "        return i != availableLoot.end() && i->playerOrder;\n"
                      "    }")
    if "LootObjectStack::HasWonLootFetch" in LOOT_STACK:
        extras.append("    bool HasWonLootFetch(ObjectGuid guid) const " + function_body(LOOT_STACK, "HasWonLootFetch"))
    else:
        extras.append("    bool HasWonLootFetch(ObjectGuid guid) const {\n"
                      "        return wonLootFetches.find(guid) != wonLootFetches.end();\n"
                      "    }")
    if "LootObjectStack::HoldWonLootFetch" in LOOT_STACK:
        extras.append("    void HoldWonLootFetch(ObjectGuid guid) " + function_body(LOOT_STACK, "HoldWonLootFetch"))
    else:
        # Old refusal path: the source was abandoned on the 120 s failure memory and unqueued.
        extras.append("    void HoldWonLootFetch(ObjectGuid guid) { Abandon(guid); }")
    return (STACK_HARNESS
            .replace("@MEMBERS@", members)
            .replace("@EXTRAS@", "\n\n".join(extras))
            .replace("@SCENARIO@", scenario))


WON_ROLL_SCENARIO = r"""
int main()
{
    {
        // A roll this bot won is queued by the automatic pass with playerOrder=true and the won-loot mark.
        // The walk check asks the real order mark: none, so the fetch is the bot's own guarded walk.
        StubStack stack;
        Player bot;
        stack.bot = &bot;
        ObjectGuid guid;
        guid.raw = 1;
        g_now = 1000;
        stack.NoteWonLootFetch(guid);
        if (!stack.Add(guid, true))
        {
            std::printf("FAIL setup: the won-roll source did not enter the queue\n");
            return 1;
        }
        if (stack.HasPlayerOrder(guid))
        {
            std::printf("FAIL: a won-roll fetch counted as a real player order\n");
            return 1;
        }
        if (!LootWalkWakeGuardApplies(true, stack.HasPlayerOrder(guid)))
        {
            std::printf("FAIL: a won-roll fetch with full bags is not guarded\n");
            return 1;
        }
        // The pack check refuses it: held 20 s and kept queued, not abandoned for 120 s.
        stack.HoldWonLootFetch(guid);
        if (!stack.IsAbandoned(guid))
        {
            std::printf("FAIL: a refused won-roll fetch is not held out of the walk\n");
            return 1;
        }
        g_now = 1019;
        if (!stack.IsAbandoned(guid))
        {
            std::printf("FAIL: the won-roll pack hold ended before 20 s\n");
            return 1;
        }
        g_now = 1020;
        if (stack.IsAbandoned(guid))
        {
            std::printf("FAIL: a refused won-roll fetch is not tried again after 20 s\n");
            return 1;
        }
        if (!stack.Contains(guid))
        {
            std::printf("FAIL: a refused won-roll fetch was lost instead of kept queued\n");
            return 1;
        }
        if (!stack.HasWonLootFetch(guid))
        {
            std::printf("FAIL: the refused won-roll fetch lost its fetch mark\n");
            return 1;
        }
    }
    {
        // A real player order still skips the guard.
        StubStack stack;
        Player bot;
        stack.bot = &bot;
        ObjectGuid guid;
        guid.raw = 2;
        g_now = 2000;
        stack.NotePlayerOrder(guid);
        if (!stack.Add(guid, true))
        {
            std::printf("FAIL setup: the ordered source did not enter the queue\n");
            return 1;
        }
        if (!stack.HasPlayerOrder(guid))
        {
            std::printf("FAIL: a real player order is not seen by the walk check\n");
            return 1;
        }
        if (LootWalkWakeGuardApplies(true, stack.HasPlayerOrder(guid)))
        {
            std::printf("FAIL: a real player order was guarded\n");
            return 1;
        }
    }
    std::printf("OK\n");
    return 0;
}
"""

ORDERED_SWEEP_SCENARIO = r"""
int main()
{
    StubStack stack;
    Player bot;
    stack.bot = &bot;
    ObjectGuid g[3];
    for (uint32 i = 0; i < 3; ++i)
        g[i].raw = 10 + i;
    g_now = 1000;
    // A player "loot" order names three corpses; each is queued with the order.
    for (int i = 0; i < 3; ++i)
    {
        stack.NotePlayerOrder(g[i]);
        if (!stack.Add(g[i], true))
        {
            std::printf("FAIL setup: ordered corpse %d did not enter the queue\n", i);
            return 1;
        }
    }
    // The automatic "add all loot" sweep re-offers all three with playerOrder=false in between.
    for (int i = 0; i < 3; ++i)
        stack.Add(g[i], false);
    // None may be lowered to an own walk: all three stay ordered and are walked to.
    for (int i = 0; i < 3; ++i)
    {
        if (!stack.HasPlayerOrder(g[i]))
        {
            std::printf("FAIL: the automatic sweep lowered ordered corpse %d\n", i);
            return 1;
        }
        auto it = stack.availableLoot.find(LootTarget(g[i]));
        if (it == stack.availableLoot.end() || !it->playerOrder)
        {
            std::printf("FAIL: the sweep lowered the queued entry flag on corpse %d\n", i);
            return 1;
        }
        if (LootWalkWakeGuardApplies(true, stack.HasPlayerOrder(g[i])))
        {
            std::printf("FAIL: ordered corpse %d was judged as an own walk\n", i);
            return 1;
        }
    }
    std::printf("OK\n");
    return 0;
}
"""

PATROL_SCENARIO = r"""
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "ai/playerbot/policy/combat/MoveOutCollisionPolicy.h"

using namespace ai;

static uint32_t SleepMs(uint32_t d) { return @SLEEP@; }
static bool OwnSpline(bool same, bool launched, uint32_t launchedId, bool running, uint32_t id)
{
    return @OWN_SPLINE@;
}

static StandPullWalkPoint P(float x, float y, float z = 0.0f)
{
    return StandPullWalkPoint{x, y, z};
}
static StandPullIdlePack Pack(float x, float y, float radius, float z = 0.0f)
{
    return StandPullIdlePack{x, y, radius, z};
}
static bool Refused(std::vector<StandPullWalkPoint> const& route, std::vector<StandPullIdlePack> const& packs)
{
    return MoveOutCollisionRouteRefused(route, packs.data(), packs.size());
}

int main()
{
    // t=0: the walk starts to a corpse 20 yd away while the pack is far off. The guarded sleep is capped at 1 s.
    uint32_t now = 0;
    bool asked = false;
    uint32_t askMs = 0;
    if (!LootWalkWakeQuestionDue(false, asked, askMs, now))
    {
        std::printf("FAIL: a new loot target was not asked at once\n");
        return 1;
    }
    asked = true;
    askMs = now;
    std::vector<StandPullWalkPoint> route{P(0, 0), P(0, 20)};
    std::vector<StandPullIdlePack> packs{Pack(50, 10, 10)};
    if (Refused(route, packs))
    {
        std::printf("FAIL setup: the far pack refused the walk\n");
        return 1;
    }
    uint32_t const sleep = SleepMs(3000);
    if (sleep > 1000)
    {
        std::printf("FAIL: a guarded own loot walk slept %u ms, a patrol at 1.5 s was not seen\n", sleep);
        return 1;
    }
    // t=1.0 s: recheck due, pack still far, the walk's own spline 7 runs -> keep the walk, no relaunch.
    now = 1000;
    if (!LootWalkWakeQuestionDue(true, asked, askMs, now))
    {
        std::printf("FAIL: the walk under way was not asked again after 1 s\n");
        return 1;
    }
    asked = true;
    askMs = now;
    route = {P(0, 7), P(0, 20)};
    if (Refused(route, packs))
    {
        std::printf("FAIL setup: the still-far pack refused the walk at 1 s\n");
        return 1;
    }
    if (!OwnSpline(true, true, 7, true, 7))
    {
        std::printf("FAIL: the walk's own running spline was not recognized\n");
        return 1;
    }
    // t=2.0 s: the patrol stepped into the way at 1.5 s; the route is refused and the own spline stops.
    now = 2000;
    if (!LootWalkWakeQuestionDue(true, asked, askMs, now))
    {
        std::printf("FAIL: the walk under way was not asked again at 2 s\n");
        return 1;
    }
    route = {P(0, 14), P(0, 20)};
    packs = {Pack(5, 19, 10)};
    if (!Refused(route, packs))
    {
        std::printf("FAIL: a patrol that stepped in after 1.5 s was not caught by the 1 s recheck\n");
        return 1;
    }
    if (!OwnSpline(true, true, 7, true, 7))
    {
        std::printf("FAIL: the refused walk's own spline was not stopped\n");
        return 1;
    }
    // A run's come/loot walk replaced our spline (id 9): the guard must not stop it.
    if (OwnSpline(true, true, 7, true, 9))
    {
        std::printf("FAIL: the guard stopped a run's walk that replaced the loot spline\n");
        return 1;
    }
    std::printf("OK\n");
    return 0;
}
"""


class LootWalkWiring(unittest.TestCase):
    def setUp(self):
        self.execute = braces(MOVEMENT_CPP, EXECUTE_SIG)

    def test_policy_helpers_and_reuse(self):
        self.assertIn('#include "playerbot/policy/combat/MoveOutCollisionPolicy.h"', MOVEMENT_CPP)
        self.assertIn("kLootWalkWakeRecheckMs = 1000", POLICY)
        self.assertIn("LootWalkWakeQuestionDue(", POLICY)
        self.assertIn("LootWalkWakeGuardApplies(", POLICY)
        self.assertIn("LootWalkWakeSleepMs(", POLICY)
        self.assertIn("LootWalkOwnSpline(", POLICY)
        self.assertIn("MoveOutCollisionRouteRefused(", POLICY)
        self.assertIn("CollisionIdlePacksRead(", self.execute)

    def test_execute_asks_once_and_builds_the_real_route_before_moving(self):
        self.assertEqual(self.execute.count("CollisionIdlePacksRead("), 1)
        read = self.execute.index("CollisionIdlePacksRead(")
        route = self.execute.index("MoveOutCollisionRouteRefused(")
        path = self.execute.index("GetPathTo(")
        move = min(self.execute.index("MoveNear("), self.execute.index("MoveTo("))
        self.assertLess(read, path)
        self.assertLess(path, route)
        self.assertLess(route, move)
        self.assertIn("MoveOutCollisionRouteRefused(route, idlePacks.data(), idlePacks.size())", self.execute)
        self.assertIn("std::vector<ai::StandPullIdlePack> idlePacks", self.execute)

    def test_guard_is_dungeon_or_raid_only_and_not_an_order(self):
        guard = self.execute.index("LootWalkWakeGuardApplies(")
        ordered_at = self.execute.index("bool const orderedLoot")
        ordered_block = self.execute[ordered_at:guard]
        # HIGH 1: the walk check asks the stack's real player-order mark (a peek), never the entry's flag.
        self.assertIn("HasPlayerOrder(loot.guid)", ordered_block)
        self.assertNotIn("loot.playerOrder", ordered_block)
        self.assertIn("LootOrders().Watching(", ordered_block)
        self.assertIn("IsDungeon()", self.execute[:self.execute.index("CollisionIdlePacksRead(")])
        self.assertIn("IsRaid()", self.execute[:self.execute.index("CollisionIdlePacksRead(")])
        self.assertLess(guard, self.execute.index("CollisionIdlePacksRead("))
        # The open world and an ordered loot still run the old walk after the guard block.
        guard_block = block_at(self.execute, "if (wakeGuard)")
        self.assertNotIn("MoveNear(", guard_block)
        self.assertNotIn("MoveTo(", guard_block)
        self.assertLess(self.execute.index("if (wakeGuard)") + len(guard_block), self.execute.index("MoveNear("))

    def test_refused_walk_drops_loot_at_once_on_the_same_stack_and_memory_without_chat(self):
        refused_block = block_at(self.execute, "if (refused)")
        self.assertIn("Abandon(loot.guid)", refused_block)
        self.assertIn("HasWonLootFetch(loot.guid)", refused_block)
        self.assertIn("HoldWonLootFetch(loot.guid)", refused_block)
        self.assertIn('AI_VALUE(LootObjectStack*, "available loot")', self.execute)
        self.assertIn('context->GetValue<LootObject>("loot target")->Set(LootObject())', refused_block)
        self.assertIn("return false;", refused_block)
        self.assertIn("NoteReactionStep(", refused_block)
        self.assertNotIn("Tell", refused_block)
        self.assertLess(self.execute.index("if (refused)"), self.execute.index("MoveNear("))
        self.assertLess(self.execute.index("if (refused)"), self.execute.index("MoveTo("))

    def test_already_walking_rechecks_at_most_once_a_second_and_stops(self):
        self.assertIn("LootWalkWakeQuestionDue(", self.execute)
        self.assertIn("sameLoot", self.execute)
        self.assertIn("wakeAsked", self.execute)
        self.assertIn("wakeAskMs", self.execute)
        self.assertIn("wakeLootGuid", self.execute)
        self.assertIn("wakeWalkLaunched", self.execute)
        self.assertIn("wakeSplineId", self.execute)
        self.assertIn("movespline", self.execute)
        self.assertIn("!bot->movespline->Finalized()", self.execute)
        refused_block = block_at(self.execute, "if (refused)")
        self.assertIn("StopMoving()", refused_block)
        self.assertIn("LootWalkOwnSpline(", refused_block)
        self.assertNotIn("sameLoot && wakeWalkLaunched && walking", refused_block)

    def test_walk_sleep_is_capped_and_running_spline_not_relaunched(self):
        self.assertIn("LootWalkWakeSleepMs(GetDuration())", self.execute)
        self.assertIn("ownWalkUnderWay", self.execute)
        move_block = block_at(self.execute, "if (!ownWalkUnderWay)")
        self.assertIn("MoveNear(", move_block)
        self.assertIn("MoveTo(", move_block)
        self.assertLess(self.execute.index("if (!ownWalkUnderWay)"), self.execute.index("SetDuration(ai::LootWalkWakeSleepMs("))

    def test_state_is_in_the_action_header(self):
        body = class_body(MOVEMENT_H, "MoveToLootAction")
        for field in ("wakeLootGuid", "wakeAskMs", "wakeAsked", "wakeWalkLaunched", "wakeSplineId"):
            self.assertIn(field, body)

    def test_no_new_config_key(self):
        self.assertNotIn("GetBoolDefault", self.execute)
        self.assertNotIn("GetIntDefault", self.execute)
        self.assertNotIn("sConfigMgr", self.execute)
        self.assertNotIn("GetBoolDefault", POLICY)


class LootWalkBehaviour(unittest.TestCase):
    def test_won_roll_with_full_bags_is_guarded_and_waits_20s(self):
        run_cpp(self, stack_harness(WON_ROLL_SCENARIO))

    def test_three_ordered_corpses_survive_a_sweep_between(self):
        run_cpp(self, stack_harness(ORDERED_SWEEP_SCENARIO))

    def test_patrol_after_1_5s_is_seen_and_stops_only_own_spline(self):
        has_sleep = "LootWalkWakeSleepMs(" in POLICY
        has_own = "LootWalkOwnSpline(" in POLICY
        scenario = (PATROL_SCENARIO
                    .replace("@SLEEP@", "LootWalkWakeSleepMs(d)" if has_sleep else "d")
                    .replace("@OWN_SPLINE@",
                             "LootWalkOwnSpline(same, launched, launchedId, running, id)" if has_own
                             else "(same && launched && running)"))
        run_cpp(self, scenario)


class DocsAndChangelog(unittest.TestCase):
    def test_changelog_one_line(self):
        hits = re.findall(r"(?m)^- .*own walk to loot.*idle pack.*$", CHANGELOG)
        self.assertEqual(len(hits), 1)

    def test_dungeon_guide_one_line(self):
        hits = re.findall(r"(?m)^- .*own walk to loot.*idle pack.*$", DOCS)
        self.assertEqual(len(hits), 1)


if __name__ == "__main__":
    unittest.main()
