"""Bear and cat combat rows use "faerie fire": no Forever druid can learn "faerie fire (feral)", and the core's
Faerie Fire scripts handle casts from Bear and Cat Form.

Run: python3 -m unittest tools/test_feral_faerie_fire_wiring.py
"""
import pathlib
import unittest

DRUID = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/druid"


class FeralFaerieFireWiringTest(unittest.TestCase):
    def test_rows_use_the_learnable_spell(self):
        for name, priority in (("TankFeralDruidStrategy.cpp", "ACTION_HIGH"),
                               ("DpsFeralDruidStrategy.cpp", "ACTION_NORMAL + 5")):
            text = (DRUID / name).read_text()
            self.assertNotIn('"faerie fire (feral)"', text, name)
            self.assertRegex(text, r'"faerie fire",\s*NextAction::array\(0, new NextAction\("faerie fire", %s\)'
                             % priority.replace("+", r"\+"), name)


if __name__ == "__main__":
    unittest.main()
