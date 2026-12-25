"""Wire boss cooldowns and Fury's rage and elite exceptions into combat."""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
PLAYERBOT = ROOT / "ai/playerbot"
STRATEGY = PLAYERBOT / "strategy"
WARRIOR = STRATEGY / "warrior"


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}", start)]


class FuryRotationWiringTest(unittest.TestCase):
    def setUp(self):
        self.strategy = (WARRIOR / "FuryWarriorStrategy.cpp").read_text()
        self.triggers = (WARRIOR / "WarriorTriggers.cpp").read_text()
        self.context = (WARRIOR / "WarriorAiObjectContext.cpp").read_text()

    def test_heroic_strike_uses_the_level_aware_fury_floor(self):
        self.assertIn('creators["fury heroic strike"]', self.context)
        self.assertRegex(self.strategy,
                         r'"fury heroic strike",\s*NextAction::array\(0, new NextAction\("heroic strike"')
        trigger = body(self.triggers, "bool FuryHeroicStrikeTrigger::IsActive()")
        self.assertIn('ShouldHeroicStrikeForFury(bot->GetLevel(), AI_VALUE2(uint8, "rage", "self target"))', trigger)
        self.assertIn("ai->IsTank(bot) ||", trigger)
        self.assertIn("HeroicStrikeTrigger::IsActive()", trigger)

    def test_only_death_wish_adds_the_fury_elite_exception(self):
        self.assertIn('creators["fury death wish"] = [](PlayerbotAI* ai) { return new FuryDeathWishTrigger(ai); };',
                      self.context)
        self.assertRegex(self.strategy, r'"fury death wish",\s*NextAction::array\(0, new NextAction\("death wish"')
        self.assertRegex(self.strategy, r'"recklessness",\s*NextAction::array\(0, new NextAction\("recklessness"')
        elite = body(self.triggers, "bool FuryDeathWishTrigger::IsBonusTarget(Unit* target) const")
        self.assertIn("BoostTrigger::IsBonusTarget(target)", elite)
        self.assertIn("creature->IsElite()", elite)
        self.assertIn("bot->IsWithinMeleeRange(creature)", elite)
        self.assertIn("!ai->IsTank(bot)", elite)
        reckless = body(self.triggers, "bool RecklessnessTrigger::IsBonusTarget(Unit* target) const")
        self.assertIn("!ai->IsTank(bot) && BoostTrigger::IsBonusTarget(target)", reckless)

    def test_fury_drops_the_instant_slam_row(self):
        self.assertNotIn('"instant slam"', self.strategy)
        self.assertNotIn('creators["instant slam"]', self.context)
        arms = (WARRIOR / "ArmsWarriorStrategy.cpp").read_text()
        self.assertRegex(arms, r'"slam",\s*NextAction::array\(0, new NextAction\("slam"')


class SharedBoostWiringTest(unittest.TestCase):
    def setUp(self):
        self.triggers = (STRATEGY / "triggers/GenericTriggers.cpp").read_text()

    def test_class_and_racial_routes_use_the_same_boss_check(self):
        self.assertIn("IsBossUnit(target)", body(self.triggers, "bool BoostTrigger::IsBonusTarget"))
        for trigger, policy, target in (
            ("BoostTrigger", "BoostSituationReady", "IsBonusTarget(target)"),
            ("GenericBoostTrigger", "RacialBoostSituationReady", "IsBossUnit(target)"),
        ):
            with self.subTest(trigger=trigger):
                active = body(self.triggers, f"bool {trigger}::IsActive()")
                self.assertIn('AI_VALUE(Unit*, "current target")', active)
                self.assertRegex(active, rf"{policy}\([^;]+{re.escape(target)}, target->GetHealthPct\(\)")
                self.assertIn("!OffensiveBoostHeld(ai, bot, target)", active)
                self.assertIn("target->IsAlive() && target->IsInCombat()", active)

    def test_new_routes_honor_existing_holds(self):
        held = body(self.triggers, "bool OffensiveBoostHeld(")
        for check in ('"passive"', '"hold position"', "WaitForAttackStrategy::ShouldWait",
                      "IsDpsHeld", '"high threat"', "ThreatResetHolds", "StrictThreatSuccessorRow"):
            self.assertIn(check, held)

    def test_defensive_druid_rows_do_not_get_the_boss_exception(self):
        druid_header = (STRATEGY / "druid/DruidTriggers.h").read_text()
        grasp = druid_header.split("class NaturesGraspTrigger", 1)[1].split("};", 1)[0]
        self.assertIn("bool IsBonusTarget(Unit*) const override { return false; }", grasp)
        druid_triggers = (STRATEGY / "druid/DruidTriggers.cpp").read_text()
        berserk = body(druid_triggers, "bool BerserkTrigger::IsBonusTarget")
        self.assertIn("!ai->IsTank(bot) && bot->GetShapeshiftForm() == FORM_CAT_FORM", berserk)


if __name__ == "__main__":
    unittest.main()
