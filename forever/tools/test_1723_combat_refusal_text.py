#!/usr/bin/env python3
"""TortoiseBots #1723: an equip refused because of combat said "I am not in combat", the opposite of the reason.

    python3 forever/tools/test_1723_combat_refusal_text.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = (ROOT / "ai/playerbot/strategy/actions/InventoryChangeFailureAction.cpp").read_text(encoding="utf-8")


class CombatRefusalText(unittest.TestCase):
    def test_the_combat_code_says_it_cannot_be_done_in_combat(self):
        match = re.search(r'case EQUIP_ERR_NOT_IN_COMBAT:\s*return "([^"]*)";', SOURCE)
        self.assertIsNotNone(match)
        self.assertEqual(match.group(1), "I can't do that in combat")


if __name__ == "__main__":
    unittest.main()
