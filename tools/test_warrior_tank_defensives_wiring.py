"""Protection warrior health rows: Last Stand (3 min) answers low health, Shield Wall (15 min) is kept for
critical health and used at low health only by a tank without Last Stand. The decision's values are tested in
tools/test_warrior_rage_gate_policy.cpp; this pins the rows and that the actions ask it.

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
        self.assertEqual(rows("low health"), ["early last stand", "early shield wall"])

    def test_critical_health_spends_shield_wall_first(self):
        self.assertEqual(rows("critical health"), ["shield wall", "last stand"])

    def test_only_the_critical_row_falls_back_to_the_shout(self):
        text = (WARRIOR / "ProtectionWarriorStrategy.cpp").read_text()
        self.assertIn('ACTION_NODE_A(last_stand, "last stand", "intimidating shout");', text)
        self.assertNotIn('creators["early last stand"]', text)
        context = (WARRIOR / "WarriorAiObjectContext.cpp").read_text()
        self.assertRegex(context, r'creators\["early last stand"\][^\n]*new CastLastStandAction\(ai\)')

    def test_the_actions_ask_the_policy(self):
        actions = (WARRIOR / "WarriorActions.h").read_text()
        body = actions[actions.index("class CastTankDefensiveAction"):]
        self.assertIn("TankDefensiveAllowed(", body[:body.index("\n    };")])
        context = (WARRIOR / "WarriorAiObjectContext.cpp").read_text()
        self.assertRegex(context, r'creators\["early shield wall"\][^\n]*new CastEarlyShieldWallAction\(ai\)')
        text = (WARRIOR / "ProtectionWarriorStrategy.cpp").read_text()
        self.assertIn('ACTION_NODE_P(early_shield_wall, "early shield wall", "defensive stance");', text)


if __name__ == "__main__":
    unittest.main()
