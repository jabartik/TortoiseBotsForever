#!/usr/bin/env python3
"""TortoiseBots.Run.ReplanWalkToStand: a placed pull row walks to its stand row before the pull.
Run: python3 -m unittest forever/tools/test_replan_walk_to_stand_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text()


class ReplanWalkToStandWiringTest(unittest.TestCase):
    def test_the_walk_runs_before_the_pull_and_holds_the_rest_back(self):
        policy = text("runtime/DungeonRunPolicy.h")
        self.assertIn("if (s->kind == PlanStepKind::Pull && ReplanStandWalk(r, f, dt, order))", policy)
        self.assertIn("ReplanStandWalkPending(r, f);", policy)
        self.assertIn("Tuning().replanWalkToStand", policy)

if __name__ == "__main__":
    unittest.main()
