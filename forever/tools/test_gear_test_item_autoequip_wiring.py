#!/usr/bin/env python3
"""A bot that looks through its bags by itself never wears a developer test item; an order still does (#1319)."""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EQUIP = (ROOT / "ai/playerbot/strategy/actions/EquipAction.cpp").read_text(encoding="utf-8")


class GearTestItemAutoEquip(unittest.TestCase):
    def test_the_bag_look_asks_the_rule_once(self):
        upgrades = EQUIP.split("bool EquipUpgradesAction::Execute(", 1)[1]
        self.assertEqual(upgrades.count("TortoiseBots::gear::GearItemIsRetired(item->GetEntry())"), 1)

    def test_an_order_does_not_ask_it(self):
        orders = EQUIP.split("bool EquipUpgradesAction::Execute(", 1)[0]
        self.assertNotIn("GearItemIsRetired(", orders)


if __name__ == "__main__":
    unittest.main()
