#!/usr/bin/env python3
"""The run's potions against the real host files in an in-memory world (run_give_world.py): loot that joins a stack,
drinking, crashes, teleports, tanks and full bags. Calls g++.

Run: python3 -m unittest forever/tools/test_run_potions_world.py
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402

HOST_FILES = ["TbRunGiveItems.cpp", "TbRunPotions.cpp"]


class RunPotionsInTheWorld(unittest.TestCase):
    def test_potions_are_given_counted_and_taken_back(self):
        potions = (run_give_world.RUN / "TbRunPotions.h").read_text()
        ledger = (run_give_world.RUN / "TbRunGiveItems.h").read_text()
        defines = [name for name, there in (
            ("HAS_TAKE_BACK_TICK", "void TickRunPotionTakeBacks();" in potions),
            ("HAS_ITEM_TICK", "void TickRunItemTakeBacks();" in ledger),
            ("HAS_USE_HOOK", "void NoteRunItemUsed(" in ledger),
            ("HAS_STARTUP_SETTLEMENT", "void SettleLeftoverRunItems();" in ledger),
        ) if there]
        code, output = run_give_world.run_scenarios("potion_scenarios.cpp", HOST_FILES, defines)
        self.assertEqual(code, 0, output)


if __name__ == "__main__":
    unittest.main()
