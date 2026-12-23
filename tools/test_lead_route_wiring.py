"""Wiring pins for TortoiseBots.Run.HoldUnreachableLead: MoveTo2 asks LeadRoutePolicy.h before it keeps or walks a route.

Run: python3 -m unittest tools/test_lead_route_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()


class LeadRoute(unittest.TestCase):
    def setUp(self):
        self.move = MOVE[MOVE.index("bool MovementAction::MoveTo2("):]
        self.search = self.move.index("ResolveMovePath(startPos, endPos")
        self.judge = self.move.index("heldBy && RouteLeadsAwayFrom(bot, heldBy, movePath, endPos)")

    def test_a_remembered_refusal_is_answered_before_the_search(self):
        early = self.move[:self.search]
        self.assertIn("LeadHoldingWalk(bot, ai, getName(), lastMove.leadRoute, holdNowMs)", early)
        self.assertIn("ai::LeadRouteRefusedAgain(lastMove.leadRoute,", early)

    def test_the_walk_is_judged_before_the_route_is_kept(self):
        keep = self.move.index("lastMove.setPath(movePath);")
        self.assertLess(self.search, self.judge)
        self.assertLess(self.judge, keep)
        refusal = self.move[self.judge:keep]
        for line in ("ai::LeadRouteRefuse(lastMove.leadRoute,", "lastMove.setPath(TravelPath());", "ai->StopMoving();",
                     "MOVE_FAIL_LEAD_UNREACHABLE", "lastMove.leadRoute = {};"):
            self.assertIn(line, refusal)

    def test_only_a_members_follow_walks_and_also_after_the_fight(self):
        ask = MOVE[MOVE.index("Player* LeadHoldingWalk("):]
        ask = ask[:ask.index("\n    }\n")]
        self.assertIn("Tuning().holdUnreachableLead", ask)
        self.assertIn('action != "follow" && action != "reach leader"', ask)
        self.assertIn("RunLeadOf(bot, ai)", ask)
        self.assertIn("ai::LeadRouteHoldApplies(refusal, lead->IsInCombat(),", ask)
        judged = MOVE[MOVE.index("bool RouteLeadsAwayFrom("):]
        self.assertIn("sPlayerbotAIConfig.spellDistance", judged[:judged.index("\n    }\n")])


if __name__ == "__main__":
    unittest.main()
