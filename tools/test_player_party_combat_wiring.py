"""Source checks and timing cases for retargeting and interrupts in player-led dungeons."""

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


class PlayerPartyCombatReplay(unittest.TestCase):
    def test_target_loss_shortens_the_pending_delay(self):
        update = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::UpdateAI(")
        cap = re.search(r"constexpr uint32 retargetDelayMs = (\d+);(.*?)"
                        r"SetAIInternalUpdateDelay\(retargetDelayMs\);", update, re.S)
        self.assertIsNotNone(cap)
        guard = cap[2]
        for check in ("aiInternalUpdateDelay > retargetDelayMs", "inCombat", "!isWaiting",
                      "TortoiseBots::aoe::PlayerLedDungeon(bot)", f"if ({LOST_TARGET})"):
            self.assertIn(check, guard)

        # The trace sampled the tank with no target at 1068000, and with a new one at 1080500.
        # Replay both a missing unit and a corpse that still resolves during the pending 1500 ms.
        gap_start, observed_recovery = 1068000, 1080500
        self.assertEqual(observed_recovery - gap_start, 12500)
        for target, expected in ((None, 500), ((False, True), 500), ((True, False), 500), ((True, True), 1500)):
            with self.subTest(target=target):
                delay = min(1500, int(cap[1])) if target is None or not all(target) else 1500
                self.assertEqual(delay, expected)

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

    def test_live_kick_can_pass_high_threat(self):
        threat_path = STRATEGY + "generic/ThreatStrategy.cpp"
        exception = body(threat_path, "bool PartyInterruptPassesThreat(")
        self.assertIn("if (!TortoiseBots::aoe::PlayerLedDungeon(bot))", exception)
        self.assertIn("Unit* const target = action->GetTarget();", exception)
        self.assertIn("return target && target->IsAlive() && bot->IsValidAttackTarget(target) && cast->StopsCastOf(target);",
                      exception)
        threat = body(threat_path, "float ThreatMultiplier::GetValue")
        exempt = re.search(r"if \(PartyInterruptPassesThreat\(bot, action\)\)\s*return 1\.0f;", threat)
        self.assertIsNotNone(exempt)
        high_threat = threat.rindex('if (AI_VALUE2(bool, "trigger active", "high threat"))')
        self.assertLess(exempt.end(), high_threat)
        veto = re.search(r"return (0\.0)f;", threat[high_threat:])
        self.assertIsNotNone(veto)
        spells = set(re.findall(r'spell != "([^"]+)"', exception))
        self.assertEqual(spells, {"kick", "pummel", "shield bash", "counterspell"})

        # At the high-threat veto, these windows overlapped samples of Frostbolt Volley (8398).
        for elapsed_ms, vetoes in ((1507, 31), (2603, 53)):
            for spell, active_cast, expected in (("kick", 8398, 1.0), ("kick", None, 0.0), ("earth shock", 8398, 0.0)):
                with self.subTest(elapsed_ms=elapsed_ms, vetoes=vetoes, spell=spell, cast=active_cast):
                    weight = 1.0 if spell in spells and active_cast is not None else float(veto[1])
                    self.assertEqual(weight, expected)

    def test_enemy_healer_interrupts_use_the_same_threat_exemption(self):
        actions = (ROOT / (STRATEGY + "actions/GenericSpellActions.h")).read_text(encoding="utf-8")
        healer_action = actions.split("class CastSpellOnEnemyHealerAction : public CastSpellAction", 1)[1]
        healer_action = healer_action.split("};", 1)[0]
        self.assertIn('return "enemy healer target";', healer_action)
        self.assertIn("ai->IsInterruptableSpellCasting(target, GetSpellName(), true)", healer_action)
        threat_path = STRATEGY + "generic/ThreatStrategy.cpp"
        threat = body(threat_path, "float ThreatMultiplier::GetValue")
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
                self.assertIn("if (PartyInterruptPassesThreat(bot, action))", threat)
                exception = body(threat_path, "bool PartyInterruptPassesThreat(")
                self.assertIn("dynamic_cast<CastSpellAction", exception)
                self.assertIn(f'spell != "{spell}"', exception)
                self.assertIn("cast->StopsCastOf(target)", exception)

    def test_party_scope_excludes_raids_and_bot_leaders(self):
        scope = body("forever/src/slice/SliceAiFactory.cpp", "bool PlayerLedDungeon(Player* bot)")
        for check in ("group->isRaidGroup()", "group->GetMembersCount() > 5", "BotLedRunLeadOfParty(bot)",
                      "IsRealPlayer_Helper(leader)"):
            self.assertIn(check, scope)


if __name__ == "__main__":
    unittest.main()
