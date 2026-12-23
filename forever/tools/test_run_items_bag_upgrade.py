#!/usr/bin/env python3
"""A bag upgrade leaves lent items where they are (bag_upgrade_scenarios.cpp): the move of the old bag's contents is cut
out of EquipAction.cpp and compiled against the in-memory world. Calls g++: build machines only.

Run: python3 -m unittest forever/tools/test_run_items_bag_upgrade.py
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402

EQUIP = run_give_world.ROOT / "ai" / "playerbot" / "strategy" / "actions" / "EquipAction.cpp"


class ABagUpgradeLeavesLentItems(unittest.TestCase):
    def test_scenarios(self):
        source = EQUIP.read_text()
        start = source.index("auto tryStoreElsewhere")
        block = source[start:source.index("if (!contentsMoved || !oldBagBag->IsEmpty())", start)]
        code, output = run_give_world.run_scenarios("bag_upgrade_scenarios.cpp", ["TbRunGiveItems.cpp"],
                                                    generated={"bag_evacuation.inc": block})
        self.assertEqual(code, 0, output)


if __name__ == "__main__":
    unittest.main()
