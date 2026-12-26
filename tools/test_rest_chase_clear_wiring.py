#!/usr/bin/env python3
"""Wiring checks for TortoiseBots.Run.RestChaseClear: no bot, ranged and healers too, runs from a rest into a sleeping pack.

Pure rules: tools/test_rest_chase_clear_policy.cpp (the 11 cases). This file pins the glue: the key ships off, the rest rule
needs the run's Rest/Gather phase and no hold/event, the fight number, both reach actions and the charge/intercept/feral charge
and pet attack ask the one helper, and a player-led run, a player's order and the key 0 are left alone.

    python3 -m unittest tools/test_rest_chase_clear_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.RestChaseClear"
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
REACH_H = "ai/playerbot/strategy/actions/ReachTargetActions.h"
WARRIOR_H = "ai/playerbot/strategy/warrior/WarriorActions.h"
ATTACK = "ai/playerbot/strategy/actions/AttackAction.cpp"
TB_RUN = "forever/src/host/run/TbRun.cpp"
POLICY = "runtime/DungeonRunPolicy.h"


def text(rel):
    return (ROOT / rel).read_text()


def body(rel, head):
    src = text(rel)
    start = src.index(head)
    i = src.index("{", start + len(head) - 1)
    depth = 0
    for j in range(i, len(src)):
        depth += (src[j] == "{") - (src[j] == "}")
        if depth == 0:
            return src[i:j + 1]
    raise AssertionError("unbalanced braces after " + head)


class KeyAndDocs(unittest.TestCase):
    def test_the_key_ships_off_and_is_documented(self):
        self.assertRegex(text("forever/conf/tortoisebots.conf.dist"), rf"(?m)^{re.escape(KEY)} = 0$")
        self.assertIn(f"| `{KEY}` | `0` |", text("docs/server/configuration.md"))
        self.assertIn(f'restChaseClear = sConfigMgr->GetBoolDefault("{KEY}", false, true);',
                      text("forever/src/host/run/TbRunTuning.cpp"))
        self.assertIn("bool restChaseClear = false;", text("forever/src/host/run/TbRunTuning.cpp"))
        self.assertIn("bool RestChaseClearOn();", text("forever/src/host/run/TbRunTuning.h"))
        self.assertIn("RestChaseClear", text("CHANGELOG.md"))
        self.assertIn("TortoiseBots.Run.RestChaseClear", text("docs/play/dungeon-run-leader.md"))

    def test_key_off_returns_before_any_run_is_read(self):
        read = body(TB_RUN, "bool IdleClearOfMember(Player* member,")
        key = read.index("!tuning::HoldClearOfIdleOn()")
        other = read.index("!tuning::RestChaseClearOn()")
        self.assertLess(max(key, other), read.index("RunOfBot(member)"))
        self.assertLess(key, read.index("!member"))


class RuleFacts(unittest.TestCase):
    def test_the_rest_rule_is_rest_or_gather_outside_a_hold_or_event(self):
        read = body(TB_RUN, "bool IdleClearOfMember(Player* member,")
        self.assertIn("rule.restChaseKey = tuning::RestChaseClearOn();", read)
        self.assertIn("rule.phaseRest = rec->run.phase == DungeonRun::Phase::Rest;", read)
        self.assertIn("rule.phaseGather = rec->run.phase == DungeonRun::Phase::Gather;", read)
        self.assertIn("rule.holdOrEvent = DungeonRun::InEvent(rec->run);", read)
        self.assertIn("rule.standReleased = DungeonRun::StandIdleClearNow(rec->run);", read)
        self.assertIn("ai::IdleClearRuleActive(rule, restRule)", read)
        self.assertLess(read.index("IdleClearRuleActive(rule, restRule)"), read.index("ObjectAccessor::GetPlayer"))
        # A player-led run is left out before the rule reads any phase.
        self.assertLess(read.index("IsPlayerLed(*rec)"), read.index("IdleClearRuleActive(rule, restRule)"))

    def test_the_rest_rule_is_pure_and_runs_in_raids(self):
        policy = text("runtime/IdleClearPolicy.h")
        rule = body("runtime/IdleClearPolicy.h", "inline bool IdleClearRuleActive(IdleClearRuleFacts const& f, bool& restRule)")
        self.assertIn("if (f.playerLed)", rule)
        self.assertIn("f.restChaseKey && !f.holdOrEvent && (f.phaseRest || f.phaseGather)", rule)
        self.assertIn("restRule = true;", rule)
        stand = rule[rule.index("return f.holdClearKey && f.standReleased"):]
        self.assertIn("!f.raid", stand)
        rest = rule[:rule.index("return f.holdClearKey && f.standReleased")]
        self.assertNotIn("raid", rest)
        role = body("runtime/IdleClearPolicy.h",
                    "inline bool IdleClearRoleHeld(bool restRule, bool tank, bool ranged, bool healer)")
        self.assertIn("return restRule || IdleClearHolds(tank, ranged, healer);", role)
        self.assertIn("tools/test_rest_chase_clear_policy.cpp", policy)

    def test_the_rest_rule_counts_the_whole_party_in_combat(self):
        read = body(TB_RUN, "bool IdleClearOfMember(Player* member,")
        self.assertIn("bool const partyInCombat = restRule && PartyInCombat(*rec);", read)
        self.assertIn("ai::IdleClearFightGate(restRule, member->IsInCombat(), lead->IsInCombat(), partyInCombat)", read)
        self.assertNotIn("(!member->IsInCombat() && !lead->IsInCombat())", read)
        policy = body("runtime/IdleClearPolicy.h", "inline bool IdleClearFightGate(")
        self.assertIn("return restRule ? partyInCombat : (memberInCombat || leadInCombat);", policy)

    def test_the_fight_number_changes_with_a_new_fight(self):
        policy = text(POLICY)
        self.assertIn("std::uint32_t restChaseFightGen = 0;", policy)
        at = policy.index("r.restChaseFightGen = NextFightGeneration(r.restChaseFightGen);")
        around = policy[at - 500:at + 80]
        self.assertIn("if (!r.fighting)", around)
        self.assertIn("if (r.fightReentry)", around)
        self.assertLess(around.index("if (!r.fighting)"), around.index("r.restChaseFightGen = NextFightGeneration(r.restChaseFightGen);"))
        self.assertLess(around.index("if (r.fightReentry)"), around.index("r.restChaseFightGen = NextFightGeneration(r.restChaseFightGen);"))
        read = body(TB_RUN, "bool IdleClearOfMember(Player* member,")
        self.assertIn("restRule ? (rec->run.restChaseFightGen | DungeonRun::kFightBackFollowTokenBit)", read)
        self.assertIn("rec->run.standHoldGen", read)
        self.assertIn("fight = (std::uint64_t(rec->runId) << 32) | std::uint64_t(gen);", read)

    def test_the_reach_end_is_the_real_stop_and_the_release_is_melee_only(self):
        stop = body("runtime/IdleClearPolicy.h", "inline float IdleClearReachStopYd(")
        self.assertIn("if (range <= 0.0f || !inLos)", stop)
        self.assertIn("RangedApproachStopDistance(range) - contactDistance", stop)
        melee = body("runtime/IdleClearPolicy.h", "inline bool IdleClearMeleeReaches(")
        self.assertIn("return IdleClearHolds(tank, ranged, healer) && withinMelee;", melee)
        inreach = body(REACH, "bool IdleClearPartyInReach(")
        self.assertIn("IdleClearMeleeReaches(", inreach)
        # Melee only while the rest rule counts; HoldClearOfIdle alone keeps its own read (ranged with range and sight counts).
        self.assertIn("if ((meleeOnly || ai::IdleClearHolds(tank, ranged, healer))", inreach)
        self.assertIn('!healer && member->GetDistance(attacker) <= ai->GetRange("spell") &&', inreach)
        self.assertIn("IdleClearPartyInReach(ai, bot, restRule, health);", body(REACH, "bool ai::IdleClearReachHeld("))


class OneChaseHelper(unittest.TestCase):
    def test_the_helper_skips_the_role_test_at_rest_and_reuses_the_pure_rule(self):
        rule = body(REACH, "bool ai::IdleClearReachHeld(")
        self.assertIn("bool restRule = false;", rule)
        self.assertIn("IdleClearOfMember(bot, fight, lead, restRule)", rule)
        self.assertIn("(restOnly && !restRule)", rule)
        self.assertIn("IdleClearRoleHeld(restRule, PlayerbotAI::IsTank(bot, true), ai->IsRanged(bot), "
                      "PlayerbotAI::IsHeal(bot, true))", rule)
        for needle in ("ai::IdleClearWalkEnd(", "ai::IdleClearEndHeld(end, packs",
                       "ai::IdleClearStallTick(run.stall, inReach, health,",
                       "IdleClearHurtsHealer(bot, target)", "StandPullPlayerOrdered(ai, target)",
                       "ai::FormationPackSeen(bot, end.x, end.y, end.z, pack)", "GetAI(lead)"):
            self.assertIn(needle, rule)
        for banned in ("StopMoving", "MoveIdle", "Clear()"):
            self.assertNotIn(banned, rule)

    def test_both_reach_actions_ask_the_helper(self):
        header = text(REACH_H)
        base = body(REACH_H, r"class ReachTargetAction : public MovementAction")
        self.assertIn("if (!isFriend && IdleClearReachHeld(ai, bot, target,", base)
        self.assertIn("IdleClearReachStopYd(range, inLos, sPlayerbotAIConfig.contactDistance))", base)
        self.assertNotIn("IdleClearReachHeld(ai, bot, target, chaseDist)", base)
        call = base.index("IdleClearReachHeld(ai, bot, target,")
        self.assertLess(call, base.index("RunnerGuardStopsWalk("))
        self.assertLess(call, base.index("DecideRunnerChaseAt("))
        self.assertLess(call, base.index("MoveIntoRange(target, chaseDist)"))
        self.assertLess(call, base.index("MoveNear(target, chaseDist)"))
        for cls in ("ReachMeleeAction", "ReachSpellAction"):
            exe = body(REACH_H, rf"class {cls} : public ReachTargetAction")
            self.assertIn("return ReachTargetAction::ExecuteReach(event);", exe)

    def test_charge_intercept_and_feral_charge_ask_the_helper(self):
        header = text(REACH_H)
        cast = body(REACH_H, "class CastReachTargetSpellAction : public CastSpellAction")
        guard = cast.index("IdleClearReachHeld(ai, bot, GetTarget(), sPlayerbotAIConfig.meleeDistance, true)")
        self.assertLess(cast.index("LedgeHoldBeyondFor(ai, bot, GetTarget(), \"reach-spell\")"), guard)
        self.assertLess(guard, cast.index('HasStrategy("stay"'))
        self.assertLess(guard, cast.index("GapCloserIntoKeepout()"))
        warrior = text(WARRIOR_H)
        self.assertIn('REACH_ACTION(CastChargeAction, "charge", 8.0f);', warrior)
        self.assertIn('REACH_ACTION(CastInterceptAction, "intercept", 8.0f);', warrior)
        druid = text("ai/playerbot/strategy/druid/DruidActions.h")
        self.assertIn("class CastFeralChargeBearAction : public CastReachTargetSpellAction", druid)
        for sig in ("class CastInterceptOnEnemyHealerAction", "class CastWarriorGapCloserAction",
                    "class CastInterceptOnSnareTargetAction"):
            cls = body(WARRIOR_H, sig)
            self.assertIn("IdleClearReachHeld(ai, bot, ", cls)
            self.assertIn("sPlayerbotAIConfig.meleeDistance, true)", cls)

    def test_pet_attacks_ask_the_helper(self):
        can_pet = body(ATTACK, "bool AttackAction::CanPetAttack(PlayerbotAI* ai, Pet* pet, Unit* target)")
        guard = can_pet.index("ai::IdleClearReachHeld(ai, bot, target, sPlayerbotAIConfig.meleeDistance, true)")
        self.assertIn("pet->GetVictim() != target", can_pet[guard - 120:guard])
        self.assertIn("!ai->PlayerPetOrdered(pet->GetGUID())", can_pet[guard - 160:guard])
        actions = "ai/playerbot/strategy/actions/GenericActions.cpp"
        self.assertIn("AttackAction::CanPetAttack(ai, pet, target)", body(actions, "bool PetAttackAction::isUseful()"))

    def test_the_release_log_names_its_own_switch(self):
        held = body(REACH, "bool ai::IdleClearReachHeld(")
        self.assertIn('restRule ? "rest-chase-clear" : "hold-clear-of-idle", lead->GetName().c_str());', held)


if __name__ == "__main__":
    unittest.main()
