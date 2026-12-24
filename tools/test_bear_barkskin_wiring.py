"""The bear uses Barkskin at medium health. Forever's Barkskin carries no "not shapeshifted" attribute, so only the
cat (no row) and Tree of Life still refuse it.

Run: python3 -m unittest tools/test_bear_barkskin_wiring.py
"""
import pathlib
import unittest

DRUID = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/druid"


class BearBarkskinWiringTest(unittest.TestCase):
    def test_bear_has_the_medium_health_row(self):
        text = (DRUID / "TankFeralDruidStrategy.cpp").read_text()
        start = text.index("void TankFeralDruidStrategy::InitCombatTriggers")
        body = text[start:text.index("\n}", start)]
        self.assertRegex(body, r'"medium health",\s*NextAction::array\(0, new NextAction\("barkskin", '
                               r'ACTION_MEDIUM_HEAL - 1\)')

    def test_the_action_no_longer_refuses_the_bear(self):
        text = (DRUID / "DruidActions.h").read_text()
        body = text[text.index("class CastBarkskinAction"):]
        body = body[:body.index("\n    };")]
        self.assertNotIn('HasAura("bear form"', body)
        self.assertNotIn('HasAura("dire bear form"', body)
        self.assertIn('HasAura("cat form", bot)', body)
        self.assertIn('HasAura("tree of life form", bot)', body)


if __name__ == "__main__":
    unittest.main()
