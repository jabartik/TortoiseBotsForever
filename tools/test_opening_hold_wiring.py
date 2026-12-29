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
        for guard in ("PlayerChaseLeader(ai, bot, true)", "IsHeal(", "StandPullPlayerOrdered", "250"):
            self.assertIn(guard, policy)
        leader = body(glue, "Player* ai::PlayerDungeonRealPlayer(")
        self.assertIn("leaderOnly ? nullptr", leader)
        self.assertIn("group->GetLeaderGUID()", leader)
        self.assertIn("OpeningHold(", policy)
        self.assertLess(policy.index("held.find("), policy.index("OpeningHold("))
        self.assertLess(policy.index("now - start->second >= 6000"), policy.index("held.find("))
        self.assertLess(policy.index("now - hit->second < 3000"), policy.index("held.find("))
        self.assertIn("!member->IsAlive()", policy)
        self.assertIn("pack.id != tbhost::GuidKey(target->GetGUID())", policy)
        feed = "forever/src/host/TbHostBehaviourFeed.cpp"
        self.assertIn("NotePlayerChaseContact(attacker, victim, true)", body(feed, "void NoteDamager("))
        hit = body("forever/src/TbScripts.cpp", "void OnHitOutcome(")
        self.assertIn("NotePlayerChaseContact(attacker, victim, false,", hit)
        self.assertIn("damage && (!spellId || (spell && spell->DmgClass == SPELL_DAMAGE_CLASS_MELEE))", hit)
        contact = body(feed, "void NotePlayerChaseContact(")
        self.assertIn("if (damage) botAI->openingHits.try_emplace", contact)
        self.assertIn("if (melee) botAI->openingHits[member]", contact)


if __name__ == "__main__":
    unittest.main()
