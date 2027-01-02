"""Death Wish casts in a fight and leaves the shared Recklessness cooldown alone.

Death Wish and Recklessness share a client cooldown category on Forever. The
core refuses a cast with NOT_READY while that category runs, and the boost
trigger used only the spell's own cooldown, so the action died IMPOSSIBLE
about 95 times per run. Death Wish reads the core cast check (cooldowns, rage,
global cooldown) and is skipped for the tank and a low-mana group healer; while
Recklessness shares its cooldown, it stands down because Death Wish is the
stronger use of the shared cooldown.

Run: python3 -m unittest tools/test_warrior_death_wish_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
WARRIOR = ROOT / "ai/playerbot/strategy/warrior"
TRIGGERS_H = (WARRIOR / "WarriorTriggers.h").read_text()
TRIGGERS_CPP = (WARRIOR / "WarriorTriggers.cpp").read_text()


def body(signature):
    start = TRIGGERS_CPP.index(signature)
    return TRIGGERS_CPP[start:TRIGGERS_CPP.index("\n}", start)]


class DeathWishWiringTest(unittest.TestCase):
    def test_death_wish_trigger_has_its_own_is_active(self):
        self.assertIn('BOOST_TRIGGER_A(DeathWishTrigger, "death wish");', TRIGGERS_H)
        m = re.search(r"class RecklessnessTrigger\s*:\s*public BoostTrigger\s*\{.*?\};",
                      TRIGGERS_H, re.S)
        self.assertIsNotNone(m)
        self.assertRegex(m.group(0), r"bool\s+IsActive\(\)\s+override\s*;")

    def test_death_wish_skips_tank_and_low_mana_healer(self):
        text = body("bool DeathWishTrigger::IsActive()")
        for needle in ("ai->IsTank(bot)",
                       'AI_VALUE2(bool, "trigger active", "healer low mana")',
                       "BoostTrigger::IsActive()",
                       "ai->CanCastSpell(spell, bot, 0, nullptr, true)"):
            self.assertIn(needle, text, needle)
        self.assertLess(text.index("ai->IsTank(bot)"), text.index("BoostTrigger::IsActive()"))
        self.assertLess(text.index('"healer low mana"'), text.index("BoostTrigger::IsActive()"))
        self.assertLess(text.index("BoostTrigger::IsActive()"), text.index("ai->CanCastSpell("))

    def test_recklessness_defers_to_death_wish_on_the_shared_cooldown(self):
        text = body("bool RecklessnessTrigger::IsActive()")
        for needle in ('AI_VALUE2(uint32, "spell id", "death wish")',
                       'AI_VALUE2(uint32, "spell id", "recklessness")',
                       "GetCategory()", "BoostTrigger::IsActive()"):
            self.assertIn(needle, text, needle)
        self.assertLess(text.index("GetCategory()"), text.index("BoostTrigger::IsActive()"))

    def test_fury_death_wish_qualifies_for_any_fight_target(self):
        text = body("bool FuryDeathWishTrigger::IsBonusTarget(Unit* target) const")
        self.assertIn("return target != nullptr;", text)
        self.assertNotIn("IsElite()", text)


if __name__ == "__main__":
    unittest.main()
