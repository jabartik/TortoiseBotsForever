#!/usr/bin/env python3
"""The item scan cache is read before a bag walk and filled on every return."""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


class ItemScanCacheWiring(unittest.TestCase):
    def test_inventory_parse_checks_and_stores_memo(self):
        source = (ROOT / "ai/playerbot/PlayerbotAIItems.cpp").read_text()
        self.assertIn("inventoryScanMemo.Lookup(UpdateTick(), text, (uint8_t)mask", source)
        self.assertIn("inventoryScanMemo.Store(UpdateTick(), text, (uint8_t)mask", source)
        # The memo keeps guids, never Item*: an item deleted later in the tick
        # fails resolution and the bags are walked again.
        self.assertIn("ai::ResolveItemGuids(cachedGuids", source)
        self.assertIn("bot->GetItemByGuid(guid)", source)
        self.assertIn("item->GetGUID()", source)
        header = (ROOT / "ai/playerbot/PlayerbotAI.h").read_text()
        self.assertIn("ItemScanMemo<std::list<ObjectGuid>> inventoryScanMemo", header)
        self.assertNotIn("ItemScanMemo<std::list<Item*>>", header)

    def test_item_values_do_not_keep_a_second_scan_copy(self):
        values = (ROOT / "ai/playerbot/strategy/values/ItemCountValue.h").read_text()
        self.assertEqual(values.count("Refresh() override { value = Calculate(); lastCheckTime = time(0); }"), 2)


if __name__ == "__main__":
    unittest.main()
