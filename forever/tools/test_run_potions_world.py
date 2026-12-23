#!/usr/bin/env python3
"""The run's potions against the real host files in an in-memory world (run_give_world.py, potion_scenarios.cpp): own
stacks and loot, drinking, a crash, leavers and real players. Calls g++: build machines only.

Run: python3 -m unittest forever/tools/test_run_potions_world.py
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402

HOST_FILES = ["TbRunGiveItems.cpp", "TbRunPotions.cpp"]


class RunPotionsInTheWorld(unittest.TestCase):
    def test_potions_are_given_drunk_and_taken_back(self):
        code, output = run_give_world.run_scenarios("potion_scenarios.cpp", HOST_FILES)
        self.assertEqual(code, 0, output)


if __name__ == "__main__":
    unittest.main()
