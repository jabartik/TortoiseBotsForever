"""Shifting Power's energy line; its values are tested in tools/test_druid_rotation_policy.cpp.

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
        self.assertIn('if (!ShouldShiftForEnergy(AI_VALUE2(uint8, "energy", "self target")))', body)


if __name__ == "__main__":
    unittest.main()
