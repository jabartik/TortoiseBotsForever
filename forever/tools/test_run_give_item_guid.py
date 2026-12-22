#!/usr/bin/env python3
"""The run give ledger's login cleanup deletes only an item the bot holds, of the row's entry. Compiles the real
TbRunGiveItems.cpp against an in-memory world (run_give_world.py): calls g++.

Run: python3 -m unittest forever/tools/test_run_give_item_guid.py
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402


class LoginCleanupAfterACrash(unittest.TestCase):
    def test_only_the_bots_own_ledger_item_is_deleted(self):
        code, output = run_give_world.run_scenarios("cleanup_scenarios.cpp",
                                                    ["TbRunGiveItems.cpp", "TbRunPotions.cpp"])
        self.assertEqual(code, 0, output)


if __name__ == "__main__":
    unittest.main()
