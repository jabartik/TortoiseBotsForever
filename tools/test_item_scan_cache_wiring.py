#!/usr/bin/env python3
"""The item scan cache is read before a bag walk and filled on every return."""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


class ItemScanCacheWiring(unittest.TestCase):
    def test_inventory_parse_checks_and_stores_memo(self):
        source = (ROOT / "ai/playerbot/PlayerbotAIItems.cpp").read_text()
        self.assertIn("InventoryShape()", source)
        self.assertIn("inventoryScanMemo.Lookup(shape, nowSec, text, (uint8_t)mask", source)
        self.assertIn("inventoryScanMemo.Store(shape, nowSec, text, (uint8_t)mask", source)
        # The memo keeps guids, never Item*: an item deleted later in the tick
        # fails resolution and the bags are walked again.
        self.assertIn("ai::ResolveItemGuids(cachedGuids", source)
        self.assertIn("bot->GetItemByGuid(guid)", source)
        self.assertIn("item->GetGUID()", source)
        header = (ROOT / "ai/playerbot/PlayerbotAI.h").read_text()
        self.assertIn("ItemScanMemo<std::list<ObjectGuid>> inventoryScanMemo", header)
        self.assertNotIn("ItemScanMemo<std::list<Item*>>", header)

    def test_item_values_do_not_keep_item_pointers_across_ticks(self):
        values = (ROOT / "ai/playerbot/strategy/values/ItemCountValue.h").read_text()
        self.assertNotIn("std::list<Item*> value", values)
        policy = (ROOT / "ai/playerbot/policy/item/ItemScanCachePolicy.h").read_text()
        self.assertIn("kSlots = 32", policy)
        self.assertIn("SyncShape(shape)", policy)


if __name__ == "__main__":
    unittest.main()
