#!/usr/bin/env python3
"""The host half of the lockpick read (open_lock_scenarios.cpp): the real TbRunGiveItems.cpp against the in-memory world.
ReadNeedFacts finds the leg's door near the lead bot, reads its lock need and records the living rogue bot whose own
Lockpicking reaches it, with BotKeysForPlayers off or on. Calls g++: run it on a build machine only.

Run: python3 -m unittest forever/tools/test_run_open_lock_world.py
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402


class OpenLockHostRead(unittest.TestCase):
    def test_scenarios(self):
        code, output = run_give_world.run_scenarios("open_lock_scenarios.cpp", ["TbRunGiveItems.cpp"])
        self.assertEqual(code, 0, output)


if __name__ == "__main__":
    unittest.main()
