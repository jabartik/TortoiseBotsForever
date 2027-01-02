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

    def test_death_wish_and_recklessness_rows_keep_their_boost_wiring(self):
        self.assertIn('creators["fury death wish"] = [](PlayerbotAI* ai) { return new FuryDeathWishTrigger(ai); };',
                      self.context)
        self.assertRegex(self.strategy, r'"fury death wish",\s*NextAction::array\(0, new NextAction\("death wish"')
        self.assertRegex(self.strategy, r'"recklessness",\s*NextAction::array\(0, new NextAction\("recklessness"')
        fight = body(self.triggers, "bool FuryDeathWishTrigger::IsBonusTarget(Unit* target) const")
        self.assertIn("return target != nullptr;", fight)
        reckless = body(self.triggers, "bool RecklessnessTrigger::IsBonusTarget(Unit* target) const")
        self.assertIn("!ai->IsTank(bot) && BoostTrigger::IsBonusTarget(target)", reckless)

    def test_fury_drops_the_instant_slam_row(self):
        self.assertNotIn('"instant slam"', self.strategy)
        self.assertNotIn('creators["instant slam"]', self.context)
        arms = (WARRIOR / "ArmsWarriorStrategy.cpp").read_text()
        self.assertRegex(arms, r'"slam",\s*NextAction::array\(0, new NextAction\("slam"')

    def test_fury_uses_learned_spearing_strike_in_battle_stance(self):
        header = (WARRIOR / "WarriorTriggers.h").read_text()
        self.assertRegex(self.strategy,
                         r'"spearing strike",\s*NextAction::array\(0, new NextAction\("spearing strike", '
                         r'ACTION_MOVE \+ 0\.5f\)')
        start = header.index("class SpearingStrikeTrigger")
        spearing = header[start:header.index("\n    };", start)]
        self.assertIn('ai->HasAura("battle stance", bot)', spearing)
        self.assertIn('!ai->HasStrategy("fury", BotState::BOT_STATE_COMBAT) || HasFuryWindow()', spearing)
        self.assertIn("SpellCanBeCastedTrigger::IsActive()", spearing)
        trigger = body(self.triggers, "bool SpearingStrikeTrigger::HasFuryWindow()")
        for check in ("bot->GetLevel() != 60", "ai->IsTank(bot)", 'ai->HasSpell("spearing strike")',
                      "bot->IsWithinMeleeRange(target)", "target->GetHealthPct() <= 20.0f",
                      '"bloodthirst", "whirlwind"', "GetRemainingCooldown", "1500"):
            self.assertIn(check, trigger)

    def test_level_60_fury_prefers_whirlwind_without_changing_leveling_or_tanks(self):
        combat = body(self.strategy, "void FuryWarriorStrategy::InitCombatTriggers")
        self.assertIn("ai->GetBot()->GetLevel() == 60 && !ai->IsTank(ai->GetBot())", combat)
        for spell, priorities in (("whirlwind", "3 : 2"), ("bloodthirst", "2 : 3")):
            self.assertRegex(combat, rf'new NextAction\("{spell}", ACTION_NORMAL \+ \(\w+ \? {priorities}\)')
        self.assertIn('new NextAction("heroic strike", ACTION_NORMAL + 1)', combat)

    def test_fury_sunder_skips_dummies_short_fights_and_group_members_stacks(self):
        actions = (WARRIOR / "WarriorActions.h").read_text()
        start = actions.index("class CastSunderArmorAction")
        sunder = actions[start:actions.index("\n    };", start)]
        scope = ('if (!isTank && !playerOrder && bot->GetLevel() == 60 &&\n'
                 '                ai->HasStrategy("fury", BotState::BOT_STATE_COMBAT)')
        self.assertIn(scope, sunder)
        guard = sunder[sunder.index(scope):]
        for check in ('!target->GetCharmerOrOwnerPlayerOrPlayerItself()', '!ai->IsInPvp()',
                      'AttackersValue::IsTrainingDummyUnit(target)', '"estimated lifetime", "current target"',
                      'target->GetAppliedAuras()', 'FirstRank(entry.first) == 7386',
                      'caster != bot->GetGUID()', 'group->IsMember(caster)'):
            self.assertIn(check, guard)

    def test_sunder_reserves_rage_for_bloodthirst_on_level_60_bosses(self):
        actions = (WARRIOR / "WarriorActions.h").read_text()
        start = actions.index("class CastSunderArmorAction")
        sunder = actions[start:actions.index("\n    };", start)]
        reserve = sunder[sunder.index("if (!isTank && !playerOrder"):]
        for check in ('bot->GetLevel() == 60', 'ai->HasSpell("bloodthirst")', '!ai->IsInPvp()',
                      '!target->GetCharmerOrOwnerPlayerOrPlayerItself()', 'IsInstanceBoss(target->ToCreature())',
                      'WARRIOR_MAIN_STRIKE_RAGE_COST + 15',
                      '(!aura || aura->GetDuration() > 6000)'):
            self.assertIn(check, reserve)
        self.assertIn("return false;", reserve)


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
        held = body(self.triggers, "bool ai::OffensiveBoostHeld(")
        for check in ('"passive"', "WaitForAttackStrategy::ShouldWait",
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
