#!/usr/bin/env python3
"""Cloud landing checks on ordinary movement entry points."""

import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()


def body(signature, source=MOVE):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class CloudWalkWiringTest(unittest.TestCase):
    def test_turn_cache_and_existing_switches(self):
        clouds = body("MovementAction::CloudsForWalk(")
        self.assertIn("hazardWalkOutFirm", clouds)
        self.assertIn("KeepLandingOn(bot)", clouds)
        self.assertIn("StandLeashSource::Hazard", clouds)
        self.assertIn("IsReaction()", clouds)
        self.assertIn('ai->RunHoldActive() && getName() == "return to stay position"', clouds)
        self.assertIn('!AI_VALUE(LastMovement&, "last movement").stayWalk.reached', clouds)
        self.assertIn("CreatureGroundCloudsThisTurn(ai, bot)", clouds)
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        cache = body("::CreatureGroundCloudsThisTurn(", near)
        self.assertLess(cache.index("UpdateTick()"), cache.index("ReadDamagingDynObjHazards("))

    def test_point_walk_checks_before_pathfinding_and_before_launch(self):
        move = body("bool MovementAction::MoveTo2(")
        self.assertLess(move.index("CloudWalkVerdict("), move.index("ResolveMovePath("))
        self.assertIn("movePath.addPath(cloudRoute)", move)
        dispatch = body("bool MovementAction::DispatchMovement(")
        self.assertLess(dispatch.index("CloudWalkVerdict("), dispatch.index("mm.MovePoint("))
        self.assertIn("CloudWalkVerdict(clouds, pointPath.back()", dispatch)

    def test_native_follow_and_chase_check_before_starting(self):
        follow = body("bool MovementAction::Follow(Unit* target, float distance, float angle)")
        self.assertLess(follow.index("CloudWalkVerdict("), follow.index("mm.MoveFollow("))
        chase = body("bool MovementAction::ChaseTo(")
        self.assertLess(chase.index("CloudWalkVerdict("), chase.index("mm.MoveChase("))

    def test_the_heal_walk_reads_its_patient(self):
        verdict = body("CloudWalk MovementAction::CloudWalkVerdict(")
        self.assertIn('getName() == "reach party member to heal"', verdict)
        self.assertIn('AI_VALUE(Unit*, "party member to heal")', verdict)
        self.assertIn("health = patient->GetHealthPct();", verdict)
        self.assertIn("CloudHealUrgent(healed->GetHealthPct())", body("static bool HealsOtherInNeed("))


if __name__ == "__main__":
    unittest.main()
