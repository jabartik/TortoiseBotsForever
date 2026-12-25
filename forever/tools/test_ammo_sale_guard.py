#!/usr/bin/env python3
"""The guarded ammo sale check against the real host files in the in-memory world: the exit guard knows the registry,
the loot mark and the hire rule, so a pool bot cannot sell its login rounds, also after a second login. Calls g++:
run this on a build machine only (vm-test).

Run: python3 -m unittest forever/tools/test_ammo_sale_guard.py
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402

ROOT = run_give_world.ROOT
HOST = ROOT / "forever" / "src" / "host"


def cut(path, signature):
    source = path.read_text()
    start = source.index(signature)
    return source[start:source.index("\n}\n", start) + 3]


class AmmoSaleGuard(unittest.TestCase):
    def test_scenarios(self):
        pieces = {
            "guard.inc": cut(HOST / "TbPoolBags.cpp", "bool HireItemMayLeave(Player* bot, Item* item)"),
            "sell.inc": cut(HOST / "TbHostTown.cpp", "bool SellItem(Player* bot, Creature* vendor"),
        }
        code, output = run_give_world.run_scenarios(
            "sale_guard_scenarios.cpp",
            ["TbRunGiveItems.cpp", "../TbPartyAmmo.cpp", "../TbFreeAmmo.cpp"],
            generated=pieces)
        self.assertEqual(code, 0, output)


if __name__ == "__main__":
    unittest.main()
