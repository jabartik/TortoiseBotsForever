"""Replay the melee decisions from two player-led dungeon fights without a server."""
import os
import sys
import math
import re
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_player_caster_chase_wiring import POLICY, REACH, REACH_H, body, read

MOVEMENT = "ai/playerbot/strategy/actions/MovementActions.cpp"
OBJECTS = "ai/playerbot/strategy/values/NearestGameObjects.cpp"
AOE = "ai/playerbot/strategy/values/AoeValues.cpp"
ENGINE = "ai/playerbot/strategy/Engine.cpp"
RETRY = "ai/playerbot/RouteReplayPolicy.h"
REACTION = "ai/playerbot/strategy/ReactionEngine.cpp"
TRACE = "runtime/RunTrace.cpp"
RECORDS = "runtime/RunTraceRecords.h"
W10_TANK = (3561.1, -2952.3, 125.0)
W10_BOSS = (3559.1, -2954.3, 125.0)
W10_MAGE = (3546.2, -2960.2, 125.0)
W10_SHOOTERS = ((3542.2, -2965.9, 125.0), (3540.7, -2964.5, 125.0), (3537.3, -2958.3, 125.0))


def opening_wait(age, *, shooting=False, visible=True):
    hold = body(REACH, "bool ai::OpeningHoldFor(")
    deadline = int(re.search(r"kOpeningHoldMs = (\d+)", read(POLICY))[1])
    skips_shooter = "StandingRangedAttacker(" in hold and shooting and visible
    return age < deadline and not skips_shooter


def chase_refused(distance, *, shooting, visible=True, wakes=False, boss=None, victim_in_melee=False,
                  tank=True, healer_health=None):
    hold = body(REACH, "bool ai::PlayerChaseHeld(")
    if "if (BossBeforeRangedAdd(ai, bot, target))\n        return true;" in hold:
        boss_pick = body(REACH, "Unit* ai::BossBeforeRangedAdd(")
        if boss and shooting and "IsBossUnit(boss)" in boss_pick:
            alive = boss != "dead" or "boss->IsAlive()" not in boss_pick
            engaged = boss != "idle" or "boss->IsInCombat()" not in boss_pick
            attackable = boss != "unattackable" or "bot->IsValidAttackTarget(boss)" not in boss_pick
            damageable = boss != "immune" or "!boss->IsImmunedToDamage(SPELL_SCHOOL_MASK_ALL)" not in boss_pick
            rescue = tank and healer_health is not None and re.search(
                r"if \(tank && victimPlayer &&.+?victimPlayer->GetHealthPct\(\) < ([\d.]+)f.+?return nullptr;",
                boss_pick, re.S,
            )
            at_range = not victim_in_melee or "target->IsWithinMeleeRange(victim)" not in boss_pick
            healer_in_danger = rescue and healer_health < float(rescue[1])
            if alive and engaged and attackable and damageable and at_range and not healer_in_danger:
                return True
    known_shooter = "StandingRangedAttacker(" in hold and shooting and visible
    checks_shooter_path = re.search(
        r"if \(standingRanged && checkPath[^\n]*\)\s*\{[^}]*getPathStepFrom[^}]*PlayerChaseWalkWakes\([^;]*&path\)", hold
    )
    return (wakes and bool(checks_shooter_path)) or (distance > 20 and not known_shooter)


