"""The checked ledge and hazard splines must survive idle initialization."""
import unittest
from pathlib import Path


MOVES = (Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text(
    encoding="utf-8"
)
LEDGE = MOVES.split("bool MovementAction::StepDownOffLedge(", 1)[1].split("\n}\n", 1)[0]


class RawSplineWiring(unittest.TestCase):
    def test_ledge_starts_idle_before_launching_the_two_legs(self):
        self.assertRegex(LEDGE, r"mm\.MoveIdle\(\);[^\n]*\n\s*mm\.Update\(0\);")
        self.assertLess(LEDGE.index("mm.Update(0);"), LEDGE.index("init.Launch()"))
        self.assertIn("init.MovebyPath(legs);", LEDGE)

    def test_ledge_only_counts_a_successful_launch(self):
        stepped = "ledgeStepDown.Probed(nowMs, LedgeProbeResult::Stepped);"
        self.assertEqual(LEDGE.count(stepped), 1)
        self.assertRegex(LEDGE, r"launchMs = init\.Launch\(\);\s*if \(launchMs <= 0\)\s*\{\s*"
                         r"ledgeStepDown\.Probed\(nowMs, LedgeProbeResult::NotStuck\);\s*return false;\s*\}\s*"
                         r"ledgeStepDown\.Probed\(nowMs, LedgeProbeResult::Stepped\);")
        self.assertRegex(LEDGE, r"if \(ex \* ex[^\n]+\)\s*\{\s*"
                         r"ledgeStepDown\.Probed\(nowMs, LedgeProbeResult::NotStuck\);\s*return false;")

    def test_hazard_detour_starts_idle_before_launch(self):
        chase = MOVES.split("bool MovementAction::ChaseNearTarget(", 1)[1].split("\n}\n", 1)[0]
        hazard = chase.split("if (hazardPath)\n", 1)[1].split("return true;", 1)[0]
        self.assertRegex(hazard, r"mm\.MoveIdle\(\);[^\n]*\n\s*mm\.Update\(0\);")
        self.assertLess(hazard.index("mm.Update(0);"), hazard.index("init.Launch()"))
