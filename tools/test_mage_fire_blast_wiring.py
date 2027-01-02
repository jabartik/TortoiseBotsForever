"""Fire Blast on cooldown for the Fire and Arcane kits in PvE and raids; PvP is unchanged.

The Arcane preset spends two points in Improved Fire Blast and both rotations list Fire Blast on cooldown in the
level 60 reference: instant damage above the filler (Arcane Blast / Fireball) and below the proc and opening rows.

Run: python3 -m unittest tools/test_mage_fire_blast_wiring.py
"""
import pathlib
import unittest

MAGE = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/mage"
ARCANE = (MAGE / "ArcaneMageStrategy.cpp").read_text()
FIRE = (MAGE / "FireMageStrategy.cpp").read_text()


def method_body(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}\n", start)]


class MageFireBlastWiring(unittest.TestCase):
    def test_arcane_pve_and_raid_cast_fire_blast_between_wrath_and_blast(self):
        for signature in ("void ArcaneMagePveStrategy::InitCombatTriggers(",
                          "void ArcaneMageRaidStrategy::InitCombatTriggers("):
            body = method_body(ARCANE, signature)
            self.assertRegex(body, r'"fire blast",\s*NextAction::array\(0, '
                                   r'new NextAction\("fire blast", ACTION_NORMAL \+ 1\.5f\)', signature)
        self.assertRegex(ARCANE, r'"arcane blast",\s*NextAction::array\(0, '
                                 r'new NextAction\("arcane blast", ACTION_NORMAL \+ 1\)')
        self.assertRegex(ARCANE, r'"arcane wrath",\s*NextAction::array\(0, '
                                 r'new NextAction\("arcane wrath", ACTION_NORMAL \+ 2\)')

    def test_fire_pve_and_raid_cast_fire_blast_on_cooldown(self):
        for signature in ("void FireMagePveStrategy::InitCombatTriggers(",
                          "void FireMageRaidStrategy::InitCombatTriggers("):
            body = method_body(FIRE, signature)
            self.assertRegex(body, r'"fire blast",\s*NextAction::array\(0, '
                                   r'new NextAction\("fire blast", ACTION_NORMAL \+ 2\.5f\)', signature)
        self.assertRegex(FIRE, r'NextAction\("fireball", ACTION_NORMAL \+ 1\)')
        self.assertRegex(FIRE, r'"no fire vulnerability",\s*NextAction::array\(0, '
                              r'new NextAction\("scorch", ACTION_NORMAL \+ 2\)')
        self.assertRegex(FIRE, r'"heating up",\s*NextAction::array\(0, new NextAction\("pyroblast", ACTION_HIGH \+ 2\)')

    def test_pvp_kits_do_not_add_the_row(self):
        for text, signature in ((ARCANE, "void ArcaneMagePvpStrategy::InitCombatTriggers("),
                                (FIRE, "void FireMagePvpStrategy::InitCombatTriggers(")):
            self.assertNotIn('"fire blast"', method_body(text, signature), signature)


if __name__ == "__main__":
    unittest.main()
