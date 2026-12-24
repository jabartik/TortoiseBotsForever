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


if __name__ == "__main__":
    unittest.main()
