#!/usr/bin/env python3
"""TortoiseBots #1747: a mage under attack started Evocation and was hit through the channel.

The cast is refused as impossible while a unit attacks the mage, so the row's own "mana potion" alternative
takes its turn. A player's order still casts.

    python3 forever/tools/test_1747_evocation_attacked_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MAGE = ROOT / "ai/playerbot/strategy/mage"
ACTIONS = (MAGE / "MageActions.h").read_text(encoding="utf-8")
STRATEGY = (MAGE / "MageStrategy.cpp").read_text(encoding="utf-8")


class EvocationAttackedWiring(unittest.TestCase):
    def action(self):
        start = ACTIONS.index("class CastEvocationAction")
        return ACTIONS[start:ACTIONS.index("class CastCounterspellOnEnemyHealerAction", start)]

    def test_no_evocation_while_attacked(self):
        body = self.action()
        self.assertIn("bool isPossible() override", body)
        self.assertIn("if (!CastSpellAction::isPossible())", body)
        self.assertIn('return playerOrder || AI_VALUE(uint8, "my attacker count") == 0;', body)

    def test_the_row_falls_through_to_the_potion(self):
        self.assertIn('ACTION_NODE_A(evocation, "evocation", "mana potion");', STRATEGY)


if __name__ == "__main__":
    unittest.main()
