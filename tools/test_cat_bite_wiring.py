"""Cat timed Ferocious Bite: at five points, with Rip on the target when it has 4 s or more left and energy is 60
or more; without a Rip on the target as before.

Run: python3 -m unittest tools/test_cat_bite_wiring.py
"""
import pathlib
import unittest

DRUID = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/druid"


class CatBiteWiringTest(unittest.TestCase):
    def test_timed_bite_condition(self):
        text = (DRUID / "DruidTriggers.cpp").read_text()
        start = text.index("bool FerociousBiteTimeTrigger::IsActive")
        body = text[start:text.index("\n}", start)]
        self.assertNotIn("10000", body)
        self.assertIn('return !rip || (rip->GetDuration() >= 4000 && AI_VALUE2(uint8, "energy", "self target") >= 60);',
                      body)
        self.assertIn('AI_VALUE2(uint8, "combo", "current target") < 5', body)


if __name__ == "__main__":
    unittest.main()
