#!/usr/bin/env python3
"""TortoiseBots.Run.RescueArrivalCancel: a pending rescue of a reached point is dropped, at the swim height in water.
Run: python3 -m unittest forever/tools/test_rescue_arrival_cancel_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text()


class RescueArrivalCancelWiringTest(unittest.TestCase):
    def test_the_policy_drops_the_rescue_of_a_reached_point(self):
        policy = text("runtime/DungeonRunPolicy.h")
        self.assertIn("if (Tuning().rescueArrivalCancel && !r.strandOffFloor && !r.skipApproved && r.skipMembersSent == 0", policy)
        self.assertIn("WalkGoalZ(f, p.x, p.y, p.z)) <= kArriveYd)", policy)

    def test_the_glue_keeps_the_swim_height_through_the_rescue(self):
        self.assertIn("inline bool KeepWalkSwimGoal(", text("forever/src/host/run/TbRunFactsPure.h"))
        self.assertIn("fx::KeepWalkSwimGoal(rec.run, f);", text("forever/src/host/run/TbRunFacts.cpp"))

if __name__ == "__main__":
    unittest.main()
