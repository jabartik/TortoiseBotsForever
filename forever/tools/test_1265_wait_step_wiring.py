#!/usr/bin/env python3
"""The walk a member makes while the party waits after a pull is filtered by the wait-step policy and walked as it was read.

Run: python3 -m unittest forever/tools/test_1265_wait_step_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ACTION = (ROOT / "ai/playerbot/strategy/actions/WaitForAttackAction.cpp").read_text()
GLUE = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()


def body(text, signature):
    start = text.index(signature)
    brace = text.index("{", start)
    depth = 0
    for i in range(brace, len(text)):
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        if not depth:
            return text[start:i + 1]
    raise AssertionError("unbalanced braces after " + signature)


class WaitStepWiring(unittest.TestCase):
    def test_a_last_route_ending_near_is_not_reused_and_the_end_is_not_offset(self):
        execute = body(ACTION, "bool WaitForAttackKeepSafeDistanceAction::Execute")
        forget = 'AI_VALUE(LastMovement&, "last movement").setPath(TravelPath());'
        self.assertIn(forget, execute)
        self.assertLess(execute.index(forget), execute.index("return MoveTo("))
        self.assertIn('"move_wait_step"', execute[execute.index("return MoveTo("):])
        self.assertLess(execute.index("WaitStepSearchDue(lastSearchMs, now)"), execute.index("GetBestPoint("))

    def test_the_ring_starts_at_the_bots_own_side_and_is_filtered(self):
        best = body(ACTION, "bool WaitForAttackKeepSafeDistanceAction::GetBestPoint")
        self.assertIn("targetPosition.GetAngleTo(botPosition)", best)
        self.assertIn("ChooseWaitStep(startAngle, startDir, engaged, packs, pointAt, routeTo, chosen)", best)
        self.assertIn("botPosition.getPathTo(point, bot)", best)
        self.assertIn("std::cos(enemy->GetOrientation()), std::sin(enemy->GetOrientation())", best)
        self.assertIn("botPosition.distance(point) > sPlayerbotAIConfig.sightDistance", best)
        self.assertIn("StandLeashJudgeDestination(ai, bot, StandLeashSource::SafeDistance", best)
        self.assertNotIn("return botPosition", best)

    def test_idle_enemies_are_the_leashs_read_with_no_second_formula(self):
        read = body(GLUE, "void WaitStepIdlePacksRead")
        self.assertIn('"possible targets no los"', read)
        self.assertIn("StandPullIdlePackRadius(ai, bot, guid)", read)
        self.assertIn("CREATURE_Z_ATTACK_RANGE", read)
        self.assertNotIn("GetAttackDistance", ACTION)
        self.assertNotIn("Cell::", ACTION)


if __name__ == "__main__":
    unittest.main()
