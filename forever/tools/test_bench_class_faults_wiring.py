#!/usr/bin/env python3
"""Class faults the bot benchmark found (2026-12-24), pinned on the real triggers and values.

1. The threat back-off holds damage only against an enemy a tank has or could take soon; Innervate is never held
   (trials priest-holy-low-mana-innervate and -innervate-ally).
2. With Seal of Fury up a Judgement is Judgement of Fury (20183 20411-20414 1311650 1311655: a taunt, matched and extra
   threat), so the plain "judgement" leaves an enemy another tank holds alone, except by a player's order
   (trial tank-paladin-no-taunt-tank-player).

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
        self.assertIn("!sServerFacade.IsAlive(member)", body)
        self.assertIn("!ai->IsTank(member)", body)
        self.assertIn("ThreatTankClaims(", body)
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


class JudgementLeavesAnotherTanksEnemy(unittest.TestCase):
    def test_the_plain_judgement_asks_who_holds_the_enemy(self):
        body = function((STRATEGY / "paladin/PaladinActions.cpp").read_text(encoding="utf-8"),
                        "bool CastJudgementAction::isUseful()")
        self.assertIn('if (!playerOrder && ai->HasAura("seal of fury", bot) && TauntTargetHeldByOtherTank(bot, GetTarget()))',
                      body)

    def test_no_other_row_judges_under_fury(self):
        # Swift Judgement's own trigger lists the seals it unleashes; Fury is not one of them.
        body = function((STRATEGY / "paladin/PaladinTriggers.cpp").read_text(encoding="utf-8"),
                        "bool SwiftJudgementTrigger::IsActive()")
        self.assertNotIn("seal of fury", body)


if __name__ == "__main__":
    unittest.main()
