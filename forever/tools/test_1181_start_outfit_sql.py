"""Checks for #1181: the 12 non-vanilla race/class combinations have valid start-outfit SQL rows.

Run: python3 -m unittest forever/tools/test_1181_start_outfit_sql.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SQL_PATH = ROOT / "forever/sql/world/2026_12_10_01_tortoisebots_start_outfit_items.sql"
ROW_RE = re.compile(r"^\((\d+),\s*(\d+),\s*(\d+),\s*(-?\d+)\)[,;]$")

EXPECTED_PAIRS = {
    (2, 5),   # Orc Priest
    (3, 8),   # Dwarf Mage
    (3, 9),   # Dwarf Warlock
    (4, 8),   # Night Elf Mage
    (4, 9),   # Night Elf Warlock
    (5, 3),   # Undead Hunter
    (6, 2),   # Tauren Paladin
    (6, 5),   # Tauren Priest
    (6, 8),   # Tauren Mage
    (6, 9),   # Tauren Warlock
    (7, 3),   # Gnome Hunter
    (8, 11),  # Troll Druid
}

HEARTHSTONE = 6948
WATER = 159
FOODS = {117, 4536, 4540, 4604}
WEAPONS_BY_CLASS = {
    2: {2361},
    3: {2092, 2504, 2508},
    5: {36},
    8: {35},
    9: {2092},
    11: {35},
}


class StartOutfitSqlTest(unittest.TestCase):
    def setUp(self):
        self.raw = SQL_PATH.read_text(encoding="utf-8")
        self.rows = []
        for line in self.raw.splitlines():
            m = ROW_RE.match(line.strip())
            if m:
                self.rows.append(tuple(int(g) for g in m.groups()))

    def test_idempotent_and_well_formed(self):
        self.assertIn("INSERT IGNORE INTO `playercreateinfo_item`", self.raw)
        self.assertNotIn("`world`.", self.raw)
        self.assertTrue(self.raw.endswith(";\n"))

    def test_covers_all_twelve_missing_combinations(self):
        pairs = {(r, c) for r, c, _, _ in self.rows}
        self.assertEqual(pairs, EXPECTED_PAIRS)

    def test_no_duplicate_keys_and_valid_tinyint_amounts(self):
        seen = set()
        for r, c, item_id, amount in self.rows:
            key = (r, c, item_id)
            self.assertNotIn(key, seen, f"duplicate row {key}")
            seen.add(key)
            # playercreateinfo_item.amount is signed tinyint (int8) in ObjectMgr::LoadPlayerInfo.
            self.assertGreaterEqual(amount, 1)
            self.assertLessEqual(amount, 127)

    def test_each_pair_has_weapon_food_water_and_hearthstone(self):
        by_pair = {}
        for r, c, item_id, amount in self.rows:
            by_pair.setdefault((r, c), {})[item_id] = amount
        for pair in EXPECTED_PAIRS:
            items = by_pair[pair]
            _, cls = pair
            self.assertIn(HEARTHSTONE, items, f"{pair} missing hearthstone")
            self.assertIn(WATER, items, f"{pair} missing water")
            self.assertTrue(any(f in items for f in FOODS), f"{pair} missing food")
            self.assertTrue(
                any(w in items for w in WEAPONS_BY_CLASS[cls]),
                f"{pair} missing class weapon",
            )


if __name__ == "__main__":
    unittest.main()
