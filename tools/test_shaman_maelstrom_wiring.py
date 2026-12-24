"""Enhancement spends five Maelstrom charges with Lightning Bolt.

At five charges the core puts "Maelstrom Ready!" (408501) on the shaman; the next Lightning Bolt is instant and
free and uses the charges up. The row sits above Earth Shock and below Stormstrike and Flame Shock.

Run: python3 -m unittest tools/test_shaman_maelstrom_wiring.py
"""
import pathlib
import re
import unittest

SHAMAN = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/shaman"
TRIGGERS = (SHAMAN / "ShamanTriggers.h").read_text()
CONTEXT = (SHAMAN / "ShamanAiObjectContext.cpp").read_text()
ENHANCEMENT = (SHAMAN / "EnhancementShamanStrategy.cpp").read_text()


class MaelstromLightningBoltWiring(unittest.TestCase):
    def test_trigger_reads_the_ready_aura(self):
        start = TRIGGERS.index("class MaelstromReadyTrigger")
        body = TRIGGERS[start:TRIGGERS.index("\n    };", start)]
        self.assertIn("kReadyAura = 408501;", body)
        self.assertIn("bot->HasAura(kReadyAura)", body)
        self.assertIn('creators["maelstrom ready"]', CONTEXT)

    def test_row_is_above_earth_shock_only(self):
        self.assertRegex(ENHANCEMENT,
                         r'"maelstrom ready",\s*NextAction::array\(0, new NextAction\("lightning bolt", '
                         r'ACTION_NORMAL \+ 0\.5f\)')
        self.assertRegex(ENHANCEMENT, r'NextAction\("earth shock", ACTION_NORMAL\)')
        self.assertRegex(ENHANCEMENT, r'NextAction\("flame shock", ACTION_NORMAL \+ 1\)')


if __name__ == "__main__":
    unittest.main()
