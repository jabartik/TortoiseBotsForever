#!/usr/bin/env python3
"""Class faults the bot benchmark found (2026-12-24), pinned on the real triggers and values.

1. The threat back-off holds damage only against an enemy a tank has or could take soon; Innervate is never held
   (trials priest-holy-low-mana-innervate and -innervate-ally).
2. With Seal of Fury up a Judgement is Judgement of Fury (20183 20411-20414 1311650 1311655: a taunt, matched and extra
   threat), so the plain "judgement" leaves an enemy another tank holds alone, except by a player's order
   (trial tank-paladin-no-taunt-tank-player).
3. A bear stops a cast with Bash whatever AiPlayerbot.InterruptAllowStun says (the key stays 0), by the paladin stun's own
   pick: only when no kick of the party can stop the cast, never an unpulled enemy (trial tank-bear-bash-caster). While a
   mana user that is no boss attacks, Maul, Lacerate and Primal Bite leave Bash's rage behind.

    python3 forever/tools/test_bench_class_faults_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
STRATEGY = ROOT / "ai/playerbot/strategy"


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def function(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}\n", start)]


def class_text(text, name):
    start = text.index("class %s\n" % name) if "class %s\n" % name in text else text.index("class %s " % name)
    return text[start:text.index("\n    };", start)]


class ThreatHoldNeedsATank(unittest.TestCase):
    def test_the_claim_reads_every_living_tank(self):
        body = function((STRATEGY / "values/ThreatValues.cpp").read_text(encoding="utf-8"),
                        "bool ai::ThreatTankHasClaim(PlayerbotAI* ai, Unit* target)")
        self.assertIn("LiveGroupMembers(group)", body)
        self.assertIn("sServerFacade.IsAlive(member)", body)
        self.assertIn("!ai->IsTank(member)", body)
        self.assertIn("return ThreatAnyTankClaims(tanks);", body)
        self.assertIn("target->GetVictim() == member", body)
        self.assertIn("member->GetDistance(target)", body)
        # A friendly current target (a healer's) is read through to its victim, as the threat value does.
        self.assertIn("target = target->GetVictim();", body)

    def test_the_single_target_hold_asks_it(self):
        triggers = (STRATEGY / "triggers/GenericTriggers.cpp").read_text(encoding="utf-8")
        body = function(triggers, "bool HighThreatTrigger::IsActive()")
        self.assertIn("if (!ThreatTankHasClaim(ai, target))", body)
        self.assertLess(body.index("relativeThreat >= kThreatHighLinePct"), body.index("ThreatTankHasClaim"))
        # The multiplier and the wand fallback both go through this trigger.
        for text, signature in (((STRATEGY / "generic/ThreatStrategy.cpp").read_text(encoding="utf-8"),
                                 "float ThreatMultiplier::GetValue(Action* action)"),
                                (triggers, "bool WandBlocksCastTrigger::ThreatVetoesNuke()")):
            self.assertIn('AI_VALUE2(bool, "trigger active", "high threat")', function(text, signature))

    def test_the_area_hold_asks_it(self):
        values = (STRATEGY / "values/ThreatValues.cpp").read_text(encoding="utf-8")
        body = function(values, "uint8 ThreatValue::Calculate()")
        self.assertIn("if (threat > maxThreat && ThreatTankHasClaim(ai, unit))", body)

    def test_innervate_is_no_threat_event(self):
        text = class_text((STRATEGY / "druid/DruidActions.h").read_text(encoding="utf-8"), "CastInnervateAction")
        self.assertIn("return ActionThreatType::ACTION_THREAT_NONE;", text)

    def test_innervate_passes_over_a_dying_member(self):
        helper = (STRATEGY / "druid/DruidInnervateHelper.h").read_text(encoding="utf-8")
        self.assertIn("member->GetHealthPct() < sPlayerbotAIConfig.criticalHealth", helper)


class JudgementLeavesAnotherTanksEnemy(unittest.TestCase):
    def test_the_plain_judgement_asks_who_holds_the_enemy(self):
        body = function((STRATEGY / "paladin/PaladinActions.cpp").read_text(encoding="utf-8"),
                        "bool CastJudgementAction::isUseful()")
        self.assertIn('if (PlainJudgementStandsDown(playerOrder, ai->HasAura("seal of fury", bot),', body)
        self.assertIn("[this] { return TauntTargetHeldByOtherTank(bot, GetTarget()); }))", body)

    def test_no_other_row_judges_under_fury(self):
        # Swift Judgement's own trigger lists the seals it unleashes; Fury is not one of them.
        body = function((STRATEGY / "paladin/PaladinTriggers.cpp").read_text(encoding="utf-8"),
                        "bool SwiftJudgementTrigger::IsActive()")
        self.assertNotIn("seal of fury", body)


class BearBashesACast(unittest.TestCase):
    def test_the_row_casts_at_the_picked_enemy(self):
        rows = (STRATEGY / "druid/TankFeralDruidStrategy.cpp").read_text(encoding="utf-8")
        row = rows[rows.index('"bash",'):]
        row = row[:row.index(";")]
        self.assertIn('new NextAction("bash on casting enemy", ACTION_INTERRUPT)', row)
        context = (STRATEGY / "druid/DruidAiObjectContext.cpp").read_text(encoding="utf-8")
        self.assertIn('creators["bash on casting enemy"]', context)
        self.assertIn('creators["bear stun target"]', context)
        for name, klass in (("druid/DruidTriggers.h", "BashInterruptSpellTrigger"),
                            ("druid/DruidActions.h", "CastBashOnCastingEnemyAction")):
            text = class_text((STRATEGY / name).read_text(encoding="utf-8"), klass)
            self.assertIn('"bear stun target"', text, klass)

    def test_the_bear_uses_the_paladins_pick_and_claims_the_cast(self):
        triggers = (STRATEGY / "druid/DruidTriggers.cpp").read_text(encoding="utf-8")
        self.assertIn('return CastStunPick(ai, "bash");', function(triggers, "Unit* BearStunTargetValue::Calculate()"))
        paladin = (STRATEGY / "paladin/PaladinTriggers.cpp").read_text(encoding="utf-8")
        self.assertIn('return CastStunPick(ai, "hammer of justice");',
                      function(paladin, "Unit* PaladinStunTargetValue::Calculate()"))
        actions = (STRATEGY / "druid/DruidActions.cpp").read_text(encoding="utf-8")
        body = function(actions, "bool CastBashOnCastingEnemyAction::Execute(Event& event)")
        self.assertIn("BuffClaimRegistry::Claim(bot->GetGUID(), guid, InterruptClaimKey());", body)

    def test_an_immune_boss_is_refused_and_a_ready_kick_goes_first(self):
        kicks = read("ai/playerbot/strategy/values/InterruptTargetValue.cpp")
        body = function(kicks, "Unit* ai::CastStunPick(PlayerbotAI* ai, char const* stunSpell)")
        # stunCounts: the stun is judged as one with the key off, and the immune and every boss are refused there.
        self.assertIn("if (!ai->IsInterruptableSpellCasting(unit, stunSpell, true, true))", body)
        self.assertIn("!ai->CanCastSpell(spellId, unit, 0, true)", body)    # rage and reach
        self.assertIn("return !PartyKickReady(ai, unit);", body)

    def test_the_bear_keeps_bashs_rage(self):
        actions = (STRATEGY / "druid/DruidActions.cpp").read_text(encoding="utf-8")
        body = function(actions, "uint32_t ai::BearKeptBashRage(PlayerbotAI* ai)")
        for need in ('ai->HasStrategy("cc", BotState::BOT_STATE_COMBAT)', "sServerFacade.IsSpellReady(bot, spellId)",
                     "mob->GetPowerType() == POWER_MANA", "!mob->isWorldBoss()", "IsBossEntry(", "return kBearBashRage;"):
            self.assertIn(need, body)
        self.assertIn('ShouldQueueMaul(AI_VALUE2(uint8, "rage", "self target"), BearKeptBashRage(ai))',
                      (STRATEGY / "druid/DruidActions.h").read_text(encoding="utf-8"))
        triggers = (STRATEGY / "druid/DruidTriggers.cpp").read_text(encoding="utf-8")
        for name in ("PrimalBiteTrigger", "LacerateTrigger"):
            self.assertIn("BearKeptBashRage(ai)", function(triggers, "bool %s::IsActive()" % name), name)

    def test_a_bear_is_no_kick(self):
        # A bear waits for the party's kicks, so it must not be ranked as one: the rotation would hold a listed cast for it.
        kicks = read("ai/playerbot/strategy/values/InterruptTargetValue.cpp")
        start = kicks.index("char const* const kKickerSpells[]")
        self.assertNotIn('"bash"', kicks[start:kicks.index(";", start)])

    def test_the_bash_changelog_says_the_caster_must_be_in_reach(self):
        line = next(line for line in read("CHANGELOG.md").splitlines() if line.startswith("- Feral bears Bash"))
        self.assertIn("casters in reach", line)
        self.assertIn("no party kick is ready", line)


if __name__ == "__main__":
    unittest.main()
