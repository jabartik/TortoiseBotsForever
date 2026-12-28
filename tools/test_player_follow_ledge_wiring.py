"""Player-follow ledge regressions from the two deck recordings."""
import math
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
REACH = (ACTIONS / "ReachTargetActions.cpp").read_text()
REACH_H = (ACTIONS / "ReachTargetActions.h").read_text()
POLICY = (ROOT / "ai/playerbot/RouteReplayPolicy.h").read_text()
TRAIL = (ROOT / "ai/playerbot/policy/move/OwnerTrailPolicy.h").read_text()
RAISE = (ROOT / "ai/playerbot/policy/death/PartyRaisePolicy.h").read_text()
MANAGER = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
GROUND = (ROOT / "forever/src/host/TbGroundFollowWalk.h").read_text()

# Anonymized samples rounded to a tenth of a yard.
DECK_DROPS = (
    ((14.8, -588.9, 27.1), (17.4, -585.5, -17.8)),
    ((16.2, -586.7, 24.2), (3.9, -576.6, -17.4)),
    ((22.9, -588.9, 17.2), (21.1, -584.8, -17.9)),
)


def body(source, start):
    index = source.find(start)
    if index < 0:
        raise AssertionError(f"Missing {start}")
    return source[index:source.index("\n}\n", index)]


def limit(source, name):
    match = re.search(rf"\b{name} = (\d+(?:\.\d+)?)f;", source)
    if match is None:
        raise AssertionError(f"Missing {name}")
    return float(match[1])


class PlayerFollowLedgeTest(unittest.TestCase):
    def test_recorded_drops_need_ground_in_both_directions(self):
        drop = limit(POLICY, "kGroundWalkCheckDz")
        self.assertEqual(drop, 6.0)
        for samples in DECK_DROPS:
            for start, end in zip(samples, samples[1:]):
                self.assertGreater(abs(end[2] - start[2]), drop)
        guard = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        self.assertIn("_currentSplineIdx()", guard)
        self.assertIn("kGroundWalkCheckMs = 300u", POLICY)
        self.assertIn("gapRead.Due(", guard)
        self.assertLess(guard.index("GroundSplineBlockedAt("), guard.index("StopMoving()"))
        self.assertIn("UpdatePlayerFollowWalk(this)", body(AI, "void PlayerbotAI::UpdateAI("))
        self.assertIn("GroundSplineBlockedAt(", body(MANAGER, "void BotMgr::CheckBasicFollowWalk("))
        for name in ("MovementAction::DispatchMovement(", "MovementAction::LaunchLandWalk("):
            self.assertIn("GroundWalkSupported(", body(MOVE, name))

    def test_flat_ground_keeps_native_follow(self):
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        self.assertIn("MoveFollow(", follow)
        self.assertNotIn("CheckedPlayerFollow", follow)
        self.assertNotIn("getPathStepFrom(", body(MOVE, "bool ai::UpdatePlayerFollowWalk("))
        self.assertLess(POLICY.index("std::fabs(dz) <= kGroundWalkCheckDz"), POLICY.index("!floor(ax +"))
        fallback = body(MANAGER, "void BotMgr::Think(")
        self.assertIn("MoveFollow(", fallback)
        self.assertNotIn("basicGroundFollowMs", fallback)

    def test_same_floor_hop_uses_the_dungeon_trail_with_steps_off(self):
        hop = limit(TRAIL, "kOwnerGapHopYd")
        self.assertEqual(hop, 15.0)
        before, after = (10.1, -590.9, 30.7), (22.2, -582.9, 30.9)
        self.assertLess(math.dist(before, after), hop)
        cross = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertNotIn("sPlayerbotAIConfig.followOwnerSteps", cross)
        self.assertIn("OwnerGapLanding(", cross)
        self.assertIn("gapWaitSaid", cross)
        self.assertIn("MoveTo2(", cross)
        record = body(AI, "void PlayerbotAI::UpdateOwnerSteps(")
        self.assertIn("TrimOwnerGapTrail(", record)
        self.assertIn("recordSteps = stepsOn || (gapTrail &&", record)
        self.assertIn("if (stepsOn &&", record)

    def test_player_drop_stays_available(self):
        guard = body(GROUND, "int32 GroundWalkBlockedAt(")
        self.assertIn("OwnerTrailFollowsDrop(", guard)
        self.assertIn("followsDown", body(MOVE, "bool MovementAction::StepDownOffLedge("))

    def test_open_world_and_bot_led_runs_skip_the_guard(self):
        leader = body(MOVE, "Player* ai::GroundFollowLeader(")
        self.assertIn("IsDungeon()", leader)
        self.assertIn("OwnerRunRole::BotLed", leader)
        self.assertIn("GetGroup()", leader)
        self.assertIn("IsFalling()", leader)
        self.assertIn("GroundFollowOnFoot(bot)", leader)
        foot = body(GROUND, "bool GroundFollowOnFoot(")
        for bypass in ("GetTransport()", "MOVEMENTFLAG_SWIMMING"):
            self.assertIn(bypass, foot)
        self.assertNotIn("groundFollower", body(MOVE, "bool MovementAction::DispatchMovement(").split(
            "if (fixedSpline || approachingDoor", 1)[-1].split(")", 1)[0])

    def test_healer_can_take_a_complete_short_detour(self):
        self.assertEqual(limit(RAISE, "kPlayerPartyDetourYd"), 80.0)
        self.assertIn("kPlayerPartyDetourYd", body(REACH, "ai::RaiseWalkLeg ai::RaiseWalkLegFor("))
        self.assertIn("kPlayerPartyDetourYd", REACH_H)
        self.assertIn("ledge || playerDetour ? &nearestSegment", REACH_H)


if __name__ == "__main__":
    unittest.main()
