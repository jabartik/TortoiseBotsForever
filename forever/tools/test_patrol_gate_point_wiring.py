#!/usr/bin/env python3
"""The patrol gate's direction test reads the way a patrol walks now, not only where its spline ends."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(path):
    return (ROOT / path).read_text(encoding="utf-8")


class PatrolGatePoint(unittest.TestCase):
    def test_the_host_reads_the_points_still_to_come(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("fx::PatrolWalkPoint(fx::PatrolPoint{o.x, o.y, o.z}, ahead,", facts)
        self.assertIn("creature->movespline->_currentSplineIdx() + 1", facts)

    def test_the_scan_reaches_the_approach_band(self):
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("DungeonRun::StandPullClearYd(*step) + DungeonRun::kPatrolGateApproachYd", pure)

    def test_a_capture_carries_the_key(self):
        self.assertIn("patrolGateDirection", text("runtime/DecisionCaptureCodec.h"))
        self.assertIn('TuneBool(tune, "patrolGateDirection"', text("tools/DecisionReplay.h"))


if __name__ == "__main__":
    unittest.main()
