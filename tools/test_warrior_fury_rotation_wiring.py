"""Fury's swing dump and damage cooldowns use their own rotation gates."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
WARRIOR = ROOT / "ai/playerbot/strategy/warrior"


class FuryRotationWiringTest(unittest.TestCase):
    def setUp(self):
        self.strategy = (WARRIOR / "FuryWarriorStrategy.cpp").read_text()
        self.triggers = (WARRIOR / "WarriorTriggers.cpp").read_text()
        self.context = (WARRIOR / "WarriorAiObjectContext.cpp").read_text()

    def test_heroic_strike_reserves_rage_for_fury(self):
        self.assertIn('creators["fury heroic strike"]', self.context)
        self.assertIn('new FuryHeroicStrikeTrigger(ai)', self.context)
        self.assertRegex(self.strategy,
                         r'"fury heroic strike",\s*NextAction::array\(0, new NextAction\("heroic strike"')
        start = self.triggers.index("bool FuryHeroicStrikeTrigger::IsActive()")
        body = self.triggers[start:self.triggers.index("\n}", start)]
        self.assertIn('AI_VALUE2(uint8, "rage", "self target") > (bot->GetLevel() < 40 ? 30 : 50)', body)
        self.assertIn("ai->IsTank(bot) ||", body)
        self.assertIn("HeroicStrikeTrigger::IsActive()", body)

    def test_damage_cooldowns_use_the_live_melee_target(self):
        for spell in ("death wish", "recklessness"):
            self.assertRegex(self.context,
                             rf'creators\["fury {spell}"\][^}}]*FuryDamageCooldownTrigger\(ai, "{spell}"\)')
            self.assertRegex(self.strategy, rf'"fury {spell}",\s*NextAction::array\(0, new NextAction\("{spell}"')
        start = self.triggers.index("bool FuryDamageCooldownTrigger::IsActive()")
        body = self.triggers[start:self.triggers.index("\n}", start)]
        for gate in ('AI_VALUE(Unit*, "current target")', "target->IsAlive()", "bot->IsWithinMeleeRange(target)",
                     "target->HealthAbovePct(60)", "BuffTrigger::IsActive()", "ai->CanCastSpell(spell, bot)"):
            self.assertIn(gate, body)
        self.assertIn("if (ai->IsTank(bot))\n        return BoostTrigger::IsActive();", body)


if __name__ == "__main__":
    unittest.main()