class MeleeRangedReplay(unittest.TestCase):
    def test_w10_melee_stays_with_the_live_boss(self):
        self.assertLess(math.dist(W10_TANK, W10_BOSS), 5)
        for shooter in W10_SHOOTERS:
            distance = math.dist(W10_TANK, shooter)
            with self.subTest(shooter=shooter):
                self.assertTrue(20 <= distance <= 30)
                self.assertGreater(math.dist(W10_MAGE, shooter), 5)
                self.assertTrue(chase_refused(distance - 5, shooting=True, boss="live"))

    def test_w10_melee_approaches_after_the_boss_dies_or_without_a_boss(self):
        for boss in ("dead", "idle", None):
            for shooter in W10_SHOOTERS:
                with self.subTest(boss=boss, shooter=shooter):
                    self.assertFalse(chase_refused(math.dist(W10_TANK, shooter) - 5, shooting=True, boss=boss))

    def test_tank_approaches_the_shooter_when_the_boss_cannot_be_hurt(self):
        for boss in ("unattackable", "immune"):
            with self.subTest(boss=boss):
                self.assertFalse(chase_refused(25, shooting=True, boss=boss))

    def test_tank_approaches_the_shooter_only_for_a_healer_below_35_percent(self):
        for health, held in ((30, False), (35, True), (80, True)):
            with self.subTest(health=health):
                self.assertEqual(chase_refused(25, shooting=True, boss="live", healer_health=health), held)
        self.assertTrue(chase_refused(25, shooting=True, boss="live", healer_health=30, tank=False))

    def test_selected_and_attacking_bosses_use_the_same_attackability_check(self):
        boss_pick = body(REACH, "Unit* ai::BossBeforeRangedAdd(")
        self.assertRegex(boss_pick, r"if \(Unit\* const boss = PlayerKillFirstBoss\(ai, bot\); canAttack\(boss\)\)")
        self.assertRegex(boss_pick, r"Unit\* const boss = ai->GetUnit\(guid\); canAttack\(boss\) &&")

    def test_boss_hold_stops_reach_before_movement_and_prefers_the_boss(self):
        wrapper = body(REACH_H, "bool Execute(Event& event) final")
        self.assertRegex(wrapper, r"if \(!playerOrder && BossBeforeRangedAdd\(ai, bot, target\)\)\s+return false;")
        self.assertLess(wrapper.index("BossBeforeRangedAdd("), wrapper.index("ExecuteReach("))
        stand_in = body(REACH, "Unit* ai::PlayerChaseStandIn(")
        self.assertRegex(stand_in, r"if \(other == boss\)\s+return other;")
        self.assertFalse(chase_refused(12, shooting=True, boss="live", victim_in_melee=True))

    def test_a_stationary_shooter_is_reached_at_both_distances(self):
        target = (3534, -2963, 125)
        for bot in ((3562, -2947, 125), (3565, -2948, 125)):
            end_distance = math.dist(bot, target) - 5
            for ms in (1000, 6000, 166000, 290000):
                with self.subTest(bot=bot, ms=ms):
                    self.assertFalse(opening_wait(ms, shooting=True))
                    self.assertFalse(chase_refused(end_distance, shooting=True))

    def test_a_refusal_retries_and_switches_at_ten_seconds(self):
        note = body(MOVEMENT, "void ai::NoteGroundReachRefused(")
        wrapper = body(REACH_H, "bool Execute(Event& event) final")
        stand_in = body(REACH, "Unit* ai::PlayerChaseStandIn(")
        clock = re.search(r"GetGameTimeMS\(\) - retry\.firstRefusedMs >= (\d+)", read(REACH))
        original_kept = "it->second.Recent(now)" in note and "2 * kFollowRefusalRetryMs" in read(RETRY)
        for ms in range(0, 16000, 2000):
            first = 0 if original_kept else ms
            retarget = bool(clock and ms - first >= int(clock[1]))
            self.assertEqual(retarget, ms >= 10000, ms)
        self.assertIn("RecoverRefusedMelee(", wrapper)
        self.assertIn("to.isPathTo(", stand_in)
        self.assertIn("PlayerChaseWalkWakes(", stand_in)
        recovery = body(REACH, "bool ai::ReachTargetAction::RecoverRefusedMelee(")
        self.assertLess(recovery.index("PlayerChaseStandIn("), recovery.index("WaitNearPlayer("))

    def test_a_recovery_uses_the_same_attack_as_ground_fight_recovery(self):
        for file, signature in ((REACH, "bool ai::ReachTargetAction::RecoverRefusedMelee("),
                                (MOVEMENT, "bool MovementAction::RecoverGroundFight(")):
            self.assertIn("AttackGroundFightTarget(leader, other)", body(file, signature))
        attack = body(MOVEMENT, "bool MovementAction::AttackGroundFightTarget(")
        self.assertIn('.Attack(leader, target)', attack)

    def test_a_useless_reach_has_a_retry_delay(self):
        engine = body(ENGINE, "bool Engine::DoNextAction(")
        delay = re.search(r"nowMs - meleeUselessMs < (\d+)", engine)
        asks, last = 0, -1000
        for now in range(0, 1000, 7):
            if not delay or now - last >= int(delay[1]):
                asks, last = asks + 1, now
        self.assertLessEqual(asks, 5)
        self.assertIn("meleeUselessTarget = meleeTarget", engine)
        self.assertIn('!event.IsPlayerOrder() &&\n                    action->getName() == "reach melee"', engine)
        self.assertIn("NodeCheck check(actionNode)", engine)
        self.assertIn("delete node;", body(ENGINE, "~NodeCheck()"))

    def test_b_keeps_existing_cloud_detection_until_the_spell_is_known(self):
        for file, signature in ((OBJECTS, "void PushDynObjHazard("), (AOE, "bool HasAreaDebuffValue::Calculate(")):
            self.assertIn("if (!spellProto)", body(file, signature).split("DynamicObjectEffectIndex", 1)[0])

    def test_b_names_the_chosen_hazard_when_moving_or_held(self):
        for signature, kinds in (("AvoidAuraWithDynamicObj", ('"ground", circle.spellId',)),
                                 ("AvoidDamagingTrap", ('"trap", GameObjectTrapSpellIdCompat(goInfo)',)),
                                 ("AvoidTriggerNpc", ('"creature", triggerProto->Id', '"list", row->auraSpellId',
                                                      '"trap", mine->armingAura'))):
            sensor = body(MOVEMENT, f"bool AvoidAoeAction::{signature}(")
            for kind in kinds:
                self.assertIn("traceHazard = {" + kind, sensor)
        for file, signature in ((REACTION, "bool ReactionEngine::ListenAndExecute("),
                                (MOVEMENT, "void AvoidAoeAction::LogLedgeStay("),
                                (MOVEMENT, "void AvoidAoeAction::NotePackStep(")):
            self.assertIn("ReactionHazardTrace()", body(file, signature))
        detail = body(MOVEMENT, "std::string AvoidAoeAction::ReactionHazardTrace(")
        for field in ("kind", "spellId", "x", "y", "z", "radius"):
            self.assertIn(f"traceHazard.{field}", detail)
        trace = body(TRACE, "void RunTraceSession::NoteReactionStep(")
        self.assertIn("e.aoe = aoe", trace)
        self.assertIn('l.Str("aoe", e.aoe)', read(RECORDS))

    def test_a_melee_pull_still_has_six_seconds_to_arrive(self):
        self.assertTrue(opening_wait(5999))
        self.assertFalse(opening_wait(6000))
        self.assertLess(body(REACH, "bool ai::OpeningHoldFor(").index("age >= kOpeningHoldMs"),
                        body(REACH, "bool ai::OpeningHoldFor(").index("OpeningHold(tankYd"))

    def test_a_caster_next_to_a_sleeping_group_is_left_to_come_around(self):
        self.assertTrue(opening_wait(1000, shooting=True, visible=False))
        self.assertTrue(chase_refused(28, shooting=True, visible=False))
        self.assertTrue(chase_refused(12, shooting=True, wakes=True))
        self.assertTrue(chase_refused(28, shooting=True, wakes=True))
        self.assertIn("PlayerChaseHeld(ai, bot, target, -1.0f, nullptr, true)",
                      body(REACH_H, "virtual bool ExecuteReach(Event& event)"))

    def test_a_real_ground_area_still_interrupts_the_approach(self):
        self.assertIn("AvoidAuraWithDynamicObj(radius, center)", body(MOVEMENT, "bool AvoidAoeAction::Execute("))
        self.assertIn("InsideAoeHazard(", body(MOVEMENT, "bool AvoidAoeAction::AvoidAuraWithDynamicObj("))


if __name__ == "__main__":
    unittest.main()
