#!/usr/bin/env python3
"""Wiring pins for TortoiseBots.Run.FollowShutDoorWaitSec (default 0 = off = the base).

Pure rules: tools/test_follow_shut_door_wait_policy.cpp; Tick point 5: tools/test_follow_shut_door_wait_tick.cpp.
The key is read first (key 0 returns before any lookup), only a bot-led five-man run asks and the lead bot never does,
before a follow starts (with its route) and once per 250 ms at most on the next 8 yd of a running follow walk
(spline points, no path query); a cross calls StopMoving and waits. The run does not count him lost and writes one
`door-wait` event per wait.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.FollowShutDoorWaitSec"
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
FOLLOW = "ai/playerbot/strategy/actions/FollowActions.cpp"
MOVES = "ai/playerbot/strategy/actions/MovementActions.cpp"
ORDERS = "forever/src/host/TbOrders.cpp"
FACTS = "forever/src/host/run/TbRunFacts.cpp"
RUN = "forever/src/host/run/TbRun.cpp"
POLICY = "runtime/DungeonRunPolicy.h"
PURE = "runtime/FollowShutDoorWaitPolicy.h"
TUNING = "forever/src/host/run/TbRunTuning.cpp"
TUNING_H = "forever/src/host/run/TbRunTuning.h"


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, "function not found: %s" % signature_regex
    start = source.index("{", m.end() - 1 if source[m.end() - 1] == "{" else m.end())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class KeyAndDocs(unittest.TestCase):
    def test_key_default_zero_and_docs(self):
        tuning = read(TUNING)
        self.assertIn('sConfigMgr->GetIntDefault("TortoiseBots.Run.FollowShutDoorWaitSec", 0), 0, 600', tuning)
        self.assertIn("int FollowShutDoorWaitSec()", read(TUNING_H))
        conf = read("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 0$")
        self.assertIn(f"#    {KEY}", conf)
        docs = read("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `0` |", docs)
        leader = read("docs/play/dungeon-run-leader.md")
        self.assertIn("| `FollowShutDoorWaitSec` | `0` | 0-600 |", leader)
        defaults = read("forever/tools/test_shipped_defaults.py")
        self.assertIn(f"'{KEY}': '0'", defaults)
        self.assertIn(f"'{KEY}'", defaults[defaults.index("UNPROVEN = ("):])
        changelog = read("CHANGELOG.md")
        section = changelog[changelog.index("### Dungeons"):changelog.index("### Playing with bots")]
        line = next((l for l in section.splitlines() if KEY in l), None)
        self.assertIsNotNone(line)
        self.assertLessEqual(len(line), 250)
        for text in (conf, docs, leader, changelog):
            self.assertNotIn("/home/", text)
            self.assertNotIn("runner=", text)


class PureAndTests(unittest.TestCase):
    def test_header_and_table(self):
        policy = read(PURE)
        for needle in ("kSampleMs = 250", "kReachYd = 12.0f", "kAheadYd = 8.0f", "MeetShut", "SeenOpen",
                       "Expire", "TickMember", "MemberDied", "RunEnded", "Waiting", "Free", "StatusText", "EventText"):
            self.assertIn(needle, policy)
        table = read("tools/test_follow_shut_door_wait_policy.cpp")
        self.assertIn('#include "../runtime/FollowShutDoorWaitPolicy.h"', table)
        for needle in ("first met", "open again", "time is up", "second visit", "two members", "two doors", "key 0",
                       "forty", "five"):
            self.assertIn(needle, table.lower())
        self.assertIn("RESULT: PASS", table)
        tick = read("tools/test_follow_shut_door_wait_tick.cpp")
        self.assertIn('#include "../runtime/DungeonRunPolicy.h"', tick)
        self.assertIn("Tick(", tick)
        self.assertIn("waits at the shut gate", tick)
        self.assertIn("FarBringTick", tick)
        self.assertIn("PartyFightsAtLead", tick)


class Glue(unittest.TestCase):
    def test_key_zero_returns_first_and_lead_never_asks(self):
        reach = read(REACH)
        before = function_body(reach, r"bool ai::FollowShutDoorWaitBeforeFollow\(PlayerbotAI\* ai, Player\* bot, float x, float y, float z\)\s*\{")
        net = function_body(reach, r"void ai::FollowShutDoorWaitNet\(PlayerbotAI\* ai, Player\* bot\)\s*\{")
        wait_of = function_body(reach, r"bool ai::FollowShutDoorWaitOf\(Player\* bot, std::uint32_t\* door\)\s*\{")
        gate = function_body(reach, r"FollowDoorWait::Gate FollowDoorGateOf\(PlayerbotAI\* ai, Player\* bot, bool& eligible\)\s*\{")
        for body in (before, net):
            key = body.index("FollowShutDoorWaitSec()")
            state = body.index("FollowDoorStateOf")
            self.assertLess(key, state)
            self.assertIn("<= 0", body[key:state])
            self.assertIn("return", body[key:state])
        key = wait_of.index("FollowShutDoorWaitSec()")
        lookup = wait_of.index("PlayerbotAIStorage::Instance")
        self.assertLess(key, lookup)
        self.assertIn("<= 0", wait_of[key:lookup])
        self.assertIn("return false", wait_of[key:lookup])
        # The route query is only in the before-follow helper; the periodic check reads the live spline.
        self.assertIn("from.GetPathTo(to, bot)", before)
        self.assertNotIn("GetPathTo", net)
        self.assertIn("movespline->_Spline()", net)
        self.assertIn("kReachYd", net)
        self.assertIn("kAheadYd", net)
        self.assertIn("kSampleMs", net)
        self.assertIn("FollowDoorStop(ai, bot)", net)
        self.assertIn("StopMoving()", reach[reach.index("void FollowDoorStop("):reach.index("void FollowDoorNoteWait(")])
        self.assertIn("RunRoleOf(bot) != ai::OwnerRunRole::BotLed", gate)
        self.assertIn("BotLedRunLead(bot)", gate)
        self.assertIn("lead == bot->GetGUID()", gate)
        self.assertIn("gate.lead = false", gate)
        self.assertIn("IsDungeon()", gate)
        self.assertIn("IsRaid()", gate)
        self.assertIn("isRaidGroup()", gate)

    def test_before_follow_and_periodic_hooks(self):
        reach = read(REACH)
        moves = read(MOVES)
        self.assertIn("bool ai::FollowShutDoorWaitBeforeFollow(", reach)
        self.assertIn("void ai::FollowShutDoorWaitNet(", reach)
        self.assertIn("bool ai::FollowShutDoorWaitOf(", reach)
        self.assertIn('std::strcmp(castCancelSite, "move_follow") == 0', moves)
        self.assertIn("followShutDoorPointSplineId = bot->movespline->GetId()", moves)
        self.assertIn("followShutDoorPointSplineId", reach)
        follow = read(FOLLOW)
        self.assertLess(follow.index('#include "playerbot/FollowShutDoorGlue.h"'), follow.index("FollowAction::Execute"))
        self.assertIn("ai::FollowShutDoorWaitBeforeFollow(ai, bot, destX, destY, destZ)", follow)
        self.assertIn('#include "playerbot/FollowShutDoorGlue.h"', moves)
        self.assertIn("ai::FollowShutDoorWaitBeforeFollow(ai, bot, destX, destY, destZ)", moves)
        orders = read(ORDERS)
        self.assertLess(orders.index("ai::SideRoomNet(ai, bot)"), orders.index("ai::FollowShutDoorWaitNet(ai, bot)"))

    def test_run_status_event_and_lost_exclusions(self):
        reach = read(REACH)
        policy = read(POLICY)
        for needle in ("doorWait", "doorWaitDoor", "doorWaitStatus", "DoorWaitStatusText", "StatusLine"):
            self.assertIn(needle, policy)
        self.assertIn('" waits at the shut gate "', read(PURE))
        self.assertIn("r.doorWaitStatus = DoorWaitStatusText(raw)", policy)
        self.assertIn("m.doorWait ||", policy)  # lost clocks leave the waiting member out
        self.assertIn("!m->doorWait", policy)   # far-bring clocks do not run
        facts = read(FACTS)
        self.assertIn('#include "playerbot/FollowShutDoorGlue.h"', facts)
        self.assertIn("FollowShutDoorWaitOf(bot, &waitDoor)", facts)
        self.assertIn("m.doorWait = true", facts)
        self.assertIn("m.doorWaitDoor = waitDoor", facts)
        run = read(RUN)
        self.assertIn('#include "runtime/FollowShutDoorWaitPolicy.h"', run)
        self.assertIn("PendingDoorWaitNote", run)
        self.assertIn("DrainDoorWaitNotes()", run)
        self.assertIn('Note(*rec, nowMs, "door-wait", int32(rec->run.step), text)', run)
        self.assertIn("NoteDoorWait(Player* member, std::uint32_t door, std::uint32_t waitedMs, char const* why)", read("forever/src/host/run/TbRunPlan.h"))
        self.assertIn("void NoteDoorWait(Player* member, std::uint32_t door, std::uint32_t waitedMs, char const* why)", run)
        self.assertIn("FollowShutDoorEndRun(bot, nowMs)", run)
        self.assertIn("ai::FollowShutDoorEndedWait", run)
        self.assertIn("FollowShutDoorEndRun(Player* bot, std::uint32_t nowMs)", reach)


if __name__ == "__main__":
    unittest.main()
