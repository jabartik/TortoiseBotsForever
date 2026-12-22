#!/usr/bin/env python3
"""The walk a member makes while the party waits after a pull asks the wait-step policy and the leash's idle-enemy read.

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
    def test_action_searches_once_a_second_and_stays_when_safe(self):
        execute = body(ACTION, "bool WaitForAttackKeepSafeDistanceAction::Execute")
        order = [execute.index(call) for call in
                 ("WaitStepSearchDue(lastSearchMs, now)", "WaitStepIdlePacksRead(ai, bot, packs)",
                  "WaitStepSafeHere(", "GetBestPoint(", "return MoveTo(")]
        self.assertEqual(order, sorted(order))

    def test_point_is_chosen_by_the_policy_from_the_party_side(self):
        best = body(ACTION, "bool WaitForAttackKeepSafeDistanceAction::GetBestPoint")
        self.assertIn("PartySideAngle(target, enemy", best)
        self.assertIn("ChooseWaitStep(partyAngle, packs, pointAt, routeTo, chosen)", best)
        self.assertIn("botPosition.getPathTo(point, bot)", best)
        self.assertNotIn("return botPosition", best)
        side = body(ACTION, "float WaitForAttackKeepSafeDistanceAction::PartySideAngle")
        self.assertIn("StandLeashOfMember(bot, leash", side)
        self.assertIn("LiveGroupMembers(bot->GetGroup())", side)

    def test_idle_enemies_are_the_leashs_read_with_no_second_formula(self):
        read = body(GLUE, "void WaitStepIdlePacksRead")
        self.assertIn('"possible targets no los"', read)
        self.assertIn("StandPullIdlePackRadius(ai, bot, guid)", read)
        self.assertIn("CREATURE_Z_ATTACK_RANGE", read)
        self.assertNotIn("GetAttackDistance", ACTION)
        self.assertNotIn("Cell::", ACTION)


if __name__ == "__main__":
    unittest.main()
