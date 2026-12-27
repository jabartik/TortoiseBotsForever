"""The measured Shadowfang Keep hole policy and its movement entry points."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
MOVEMENT = (ACTIONS / "MovementActions.cpp").read_text()
REACH = (ACTIONS / "ReachTargetActions.h").read_text()
TRACE = (ROOT / "runtime/RunTrace.cpp").read_text()


def body(source, signature):
    first = source.index(signature)
    return source[first:source.index("\n}", first)]


class MeshHoleWiringTest(unittest.TestCase):
    def test_measured_policy_exists(self):
        policy = ROOT / "runtime/MeshHolePolicy.h"
        self.assertTrue(policy.is_file())
        self.assertIn("kShadowfangKeep", policy.read_text())

    def test_point_launches_ask_once(self):
        for signature in ("bool MovementAction::MoveTo2(", "bool MovementAction::LaunchLandWalk(",
                          "bool ai::RunDoorPoint("):
            with self.subTest(signature=signature):
                self.assertEqual(body(MOVEMENT, signature).count("PrepareMeshHoleWalk("), 1)
        self.assertNotIn("PrepareMeshHoleWalk(", body(MOVEMENT, "bool MovementAction::DispatchMovement("))
        point = body(MOVEMENT, "bool ai::RunDoorPoint(")
        self.assertIn("ResumeMeshHolePoint(", point)
        resume = body(MOVEMENT, "static void ResumeMeshHolePoint(")
        self.assertIn("owner->MovementEpoch() == epoch", resume)
        self.assertIn("bot->movespline->GetId() != spline", resume)
        self.assertIn("ai::RunDoorPoint(owner, bot", resume)
        self.assertIn("return MoveTo2(", body(MOVEMENT, "bool MovementAction::MoveTo(uint32 mapId"))
        self.assertIn("if (MoveTo(", body(MOVEMENT, "bool TankFaceAwayAction::Execute("))

    def test_targeted_launches_ask_once(self):
        for signature in ("bool MovementAction::GuardedChase(", "bool MovementAction::GuardedFollow("):
            with self.subTest(signature=signature):
                self.assertEqual(body(MOVEMENT, signature).count("MeshHoleUnitWalk("), 1)
        self.assertEqual(body(MOVEMENT, "bool MovementAction::ChaseNearTarget(").count("MeshHoleUnitWalk("), 1)
        self.assertEqual(REACH.count("MeshHoleUnitWalk("), 1)
        self.assertEqual(body(MOVEMENT, "std::optional<bool> MovementAction::MeshHoleUnitWalk(")
                         .count("PrepareMeshHoleWalk("), 1)

    def test_plan_rows_bypass_the_repair(self):
        prepare = body(MOVEMENT, "std::optional<bool> PrepareMeshHoleWalk(")
        self.assertLess(prepare.index("MeshHolePlanPoint("), prepare.index("MeshHoleEscape("))

    def test_escape_is_bounded_and_traced(self):
        escape = body(MOVEMENT, "std::optional<bool> MeshHoleEscape(")
        for check in ("distance > 16.0f", "tests >= 6", "from.Distance(memo.from) >= 1.0f",
                      "from.z + 1.2f", "end.z + 1.2f", "floor(p) < p.z - 1.0f",
                      "init.MovebyPath(points)", '"mesh-hole no exit"'):
            self.assertIn(check, escape)
        self.assertNotIn("PathGenerator", escape)
        self.assertIn('e.ev = "mesh-hole"', TRACE)


if __name__ == "__main__":
    unittest.main()
