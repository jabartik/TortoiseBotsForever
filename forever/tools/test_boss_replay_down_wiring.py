#!/usr/bin/env python3
"""A boss row this run ended down is not waited out and skipped when a wipe replays it.
Run: python3 -m unittest forever/tools/test_boss_replay_down_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text()


class BossReplayDownWiringTest(unittest.TestCase):
    def test_both_boss_down_ends_remember_the_row(self):
        policy = text("runtime/DungeonRunPolicy.h")
        self.assertEqual(policy.count("r.bossStepsDown.insert(r.step);"), 2)
        self.assertIn("if (r.bossStepsDown.count(r.step) && !r.bossReadAliveRows.count(r.step) && f.bossSearchRead && f.bossSearchNoSpawn)", policy)

    def test_the_instance_is_asked_for_a_replayed_row(self):
        self.assertIn("for (std::size_t const down : r.bossStepsDown)", text("forever/src/host/run/TbRunFactsPure.h"))

if __name__ == "__main__":
    unittest.main()
