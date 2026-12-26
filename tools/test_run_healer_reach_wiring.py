"""Check that healer damage and support use the intended reach actions."""

import pathlib
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
STRATEGY = ROOT / "ai/playerbot/strategy"
ACTIONS = STRATEGY / "actions"
REACH = (ACTIONS / "ReachTargetActions.h").read_text()
SPELL = (ACTIONS / "GenericSpellActions.h").read_text()


def between(text, start, end):
    if start not in text:
        raise AssertionError(f"Missing {start}")
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class RunHealerReachWiringTest(unittest.TestCase):
    def test_targeted_offdps_keeps_its_reach_guards(self):
        for name, spell, action, declaration, reach, next_reach in (
            ("Druid", "wrath", "CastWrathAction", "CastWrathAction : public CastSpellAction",
             "ReachSpellAction", "RangedSightWalkAction"),
            ("Paladin", "judgement", "CastJudgementAction", "CastJudgementAction : public CastMeleeDebuffSpellAction",
             "ReachMeleeAction", "ReachSpellAction"),
            ("Shaman", "chain lightning", "CastChainLightningAction", "CastChainLightningAction : public CastSpellAction",
             "ReachSpellAction", "RangedSightWalkAction"),
        ):
            with self.subTest(healer=name):
                kit = STRATEGY / name.lower()
                rows = between((kit / f"{name}Strategy.cpp").read_text(),
                               f"void {name}OffdpsStrategy::InitCombatTriggers(",
                               f"void {name}OffdpsStrategy::InitNonCombatTriggers(")
                self.assertIn(f'new NextAction("{spell}"', rows)
                context = (kit / f"{name}AiObjectContext.cpp").read_text()
                self.assertIn(f'creators["{spell}"] = [](PlayerbotAI* ai) {{ return new {action}(ai); }};', context)
                self.assertIn(declaration, (kit / f"{name}Actions.h").read_text())
                reach_code = between(REACH, f"class {reach}", f"class {next_reach}")
                self.assertIn("RunHealerReachHeld(ai, bot, target)", reach_code)

    def test_both_priest_nova_actions_skip_reach(self):
        kit = STRATEGY / "priest"
        context = (kit / "PriestAiObjectContext.cpp").read_text()
        self.assertIn('creators["holy nova"] = [](PlayerbotAI* ai) { return new CastHolyNovaAction(ai, true); };', context)
        self.assertIn('creators["discipline nova"] = [](PlayerbotAI* ai) { return new CastHolyNovaAction(ai); };', context)
        actions = (kit / "PriestActions.h").read_text()
        nova = between(actions, "class CastHolyNovaAction", "};")
        self.assertIn('GetReachActionName() override { return ""; }', nova)

    def test_spell_and_melee_reach_guard_both_entry_points(self):
        slice_context = (ROOT / "forever/src/slice/SliceAiObjectContext.cpp").read_text()
        full_context = (ACTIONS / "ActionContext.h").read_text()
        for key, name, end in (("reach melee", "ReachMeleeAction", "ReachSpellAction"),
                               ("reach spell", "ReachSpellAction", "RangedSightWalkAction")):
            action = between(REACH, f"class {name}", f"class {end}")
            with self.subTest(reach=name):
                registration = f'creators["{key}"] = [](PlayerbotAI* ai) {{ return new {name}(ai); }};'
                self.assertIn(registration, slice_context)
                self.assertIn(registration, full_context)
                self.assertEqual(action.count("RunHealerReachHeld(ai, bot, target)"), 2)
                execute = action[action.index("bool ExecuteReach(Event& event) override"):]
                self.assertLess(execute.index("RunHealerReachHeld("), execute.index("StandPullLeashVerdict("))

    def test_guard_uses_bot_led_run_and_existing_exceptions(self):
        source = (ACTIONS / "ReachTargetActions.cpp").read_text()
        guard = between(source, "bool ai::RunHealerReachHeld(", "\n}")
        self.assertIn("BotLedRunLead(bot)", guard)
        self.assertIn("PlayerbotAI::IsHeal(bot)", guard)
        self.assertIn("!sServerFacade.IsFriendlyTo(bot, target)", guard)
        self.assertIn("NoGroupMemberNear(bot) || SideRoomCutOff(ai, bot)", guard)
        self.assertIn("DungeonRun::HealerReachHeld(", guard)

    def test_wand_cast_and_heal_reach_use_the_existing_checks(self):
        spell = between(SPELL, "class CastSpellAction", "class CastPetSpellAction")
        melee_debuff = between(SPELL, "class CastMeleeDebuffSpellAction", "class CastRangedDebuffSpellAction")
        shoot = between(SPELL, "class CastShootAction", "class CastAirborneShootAction")
        heal = between(SPELL, "class CastHealingSpellAction", "class CastAoeHealSpellAction")
        self.assertIn('return "reach spell";', spell)
        self.assertIn('return "reach melee";', melee_debuff)
        self.assertIn('return "reach spell";', shoot)
        self.assertIn('return "reach party member to heal";', heal)
        heal_reach = between(REACH, "class ReachPartyMemberToHealAction", "class ReachPartyMemberToResurrectAction")
        self.assertNotIn("RunHealerReachHeld(", heal_reach)
        cast = between((ACTIONS / "GenericSpellActions.cpp").read_text(),
                       "bool CastSpellAction::isPossible()", "bool CastSpellAction::isUseful()")
        self.assertIn("canReach = ai::SpellInCastReach(", cast)
        self.assertNotIn("RunHealerReachHeld(", cast)
