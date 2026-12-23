"""Wiring pins for TortoiseBots.Run.HoldUnreachableLead: MoveTo2 asks LeadRoutePolicy.h before it keeps or walks a route.

Run: python3 -m unittest tools/test_lead_route_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()


class LeadRoute(unittest.TestCase):
    def test_the_walk_is_judged_before_the_route_is_kept(self):
        move = MOVE[MOVE.index("bool MovementAction::MoveTo2("):]
        ask = move.index("!exactPath && !orderedNow && WalksAwayFromFightingLead(bot, ai, getName(), movePath, endPos)")
        self.assertLess(move.index("ResolveMovePath(startPos, endPos"), ask)
        self.assertLess(ask, move.index("lastMove.setPath(movePath);"))
        refusal = move[ask:move.index("lastMove.setPath(movePath);")]
        self.assertIn("lastMove.setPath(TravelPath());", refusal)
        self.assertIn("ai->StopMoving();", refusal)
        self.assertIn("MOVE_FAIL_LEAD_UNREACHABLE", refusal)

    def test_only_a_members_follow_walks_while_the_lead_fights(self):
        ask = MOVE[MOVE.index("bool WalksAwayFromFightingLead("):]
        ask = ask[:ask.index("\n    }\n")]
        self.assertIn("Tuning().holdUnreachableLead", ask)
        self.assertIn('action != "follow" && action != "reach leader"', ask)
        self.assertIn("RunLeadOf(bot, ai)", ask)
        self.assertIn("!lead->IsInCombat()", ask)


if __name__ == "__main__":
    unittest.main()
