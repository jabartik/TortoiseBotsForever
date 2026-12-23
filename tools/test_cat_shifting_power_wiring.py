"""Shifting Power refills the cat at 50 energy or less.

Run: python3 -m unittest tools/test_cat_shifting_power_wiring.py
"""
import pathlib
import unittest

DRUID = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/druid"


class CatShiftingPowerWiringTest(unittest.TestCase):
    def test_energy_line(self):
        text = (DRUID / "DruidTriggers.cpp").read_text()
        start = text.index("bool ShiftingPowerTrigger::IsActive")
        body = text[start:text.index("\n}", start)]
        self.assertIn('if (AI_VALUE2(uint8, "energy", "self target") > 50)', body)


if __name__ == "__main__":
    unittest.main()
