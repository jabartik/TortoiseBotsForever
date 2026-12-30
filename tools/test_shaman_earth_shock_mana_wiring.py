"""Earth Shock keeps the mana for one Flame Shock; Stormstrike and kicks stay.

Enhancement was spending its last mana on Earth Shock filler (19 % of the
fight under 10 % mana, 0-40 %). The shared shock trigger now asks the pure
EarthShockManaAllows policy; the separate interrupt triggers and actions are
untouched, and Flame Shock / Stormstrike have their own rows.

Run: python3 -m unittest tools/test_shaman_earth_shock_mana_wiring.py
"""
import pathlib
import unittest

SHAMAN = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/shaman"


class ShamanEarthShockManaWiring(unittest.TestCase):
    def test_shock_trigger_reads_the_mana_policy(self):
        triggers = (SHAMAN / "ShamanTriggers.cpp").read_text()
        start = triggers.index("bool ShockTrigger::IsActive()")
        body = triggers[start:triggers.index("\n}", start)]
        self.assertIn("TbSpellHelpers::PowerCost(", body)
        self.assertIn('EarthShockManaAllows(bot->GetPower(POWER_MANA), shockCost("earth shock"), shockCost("flame shock"))', body)

    def test_enhancement_keeps_flame_and_stormstrike_rows(self):
        enh = (SHAMAN / "EnhancementShamanStrategy.cpp").read_text()
        start = enh.index("void EnhancementShamanStrategy::InitCombatTriggers")
        body = enh[start:enh.index("\n}\n", start)]
        self.assertIn('"flame shock upkeep"', body)
        self.assertIn('"stormstrike"', body)

    def test_interrupt_rows_stay_separate(self):
        base = (SHAMAN / "ShamanStrategy.cpp").read_text()
        self.assertIn('"earth shock interrupt"', base)
        self.assertIn('"earth shock on enemy healer"', base)
        context = (SHAMAN / "ShamanAiObjectContext.cpp").read_text()
        self.assertIn('new CastEarthShockInterruptAction(ai)', context)
        self.assertIn('new CastEarthShockOnEnemyHealerAction(ai)', context)


if __name__ == "__main__":
    unittest.main()
