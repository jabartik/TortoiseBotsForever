"""Replay the melee decisions from two player-led dungeon fights without a server."""
import math
import re
import unittest

from test_player_caster_chase_wiring import POLICY, REACH, REACH_H, body, read

MOVEMENT = "ai/playerbot/strategy/actions/MovementActions.cpp"
OBJECTS = "ai/playerbot/strategy/values/NearestGameObjects.cpp"
AOE = "ai/playerbot/strategy/values/AoeValues.cpp"
ENGINE = "ai/playerbot/strategy/Engine.cpp"
RETRY = "ai/playerbot/RouteReplayPolicy.h"


def opening_wait(age, *, shooting=False, visible=True):
    hold = body(REACH, "bool ai::OpeningHoldFor(")
    deadline = int(re.search(r"kOpeningHoldMs = (\d+)", read(POLICY))[1])
    skips_shooter = "StandingRangedAttacker(" in hold and shooting and visible
    return age < deadline and not skips_shooter


def chase_refused(distance, *, shooting, visible=True, wakes=False):
    hold = body(REACH, "bool ai::PlayerChaseHeld(")
    known_shooter = "StandingRangedAttacker(" in hold and shooting and visible
    return wakes or (distance > 20 and not known_shooter)


def avoids_dynamic_effect(effect):
    cloud = body(OBJECTS, "void PushDynObjHazard(")
    return effect == 27 or "HasEffect(SPELL_EFFECT_PERSISTENT_AREA_AURA)" not in cloud


class MeleeRangedReplay(unittest.TestCase):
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

    def test_a_useless_reach_has_a_retry_delay(self):
        engine = body(ENGINE, "bool Engine::DoNextAction(")
        delay = re.search(r"nowMs - meleeUselessMs < (\d+)", engine)
        asks, last = 0, -1000
        for now in range(0, 1000, 7):
            if not delay or now - last >= int(delay[1]):
                asks, last = asks + 1, now
        self.assertLessEqual(asks, 5)
        self.assertIn("meleeUselessTarget = meleeTarget", engine)

    def test_b_a_single_target_shot_does_not_interrupt_the_approach(self):
        self.assertLess(math.dist((3540, -2974, 125), (3534, -2963, 125)), 16)
        self.assertEqual(["avoid aoe" if avoids_dynamic_effect(effect) else "reach melee"
                          for effect in (17, 2) * 45], ["reach melee"] * 90)
        aura = body(AOE, "bool HasAreaDebuffValue::Calculate(")
        self.assertIn("HasEffect(SPELL_EFFECT_PERSISTENT_AREA_AURA)", aura)

    def test_a_melee_pull_still_has_six_seconds_to_arrive(self):
        self.assertTrue(opening_wait(5999))
        self.assertFalse(opening_wait(6000))
        self.assertLess(body(REACH, "bool ai::OpeningHoldFor(").index("age >= kOpeningHoldMs"),
                        body(REACH, "bool ai::OpeningHoldFor(").index("OpeningHold(tankYd"))

    def test_a_caster_next_to_a_sleeping_group_is_left_to_come_around(self):
        self.assertTrue(opening_wait(1000, shooting=True, visible=False))
        self.assertTrue(chase_refused(28, shooting=True, visible=False))
        self.assertTrue(chase_refused(12, shooting=True, wakes=True))

    def test_a_real_ground_area_still_interrupts_the_approach(self):
        self.assertTrue(avoids_dynamic_effect(27))
        self.assertIn("AvoidAuraWithDynamicObj(radius, center)", body(MOVEMENT, "bool AvoidAoeAction::Execute("))
        self.assertIn("InsideAoeHazard(", body(MOVEMENT, "bool AvoidAoeAction::AvoidAuraWithDynamicObj("))


if __name__ == "__main__":
    unittest.main()
