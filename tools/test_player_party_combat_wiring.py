"""Wiring checks for retargeting and interrupts in player-led dungeons."""

from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[1]
STRATEGY = "ai/playerbot/strategy/"
LOST_TARGET = "!target || !target->IsAlive() || !bot->IsValidAttackTarget(target)"


def body(path, signature):
    source = (ROOT / path).read_text(encoding="utf-8")
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class PlayerPartyCombatWiring(unittest.TestCase):
    def test_target_loss_shortens_the_pending_delay(self):
        path = "ai/playerbot/PlayerbotAI.cpp"
        update = body(path, "void PlayerbotAI::UpdateAI(")
        self.assertIn("aiInternalUpdateDelay = ai::DelayAfterTargetLoss(aiInternalUpdateDelay,", update)
        for check in ("TortoiseBots::aoe::PlayerLedDungeon(bot)", LOST_TARGET,
                      "retargetableCombatSleep_ && arrivalSleepSerial_ == sleepSerial", "isWaiting",
                      "bot->IsNonMeleeSpellCast(false, false, true)"):
            self.assertIn(check, update[update.index("if (aiInternalUpdateDelay > ai::kRetargetDelayMs"):])
        duration = body(path, "void PlayerbotAI::SetActionDuration(")
        self.assertIn("arrivalSleepSerial_ = sleepSerial;", duration)
        engine = body(STRATEGY + "Engine.cpp", "bool Engine::ListenAndExecute(")
        self.assertIn("ai->SetActionDuration(action, event.IsPlayerOrder());", engine)

    def test_only_own_hostile_approaches_allow_retargeting(self):
        duration = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::SetActionDuration(")
        self.assertIn("dynamic_cast<ReachTargetAction*>(action)", duration)
        own_combat = duration.index("if (!playerOrdered && GetState() == BOT_STATE_COMBAT)")
        self.assertIn("retargetableCombatSleep_ = false;", duration[:own_combat])
        self.assertRegex(duration[own_combat:], r"dynamic_cast<ReachTargetAction\*>\(action\) &&\s+"
                         r"TortoiseBots::aoe::PlayerLedDungeon\(bot\) \? action->GetTarget\(\) : nullptr;")
        self.assertIn("|| (reachTarget && bot->IsHostileTo(reachTarget));", duration[own_combat:])

    def test_target_loss_runs_the_existing_invalid_target_trigger(self):
        trigger = body(STRATEGY + "triggers/GenericTriggers.cpp", "bool InvalidTargetTrigger::IsActive()")
        self.assertIn("bot->IsInCombat() && TortoiseBots::aoe::PlayerLedDungeon(bot)", trigger)
        self.assertRegex(trigger, re.escape(f"if ({LOST_TARGET})") + r"\s+return true;")
        self.assertIn('AI_VALUE2(bool, "invalid target", "current target")', trigger)

    def test_failed_normal_assist_is_traced(self):
        select = body(STRATEGY + "actions/ChooseTargetActions.cpp", "bool SelectNewTargetAction::Execute")
        self.assertIn('mayAssist(AI_VALUE(Unit*, "dps target"))', select)
        self.assertIn('mayAssist(AI_VALUE(Unit*, "tank target"))', select)
        self.assertIn("trace.Active()", select)
        self.assertIn('trace.NoteBotEvent(ai, "target_reselect_failed",', select)
        self.assertNotIn("PickEngagedTarget", select)
        trace = body("runtime/RunTrace.cpp", "void RunTraceSession::NoteBotEvent")
        self.assertIn('eventName == "target_reselect_failed"', trace)
        self.assertIn("e.ev = eventName;", trace)

    def test_active_interrupt_exemption_precedes_high_threat(self):
        threat = body(STRATEGY + "generic/ThreatStrategy.cpp", "float ThreatMultiplier::GetValue")
        self.assertIn("spellAction = dynamic_cast<CastSpellAction const*>(action)", threat)
        exempt = re.search(r"if \(spellAction && PlayerDungeonInterruptExempt\(spellAction->GetSpellName\(\),"
                           r".*?return 1\.0f;", threat, re.S)
        self.assertIsNotNone(exempt)
        self.assertIn("TortoiseBots::aoe::PlayerLedDungeon(bot) ? action->GetTarget() : nullptr", exempt[0])
        self.assertIn("target && target->IsAlive() && bot->IsValidAttackTarget(target) && spellAction->StopsCastOf(target)",
                      exempt[0])
        high_threat = threat.rindex('if (AI_VALUE2(bool, "trigger active", "high threat"))')
        self.assertLess(exempt.end(), high_threat)
        self.assertIn("return 0.0f;", threat[high_threat:])
        self.assertIn("ThreatCapInterruptExempt(interrupt, sPlayerbotAIConfig.interruptIgnoresThreat,", threat)

    def test_enemy_healer_interrupts_expose_their_spell_and_cast_target(self):
        actions = (ROOT / (STRATEGY + "actions/GenericSpellActions.h")).read_text(encoding="utf-8")
        healer_action = actions.split("class CastSpellOnEnemyHealerAction : public CastSpellAction", 1)[1]
        healer_action = healer_action.split("};", 1)[0]
        self.assertIn('return "enemy healer target";', healer_action)
        self.assertIn("ai->IsInterruptableSpellCasting(target, GetSpellName(), true)", healer_action)
        cases = (("rogue", "Rogue", "kick", "Kick"), ("warrior", "Warrior", "pummel", "Pummel"),
                 ("warrior", "Warrior", "shield bash", "ShieldBash"),
                 ("mage", "Mage", "counterspell", "Counterspell"))
        for folder, name, spell, class_spell in cases:
            with self.subTest(spell=spell):
                action = f"Cast{class_spell}OnEnemyHealerAction"
                prefix = STRATEGY + f"{folder}/{name}"
                context = (ROOT / (prefix + "AiObjectContext.cpp")).read_text(encoding="utf-8")
                self.assertRegex(context, rf'creators\["{spell} on enemy healer"\].*return new {action}\(ai\);')
                definition = (ROOT / (prefix + "Actions.h")).read_text(encoding="utf-8")
                if folder == "warrior":
                    self.assertIn(f'ENEMY_HEALER_ACTION({action}, "{spell}")', definition)
                else:
                    self.assertRegex(definition, rf'(?s)class {action} : public CastSpellOnEnemyHealerAction\b.*?'
                                     rf'CastSpellOnEnemyHealerAction\(ai, "{spell}"\)')

    def test_party_scope_excludes_raids_and_bot_leaders(self):
        scope = body("forever/src/slice/SliceAiFactory.cpp", "bool PlayerLedDungeon(Player* bot)")
        for check in ("group->isRaidGroup()", "group->GetMembersCount() > 5", "BotLedRunLeadOfParty(bot)",
                      "IsRealPlayer_Helper(leader)"):
            self.assertIn(check, scope)


if __name__ == "__main__":
    unittest.main()
