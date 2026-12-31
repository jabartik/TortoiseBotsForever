#!/usr/bin/env python3
"""Action selection and damage wiring for the player-led opening hold."""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_player_caster_chase_wiring import body, read


ACTIONS = "ai/playerbot/strategy/actions/"
REACH = ACTIONS + "ReachTargetActions"
MOVEMENT = ACTIONS + "MovementActions.cpp"
WARRIOR = "ai/playerbot/strategy/warrior/WarriorActions.h"
DRUID = "ai/playerbot/strategy/druid/DruidActions.h"
HUNTER = "ai/playerbot/strategy/hunter/HunterActions.cpp"


def useful_in(path, action):
    return body(path, "class " + action + " :").split("isUseful() override", 1)[1].split("}", 1)[0]


class OpeningHoldWiring(unittest.TestCase):
    def test_reach_checks_are_in_usefulness(self):
        header = read(REACH + ".h")
        for action in ("ReachTargetAction", "RangedSightWalkAction", "ReachPullAction"):
            with self.subTest(action=action):
                self.assertIn("OpeningHoldFor(ai, bot, target, playerOrder)", useful_in(REACH + ".h", action))
        for action in ("ReachMeleeAction", "ReachSpellAction", "ReachPullAction"):
            self.assertIn("ReachTargetAction::isUseful()", header.split(f"class {action} :", 1)[1].split("\n    };")[0])

    def test_gap_closer_checks_are_in_usefulness(self):
        common = useful_in(REACH + ".h", "CastReachTargetSpellAction")
        self.assertIn("OpeningHoldFor(ai, bot, GetTarget(), playerOrder)", common)
        for path, action in (
            (WARRIOR, "CastWarriorGapCloserAction"),
            (WARRIOR, "CastInterceptOnEnemyHealerAction"),
            (WARRIOR, "CastInterceptOnSnareTargetAction"),
        ):
            with self.subTest(action=action):
                self.assertIn("::isUseful()", useful_in(path, action))
        self.assertIn('REACH_ACTION(CastChargeAction, "charge"', read(WARRIOR))
        self.assertIn('REACH_ACTION(CastInterceptAction, "intercept"', read(WARRIOR))
        self.assertIn("CastFeralChargeBearAction : public CastReachTargetSpellAction", read(DRUID))
        cast = body(ACTIONS + "GenericSpellActions.cpp", "bool CastSpellAction::isUseful(")
        for effect in ("LEAP", "CHARGE", "JUMP"):
            self.assertIn("HasEffect(SPELL_EFFECT_" + effect + ")", cast)
        self.assertIn("OpeningHoldFor(ai, bot, spellTarget, playerOrder)", cast)

    def test_flanks_and_trap_step_check_before_moving(self):
        for action in ("SetBehindTargetAction", "RearFlankAction"):
            self.assertIn("OpeningHoldFor", body(MOVEMENT, f"bool {action}::isUseful("))
        prowl = read(DRUID).split("class ProwlBehindAction :", 1)[1].split("bool isPossible", 1)[0]
        self.assertLess(prowl.index("OpeningHoldFor"), prowl.index("approachSinceMs = nowMs"))
        self.assertIn("OpeningHoldFor", body(HUNTER, "bool HunterFreezeTrapStepAction::isUseful("))

    def test_chase_installed_before_damage_stops_once_and_cannot_restart_while_held(self):
        dispatch = body(MOVEMENT, "bool MovementAction::GuardedChase(")
        self.assertIn("playerChaseWait.chaseTarget = playerOrder ? ObjectGuid() : target->GetGUID()",
                      " ".join(dispatch.split()))
        self.assertNotIn("openingFight", dispatch)
        supervise = body(REACH + ".cpp", "void ai::PlayerChaseSupervise(")
        self.assertIn("== CHASE_MOTION_TYPE", supervise)
        self.assertIn("target = sServerFacade.GetChaseTarget(bot)", supervise)
        start = supervise.index("if (target && (chasing ?")
        opening = supervise[start:supervise.index("FightTetherRemainingRoute", start)]
        for guard in ("wait.chaseTarget == target->GetGUID()", "IsFalling()", "IsJumping()"):
            self.assertLess(opening.index(guard), opening.index("OpeningHoldFor"))
        self.assertLess(opening.index("wait.chaseTarget.Clear()"), opening.index("StopMoving(false)"))
        self.assertIn("StopMoving(false)", opening)
        self.assertNotIn("refused", opening)
        self.assertNotIn("NoteGroundReachRefused", opening)
        stop = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::StopMoving(")
        self.assertIn("bot->GetMotionMaster()->MoveIdle();", stop)
        reach = useful_in(REACH + ".h", "ReachTargetAction")
        self.assertIn("OpeningHoldFor(ai, bot, target, playerOrder)", reach)

    def test_automatic_point_approach_uses_the_same_opening_hold(self):
        supervise = body(REACH + ".cpp", "void ai::PlayerChaseSupervise(")
        self.assertIn("wait.reachSplineId == bot->movespline->GetId()", supervise)
        self.assertIn("!wait.reachPlayerOrdered", supervise)
        self.assertLess(supervise.index("!wait.reachPlayerOrdered"), supervise.index("OpeningHoldFor("))
        self.assertIn("wait.reachSplineId = 0;", supervise)
        for approach in (body(MOVEMENT, "bool MovementAction::ChaseTo("),
                         body(REACH + ".h", "bool Execute(Event& event) final")):
            self.assertIn("bot->IsValidAttackTarget(", approach)
            self.assertIn("wait.reachPlayerOrdered =", approach)

    def test_scope_and_damage(self):
        glue = REACH + ".cpp"
        policy = body(glue, "bool ai::OpeningHoldFor(")
        for guard in ("PlayerChaseLeader(ai, bot, true)", "PlayerbotAI::IsHeal(bot)",
                      "ai->IsRanged(bot) && !PlayerbotAI::IsTank(bot)", "StandPullPlayerOrdered", "250"):
            self.assertIn(guard, policy)
        leader = body(glue, "Player* ai::PlayerDungeonRealPlayer(")
        self.assertIn("leaderOnly ? nullptr", leader)
        self.assertIn("group->GetLeaderGUID()", leader)
        self.assertIn("OpeningHold(", policy)
        self.assertLess(policy.index("held.find("), policy.index("OpeningHold("))
        self.assertIn("pack.id != tbhost::GuidKey(target->GetGUID())", policy)
        feed = "forever/src/host/TbHostBehaviourFeed.cpp"
        self.assertIn("NotePlayerChaseContact(attacker, victim, true)", body(feed, "void NoteDamager("))

    def test_absorbed_melee_releases_without_starting_the_damage_clock(self):
        hit = body("forever/src/TbScripts.cpp", "void OnHitOutcome(")
        melee = hit[hit.index("NotePlayerChaseContact(attacker, victim, false,"):]
        landed = hit[hit.index("bool const landed"):hit.index("if (!spellId && landed")]
        for outcome in ("MISS", "DODGE", "PARRY", "RESIST"):
            self.assertIn("outcome != HIT_OUTCOME_" + outcome, landed)
        self.assertIn("landed && (!spellId || (spell && spell->DmgClass == SPELL_DAMAGE_CLASS_MELEE))", melee)
        self.assertRegex(hit, r"if \(!spellId && landed[^\n]*\)\s+"
                         r"tbhost::botai::NoteDungeonPullHit\(attacker, victim, tbhost::botai::DungeonPullHit::Melee\);")
        self.assertNotIn("damage &&", hit)
        self.assertNotIn("&& damage", hit)
        contact = body("forever/src/host/TbHostBehaviourFeed.cpp", "void NotePlayerChaseContact(")
        self.assertRegex(contact, r"if \(damage && !startedMs\)\s+startedMs = WorldTimer::getMSTime\(\);")
        self.assertIn("ended = melee", contact)

    def test_wounded_victim_bypasses_reach_and_charge_hold_even_with_a_cached_hold(self):
        policy = body(REACH + ".cpp", "bool ai::OpeningHoldFor(")
        for guard in ("LiveGroupMembers(bot->GetGroup())", "member->IsAlive()", "member == target->GetVictim()"):
            self.assertIn(guard, policy)
            self.assertLess(policy.index(guard), policy.index("held.find("))
        self.assertRegex(policy, r"member->GetHealthPct\(\) < 60\.f\) return false;")
        rescue = body(ACTIONS + "ChooseTargetActions.cpp", "bool TankAssistAction::Execute(")
        self.assertIn("TankPlayerRescueTarget(ai)", rescue)
        self.assertNotIn("OpeningHoldFor", rescue)

    def test_near_then_far_and_a_second_target_do_not_restart_the_hold(self):
        policy = body(REACH + ".cpp", "bool ai::OpeningHoldFor(")
        proximity = "ended = (tankYd >= 0.f && tankYd <= 8.f) || playerYd <= 8.f;"
        self.assertIn(proximity, policy)
        self.assertLess(policy.index("|| ended ||"), policy.index(proximity))
        self.assertLess(policy.index(proximity), policy.index("held.find("))

    def test_assistants_share_the_first_damage_clock(self):
        feed = "forever/src/host/TbHostBehaviourFeed.cpp"
        contact = body(feed, "void NotePlayerChaseContact(")
        self.assertIn("(!melee && (!damage || startedMs))", contact)
        policy = body(REACH + ".cpp", "bool ai::OpeningHoldFor(")
        self.assertIn("now - *startedMs", policy)
        for name in ("openingHits", "OpeningPack"):
            self.assertNotIn(name, contact + policy)

    def test_melee_and_expiry_end_the_hold_until_the_party_leaves_combat(self):
        contact = body("forever/src/host/TbHostBehaviourFeed.cpp", "void NotePlayerChaseContact(")
        self.assertIn("if (ended ||", contact)
        self.assertIn("ended = melee", contact)
        policy = body(REACH + ".cpp", "bool ai::OpeningHoldFor(")
        self.assertLess(policy.index("|| ended ||"), policy.index("held.find("))
        self.assertIn("age >= kOpeningHoldMs", policy)
        orders = "forever/src/host/TbOrders.cpp"
        source = read(orders)
        reset = source[source.rindex("    if (", 0, source.index("ai->openingFight = {};")):
                       source.index("ai::PlayerChaseSupervise(ai, bot)")]
        self.assertIn("ai->openingFight.ended", reset)
        self.assertIn("!bot->IsInCombat() && !GroupMemberInCombat(bot)", reset)
        self.assertIn("ai->openingFight = {};", reset)
        self.assertIn("member->IsInCombat()", body(orders, "bool GroupMemberInCombat("))

    def test_teleport_drops_only_the_spatial_read(self):
        teleport = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::NoteTeleportAcked(")
        self.assertIn("openingRead = {};", teleport)
        for name in ("openingHits", "openingFight"):
            self.assertNotIn(name, teleport)

    def test_both_door_fixtures_match_the_production_declaration(self):
        declaration = "PlayerDungeonRealPlayer(PlayerbotAI* ai, Player* bot, bool leaderOnly = false);"
        self.assertIn(declaration, read("ai/playerbot/FollowShutDoorGlue.h"))
        for fixture in ("walk", "slot"):
            with self.subTest(fixture=fixture):
                source = read(f"forever/tools/player_door_{fixture}_fakes/scenarios.cpp")
                self.assertTrue(declaration in source, f"{fixture} fixture declaration differs from production")


if __name__ == "__main__":
    unittest.main()
