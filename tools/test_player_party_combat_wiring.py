"""Replay the target loss and Volley veto windows from Blackfathom Deeps."""
import pathlib
import re
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
STRATEGY = "ai/playerbot/strategy/"


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class PlayerPartyCombatReplay(unittest.TestCase):
    def test_reselect_while_the_party_fight_continues(self):
        # The last target disappeared before the 1068000 sample. Four enemies
        # still attacked the tank at melee distance. The first new target was
        # visible at 1080500, after self-defence succeeded at 1080005.
        select = body(read(STRATEGY + "actions/ChooseTargetActions.cpp"), "bool SelectNewTargetAction::Execute")
        state = read(STRATEGY + "triggers/BotStateTriggers.cpp")
        end = body(state, "bool CombatEndTrigger::IsActive")
        start = body(state, "bool CombatStartTrigger::IsActive")
        invalid = read(STRATEGY + "values/InvalidTargetValue.cpp")
        clock = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("tbhost::LivePartyEnemy(bot, target) && CcGuard(ai).FightsGroup(target)", invalid)
        self.assertLess(select.index("UNIT_STAT_CAN_NOT_REACT_OR_LOST_CONTROL"), select.index('"current target", nullptr'))
        self.assertRegex(select, r"!WaitForAttackStrategy::ShouldWait\(ai\).*\n\s*\{\n.*PartyRecoveryTargets\(ai\)")
        self.assertLess(select.index("PartyRecoveryTargets(ai)"), select.index("tank->PickEngagedTarget("))
        self.assertIn("RecoverPartyTargetAction(ai, next).Execute(event)", select)
        self.assertIn("HasLivePartyAttacker(bot)", start)
        self.assertRegex(end, r"if \(!hasForeignAttackers && tbhost::HasLivePartyAttacker\(bot\)\)\s*return false;")

        # The fallback runs even when the cached attacker gate refused the turn.
        self.assertRegex(select, r"\n    }\n\n    if \(guard && !explicitTarget")
        delay = re.search(r"constexpr uint32 retargetDelayMs = (\d+);\s*if", clock)
        self.assertIsNotNone(delay)
        gap_start, observed_recovery = 1068000, 1080500
        self.assertLessEqual(gap_start + int(delay[1]), gap_start + 1000)
        self.assertGreater(observed_recovery, gap_start + 1000)
        self.assertIn("SetAIInternalUpdateDelay(retargetDelayMs)", clock)

    def test_recovery_filters_before_role_ranking(self):
        host = read("forever/src/host/TbHostPartyCombat.cpp")
        for guard in ("IsCrowdControlled", "IsHeldCcMark", "IgnoreTarget", "IsIgnored", "OpeningHoldFor",
                      "IsWithinLOSInMap", "isPathTo", "HealSightWalkWakes"):
            with self.subTest(guard=guard):
                self.assertIn(guard, host)
        for role in ("Tank", "Dps"):
            target = read(STRATEGY + f"values/{role}TargetValue.cpp")
            self.assertIn(f"{role}TargetValue::PickEngagedTarget", target)

    def test_live_volley_passes_before_the_damage_veto(self):
        threat = body(read(STRATEGY + "generic/ThreatStrategy.cpp"), "float ThreatMultiplier::GetValue")
        selector = body(read(STRATEGY + "values/InterruptTargetValue.cpp"), "bool ai::PartyInterruptPassesThreat")
        charged_spells = re.search(r"bool const pure = (.*);", selector)
        self.assertIsNotNone(charged_spells)
        pure_spells = set(re.findall(r'"([^"]+)"', charged_spells[1]))
        # Both sampled windows overlap live casts of 8398. A pure interrupt
        # must pass on the first engine decision with that cast available.
        for begin, end, vetoes in [(926737, 928244, 31), (1072417, 1075020, 53)]:
            with self.subTest(spell=8398, window_ms=end - begin, vetoes=vetoes):
                gate = threat.find("if (PartyInterruptPassesThreat(ai, interruptAction))\n        return 1.0f;")
                kick_passes = "kick" in pure_spells and 0 <= gate < threat.index("ThreatCapInterruptExempt(")
                self.assertEqual(0 if kick_passes else vetoes, 0)
        self.assertEqual(pure_spells, {"kick", "pummel", "shield bash", "counterspell"})

    def test_damage_exception_is_limited_to_the_last_interrupt(self):
        source = read(STRATEGY + "values/InterruptTargetValue.cpp")
        host = read("forever/src/host/TbHostPartyCombat.cpp")
        threat = read(STRATEGY + "generic/ThreatStrategy.cpp")
        rule = body(source, "bool ai::PartyInterruptPassesThreat(")
        for guard in ("PlayerLedDungeon", "StopsCastOf", "CastsAtParty", "earth shock", "OtherPartyInterruptReady"):
            with self.subTest(guard=guard):
                self.assertIn(guard, rule)
        self.assertIn("pure || !OtherPartyInterruptReady(ai->GetBot(), enemy)", rule)
        self.assertIn("CastsAtParty(ai, best) && OtherPartyInterruptReady(bot, best)", source)
        self.assertIn("SPELL_STATE_PREPARING", host)
        self.assertIn("cast->m_spellInfo->IsAffectingArea()", host)
        self.assertIn('trigger active", "high threat"', threat)

    def test_interrupt_threat_check_can_read_the_action_target(self):
        actions = read(STRATEGY + "actions/GenericSpellActions.h")
        interrupt = actions.split("class CastInterruptSpellAction :", 1)[1].split("\n    };", 1)[0]
        public_members = interrupt.split("public:", 1)[1].split("protected:", 1)[0]
        self.assertIn("using CastSpellAction::GetTarget;", public_members)

    def test_invalid_target_includes_the_party_scope_declaration(self):
        invalid = read(STRATEGY + "values/InvalidTargetValue.cpp")
        self.assertIn('#include "host/TbAoeKeepLanding.h"', invalid)

    def test_five_player_lead_scopes_both_changes(self):
        scope = body(read("forever/src/slice/SliceAiFactory.cpp"), "bool PlayerLedDungeon(Player* bot)")
        self.assertIn("group->isRaidGroup()", scope)
        self.assertIn("group->GetMembersCount() > 5", scope)
        self.assertIn("BotLedRunLeadOfParty(bot)", scope)
        self.assertIn("IsRealPlayer_Helper(leader)", scope)


if __name__ == "__main__":
    unittest.main()
