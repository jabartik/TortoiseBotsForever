"""A fire mage hard-casts no Pyroblast just because its burn is off the target.

At 6 s a Pyroblast does less per second of casting than Fireball; it stays for Heating Up (the next one is faster)
and for Presence of Mind (instant).

Run: python3 -m unittest tools/test_mage_fire_pyroblast_wiring.py
"""
import pathlib
import re
import unittest

MAGE = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/mage"
FIRE = (MAGE / "FireMageStrategy.cpp").read_text()
BASE = (MAGE / "MageStrategy.cpp").read_text()


class FirePyroblastWiring(unittest.TestCase):
    def test_no_burn_refresh_row(self):
        self.assertNotRegex(FIRE, r'TriggerNode\(\s*"pyroblast"')

    def test_the_fast_casts_stay(self):
        self.assertRegex(FIRE, r'"heating up",\s*NextAction::array\(0, new NextAction\("pyroblast"')
        self.assertRegex(BASE, r'"presence of mind aura",\s*NextAction::array\(0, new NextAction\("pyroblast"')


if __name__ == "__main__":
    unittest.main()
