"""A fire mage spends Missile Barrage.

The fire build takes the talent and the core gives the proc from Fireball; only the arcane spec had a row. The row
sits above Fireball and below the Scorch upkeep.

Run: python3 -m unittest tools/test_mage_fire_missile_barrage_wiring.py
"""
import pathlib
import re
import unittest

FIRE = (pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/mage/FireMageStrategy.cpp").read_text()


class FireMissileBarrageWiring(unittest.TestCase):
    def test_row_between_scorch_upkeep_and_fireball(self):
        self.assertRegex(FIRE, r'"missile barrage",\s*NextAction::array\(0, new NextAction\("arcane missiles", '
                               r'ACTION_NORMAL \+ 1\.5f\)')
        self.assertRegex(FIRE, r'NextAction\("fireball", ACTION_NORMAL \+ 1\)')
        self.assertRegex(FIRE, r'"no fire vulnerability",\s*NextAction::array\(0, new NextAction\("scorch", '
                               r'ACTION_NORMAL \+ 2\)')


if __name__ == "__main__":
    unittest.main()
