"""A hunter with Aimed Shot fires Arcane Shot on cooldown again, above a mana floor.

Aimed Shot (19434) and Multi-Shot share one cooldown, Arcane Shot has another, so knowing Aimed Shot must not
switch the Arcane Shot row off. The floor (HunterArcaneShotPolicy.h) is 20 % mana, 40 % inside an instance; a
hunter without Aimed Shot keeps firing whenever he can.

Run: python3 -m unittest tools/test_hunter_arcane_shot_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
TRIGGERS = (ROOT / "ai/playerbot/strategy/hunter/HunterTriggers.h").read_text()


def arcane_trigger():
    start = TRIGGERS.index("class ArcaneShotTrigger")
    return TRIGGERS[start:TRIGGERS.index("\n    };", start)]


class HunterArcaneShotWiring(unittest.TestCase):
    def test_knowing_aimed_shot_does_not_switch_the_row_off(self):
        self.assertNotRegex(arcane_trigger(), r"HasSpell\(19434\)\)\s*return false")

    def test_the_trigger_asks_the_mana_policy(self):
        body = arcane_trigger()
        self.assertIn("HunterArcaneShotManaAllows(bot->HasSpell(19434)", body)
        self.assertIn('AI_VALUE2(uint8, "mana", "self target")', body)
        self.assertIn("IsDungeon()", body)
        self.assertIn('ai->CanCastSpell("arcane shot", target', body)


if __name__ == "__main__":
    unittest.main()
