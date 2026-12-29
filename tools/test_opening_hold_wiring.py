#!/usr/bin/env python3
"""Action selection and damage wiring for the player-led opening hold."""

import unittest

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

    def test_existing_chase_is_stopped_without_booking_a_failure(self):
        supervise = body(REACH + ".cpp", "void ai::PlayerChaseSupervise(")
        held = supervise.index("OpeningHoldFor")
        for guard in ("reachSplineId", "IsFalling()", "IsJumping()"):
            self.assertLess(supervise.index(guard), held)
        opening = supervise[held:supervise.index("FightTetherRemainingRoute", held)]
        self.assertIn("StopMoving(false)", opening)
        self.assertNotIn("refused", opening)
        self.assertNotIn("NoteGroundReachRefused", opening)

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
        hit = body("forever/src/TbScripts.cpp", "void OnHitOutcome(")
        self.assertIn("NotePlayerChaseContact(attacker, victim, false,", hit)
        self.assertIn("damage && (!spellId || (spell && spell->DmgClass == SPELL_DAMAGE_CLASS_MELEE))", hit)

    def test_assistants_share_the_first_damage_clock(self):
        feed = "forever/src/host/TbHostBehaviourFeed.cpp"
        contact = body(feed, "void NotePlayerChaseContact(")
        self.assertIn("(!melee && (!damage || startedMs))", contact)
        self.assertRegex(contact, r"if \(!startedMs\)\s+startedMs = WorldTimer::getMSTime\(\);")
        policy = body(REACH + ".cpp", "bool ai::OpeningHoldFor(")
        self.assertIn("now - *startedMs", policy)
        for name in ("openingHits", "OpeningPack"):
            self.assertNotIn(name, contact + policy)

    def test_melee_and_expiry_end_the_hold_until_the_party_leaves_combat(self):
        contact = body("forever/src/host/TbHostBehaviourFeed.cpp", "void NotePlayerChaseContact(")
        self.assertIn("if (ended ||", contact)
        self.assertIn("ended = melee;", contact)
        policy = body(REACH + ".cpp", "bool ai::OpeningHoldFor(")
        self.assertLess(policy.index("|| ended ||"), policy.index("held.find("))
        self.assertRegex(policy, r"if \(age >= kOpeningHoldMs\)\s*\{\s+ended = true;")
        orders = "forever/src/host/TbOrders.cpp"
        source = read(orders)
        reset = source[source.index("if (ai->openingFight.startedMs"):source.index("ai::PlayerChaseSupervise(ai, bot)")]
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
