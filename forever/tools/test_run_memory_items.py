#!/usr/bin/env python3
"""The items a dungeon run hands its bots exist only in memory: the real TbRunGiveItems.cpp against the in-memory world
of run_give_fakes/ (memory_scenarios.cpp). Calls g++: build machines only."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_give_world import ROOT, run_scenarios  # noqa: E402


class RunItemsLiveOnlyInMemory(unittest.TestCase):
    def test_scenarios(self):
        host = (ROOT / "forever" / "src" / "host" / "run" / "TbRunGiveItems.h").read_text()
        defines = ("HAS_RUN_ITEM_SWEEP",) if "SweepRunItems" in host else ()
        code, output = run_scenarios("memory_scenarios.cpp", ["TbRunGiveItems.cpp"], defines)
        self.assertEqual(code, 0, output)


if __name__ == "__main__":
    unittest.main()
