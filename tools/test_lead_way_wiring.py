"""Wiring for the bot-led long-way rule: outside a fight and never for the tank, a member does not start a way to a near
tank that is over 3 times the straight line and over 120 yards; he stands, retries every 2 seconds and walks after 20
seconds without a change. Player-led groups are unchanged and a long way through a shut door stays with the door rules.

Run: python3 -m unittest tools/test_lead_way_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
POLICY = "ai/playerbot/policy/move/LeadRoutePolicy.h"
GLUE = "ai/playerbot/LeadWayGlue.h"
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
MOVES = "ai/playerbot/strategy/actions/MovementActions.cpp"
LAST = "ai/playerbot/strategy/values/LastMovementValue.h"
DOCS = "docs/play/dungeon-run-leader.md"
PURE = "tools/test_lead_route_policy.cpp"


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


class PureRule(unittest.TestCase):
    def test_limits_and_gates(self):
        policy = read(POLICY)
        for needle in ("kLeadWayRatio = 3.0f", "kLeadWayMinYd = 120.0f", "kLeadWayNearYd = 100.0f",
                       "kLeadWayRetryMs = 2000", "kLeadWayGiveUpMs = 20000", "LeadWayWaitWanted",
                       "LeadWayBefore", "LeadWayRefuse", "LeadWayGiveUp"):
            self.assertIn(needle, policy)
        rule = function_body(policy, r"inline bool LeadWayWaitWanted\(")
        for line in ("botLed", "!inFight", "!isTank", "tankAlive", "kLeadWayNearYd", "kLeadWayMinYd",
                     "kLeadWayRatio * straightYd"):
            self.assertIn(line, rule)
        self.assertNotIn("shutDoor", rule)
        test = read(PURE)
        for pos in ("2098.75f, 1789.89f, 74.69f", "2093.81f, 1769.92f, 78.87f", "2093.02f, 1784.95f, 75.27f",
                    "2096.92f, 1785.81f, 75.31f", "2098.03f, 1733.86f, 78.36f"):
            self.assertIn(pos, test)
        for needle in ("spiral stair", "20 s", "a fight begins", "never the tank", "player-led"):
            self.assertIn(needle, test)


class MemberSide(unittest.TestCase):
    def test_glue_gates_and_state(self):
        glue = read(GLUE)
        self.assertIn("LeadWayWaitBeforeWalk", glue)
        last = read(LAST)
        self.assertIn("LeadWayRefusal leadWay;", last)
        reach = read(REACH)
        body = function_body(reach, r"bool ai::LeadWayWaitBeforeWalk\(")
        for needle in ("RunRoleOf(bot) == ai::OwnerRunRole::BotLed", "BotInRunningRun(bot)", "IsRaid()",
                       "ai->IsRealPlayer()", "PlayerbotAI::IsTank(bot", "bot->IsInCombat()",
                       "BotLedRunLeadOfParty(bot)", "LeadWayBefore(", "LeadWayWaitWanted(", "PathLengthCompat(",
                       "FirstShutDoorOnRoute(", "LeadWayRefuse(", "LeadWayGiveUp(",
                       "wait = {};"):
            self.assertIn(needle, body)
        self.assertEqual(body.count("StopLeadWayWalk(ai);"), 2)
        self.assertRegex(body, r"if \(step == LeadWayStep::Stand\)\s*\{\s*StopLeadWayWalk\(ai\);\s*return true;")
        self.assertRegex(body, r"LeadWayRefuse\([^\n]+\);\s*StopLeadWayWalk\(ai\);\s*return true;")
        stop = function_body(reach, r"void StopLeadWayWalk\(")
        self.assertIn("ai::StopPlayerGroundWalk(ai);\n    ai->StopMoving();", stop)

    def test_follow_and_reach_leader_walks_ask(self):
        moves = read(MOVES)
        follow = function_body(moves, r"bool MovementAction::Follow\(Unit\* target, float distance, float angle\)")
        self.assertIn("LeadWayWaitBeforeWalk(", follow)
        move2 = function_body(moves, r"bool MovementAction::MoveTo2\(")
        self.assertIn("LeadWayWaitBeforeWalk(", move2)
        self.assertIn('action == "follow" || action == "reach leader"', move2)
        self.assertIn('action == "move_follow"', move2)
        self.assertIn("MOVE_FAIL_LEAD_UNREACHABLE", move2)

    def test_the_path_search_is_skipped_from_100_yards_away(self):
        reach = read(REACH)
        body = function_body(reach, r"bool ai::LeadWayWaitBeforeWalk\(")
        guard = body.index("if (straightYd >= kLeadWayNearYd)")
        path = body.index("PathGenerator path(bot);")
        self.assertLess(guard, path)
        self.assertIn("return clear();", body[guard:path])

    def test_docs_follow_the_code(self):
        docs = read(DOCS)
        self.assertIn("long way", docs.lower())
        self.assertIn("120", docs)


if __name__ == "__main__":
    unittest.main()
