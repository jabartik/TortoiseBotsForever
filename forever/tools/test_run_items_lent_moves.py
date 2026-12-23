#!/usr/bin/env python3
"""The module's own moves leave a lent stack where it is (lent_move_scenarios.cpp): the pool bag upkeep's emptying of a
bag and the unequip command are cut out of their files and compiled against the in-memory world. Calls g++: build
machines only.

Run: python3 -m unittest forever/tools/test_run_items_lent_moves.py
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402

ROOT = run_give_world.ROOT
POOL = ROOT / "forever" / "src" / "host" / "TbPoolBags.cpp"
UNEQUIP = ROOT / "ai" / "playerbot" / "strategy" / "actions" / "UnequipAction.cpp"


class TheModuleLeavesLentStacks(unittest.TestCase):
    def test_scenarios(self):
        pool = POOL.read_text()
        empty = pool[pool.index("bool DestinationTouchesExcluded("):pool.index("struct SlotAction")]
        unequip = UNEQUIP.read_text()
        unequip = unequip[unequip.index("void UnequipAction::UnequipItem(PlayerbotAI* ai"):]
        code, output = run_give_world.run_scenarios("lent_move_scenarios.cpp", ["TbRunGiveItems.cpp"],
                                                    generated={"bag_empty.inc": empty, "unequip.inc": unequip})
        self.assertEqual(code, 0, output)


if __name__ == "__main__":
    unittest.main()
