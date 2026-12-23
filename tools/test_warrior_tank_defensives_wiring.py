"""Protection warrior health rows: Last Stand (3 min) answers low health, Shield Wall (15 min)
critical health; each covers for the other, never both within moments of each other.

Run: python3 -m unittest tools/test_warrior_tank_defensives_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
WARRIOR = ROOT / "ai/playerbot/strategy/warrior"
LEVELS = {"MEDIUM_HEAL": 70, "EMERGENCY": 90}


def rows(trigger):
    """The row's action names, highest priority first."""
    text = (WARRIOR / "ProtectionWarriorStrategy.cpp").read_text()
    start = text.index("void ProtectionWarriorStrategy::InitCombatTriggers")
    body = text[start:text.index("\n}", start)]
    node = re.search(r'"%s",\s*NextAction::array\(0,(.*?)NULL\)' % trigger, body, re.S).group(1)
    found = re.findall(r'new NextAction\("([^"]+)", ACTION_(\w+)(?: ([+-]) ([\d.]+)f?)?\)', node)
    return [name for _, name in sorted(
        (-(LEVELS[level] + float(sign + amount or 0)), name) for name, level, sign, amount in found)]


class TankDefensiveWiringTest(unittest.TestCase):
    def test_low_health_spends_last_stand_first(self):
        self.assertEqual(rows("low health"), ["early last stand", "shield wall"])

    def test_critical_health_spends_shield_wall_first(self):
        self.assertEqual(rows("critical health"), ["shield wall", "last stand"])

    def test_only_the_critical_row_falls_back_to_the_shout(self):
        text = (WARRIOR / "ProtectionWarriorStrategy.cpp").read_text()
        self.assertIn('ACTION_NODE_A(last_stand, "last stand", "intimidating shout");', text)
        self.assertNotIn('creators["early last stand"]', text)
        context = (WARRIOR / "WarriorAiObjectContext.cpp").read_text()
        self.assertRegex(context, r'creators\["early last stand"\][^\n]*new CastLastStandAction\(ai\)')

    def test_each_waits_after_the_other(self):
        actions = (WARRIOR / "WarriorActions.h").read_text()
        self.assertIn('CastTankDefensiveAction(ai, "shield wall", "last stand")', actions)
        self.assertIn('CastTankDefensiveAction(ai, "last stand", "shield wall")', actions)
        body = actions[actions.index("class CastTankDefensiveAction"):]
        body = body[:body.index("\n    };")]
        self.assertIn("ai->GetAura(other, bot)", body)
        self.assertIn("aura->GetMaxDuration() > 0", body)
        self.assertIn("aura->GetMaxDuration() - aura->GetDuration() < 5000", body)
        self.assertIn("return CastBuffSpellAction::isUseful();", body)


if __name__ == "__main__":
    unittest.main()
