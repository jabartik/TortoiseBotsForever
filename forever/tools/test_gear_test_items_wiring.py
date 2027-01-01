#!/usr/bin/env python3
"""Wiring pins for the retired/test-item gear rule at every auto-gear caller.

The rule itself is pure (runtime/policy/provision/GearBlacklistPolicy.h and
GearSourceTierPolicy.h); this reads that the five callers ask the shared
basic gate (retired name, no known source, green above 65 / blue above 75).

Run: python3 -m unittest forever/tools/test_gear_test_items_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


class GearTestItemsWiring(unittest.TestCase):
    def test_gearup_uses_the_basic_gate(self):
        text = read("forever/src/host/TbGearup.cpp")
        gear = text.partition("void GearUpTarget(")[2].partition("} // namespace")[0]
        self.assertIn("if (!gear::SourceGateAllows(candidate.itemId, true))\n                continue;", gear)

    def test_hire_kit_load_filters_rows(self):
        text = read("forever/src/host/hire/TbHireTiers.cpp")
        load = text[text.index("void LoadAtStartup()"):text.index("void RegisterScripts()")]
        self.assertIn("gear::SourceGateAllows(row.itemId, true)", load)

    def test_pool_gear_and_upgrade_pass_use_the_basic_gate(self):
        self.assertIn("SourceGateAllowsAtLevel(c.itemId, level)", read("forever/src/host/gear/TbGearGen.cpp"))
        self.assertIn("SourceGateAllowsAtLevel(c.itemId, level)", read("forever/src/host/TbAutogear.cpp"))
        self.assertIn("SourceGateAllows(itemProto->GetId(), true)", read("ai/playerbot/strategy/values/ItemUsageValue.cpp"))

    def test_auction_house_buying_uses_the_basic_gate(self):
        self.assertIn("SourceGateAllows(proto->GetId(), true)", read("forever/src/host/TbHostAhMarketBuy.cpp"))
        self.assertIn("SourceGateAllows(proto->GetId(), true)", read("ai/playerbot/strategy/actions/AhAction.cpp"))


if __name__ == "__main__":
    unittest.main()
