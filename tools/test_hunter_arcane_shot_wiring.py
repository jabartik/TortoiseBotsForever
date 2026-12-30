"""A hunter with Aimed Shot fires Arcane Shot with mana to spare (above 80 %), or while moving above 40 %.

Aimed Shot (19434) and Multi-Shot share one cooldown, Arcane Shot has another, so knowing Aimed Shot must not
switch the Arcane Shot row off. The floors are in HunterArcaneShotPolicy.h, and both the trigger and the action
(Aimed Shot's fallback) enforce them; a hunter without Aimed Shot keeps firing whenever he can.

Run: python3 -m unittest tools/test_hunter_arcane_shot_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
TRIGGERS = (ROOT / "ai/playerbot/strategy/hunter/HunterTriggers.h").read_text()
ACTIONS = (ROOT / "ai/playerbot/strategy/hunter/HunterActions.h").read_text()


def arcane_trigger():
    start = TRIGGERS.index("class ArcaneShotTrigger")
    return TRIGGERS[start:TRIGGERS.index("\n    };", start)]


def arcane_action():
    start = ACTIONS.index("CastArcaneShotAction")
    return ACTIONS[start:ACTIONS.index("END_SPELL_ACTION()", start)]


class HunterArcaneShotWiring(unittest.TestCase):
    def test_knowing_aimed_shot_does_not_switch_the_row_off(self):
        self.assertNotRegex(arcane_trigger(), r"HasSpell\(19434\)\)\s*return false")

    def test_the_trigger_asks_the_mana_policy(self):
        body = arcane_trigger()
        self.assertIn("HunterArcaneShotManaAllows(bot->HasSpell(19434), AI_VALUE2(uint8, \"mana\", \"self target\"), moving)", body)
        self.assertIn('ai->CanCastSpell("arcane shot", target', body)

    def test_the_action_asks_the_mana_policy_too(self):
        body = arcane_action()
        self.assertIn("HunterArcaneShotManaAllows(bot->HasSpell(19434), AI_VALUE2(uint8, \"mana\", \"self target\"), moving)", body)


if __name__ == "__main__":
    unittest.main()
