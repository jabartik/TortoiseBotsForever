"""Player-follow ledge regressions from the two deck recordings."""
import math
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
REACH = (ACTIONS / "ReachTargetActions.cpp").read_text()
REACH_H = (ACTIONS / "ReachTargetActions.h").read_text()
POLICY = (ROOT / "ai/playerbot/RouteReplayPolicy.h").read_text()
TRAIL = (ROOT / "ai/playerbot/policy/move/OwnerTrailPolicy.h").read_text()
RAISE = (ROOT / "ai/playerbot/policy/death/PartyRaisePolicy.h").read_text()
MANAGER = (ROOT / "forever/src/TbBotMgr.cpp").read_text()

# Anonymized samples rounded to a tenth of a yard.
DECK_DROPS = (
    ((14.8, -588.9, 27.1), (17.4, -585.5, -17.8)),
    ((16.2, -586.7, 24.2), (3.9, -576.6, -17.4)),
    ((22.9, -588.9, 17.2), (21.1, -584.8, -17.9)),
)


def body(source, start):
    index = source.index(start)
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
        guard = body(MOVE, "static bool GroundWalkSupported(")
        self.assertIn("GroundWalkLegSupported(", guard)
        for name in ("MovementAction::DispatchMovement(", "MovementAction::LaunchLandWalk(", "bool ai::RunDoorPoint("):
            self.assertIn("GroundWalkSupported(", body(MOVE, name))

    def test_native_follow_has_no_unchecked_ground_fallback(self):
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        self.assertLess(follow.index("CheckedPlayerFollow("), follow.index("MoveFollow("))
        checked = body(MOVE, "bool MovementAction::CheckedPlayerFollow(")
        self.assertIn("MoveTo2(", checked)
        self.assertIn("playerFollowPathMs", checked)
        fallback = body(MANAGER, "void BotMgr::Think(")
        self.assertLess(fallback.index("GroundWalkLegSupported("), fallback.index("MoveFollow("))

    def test_trail_hop_uses_recorded_same_floor_steps_and_is_opt_in(self):
        hop = limit(TRAIL, "kOwnerGapHopYd")
        self.assertEqual(hop, 15.0)
        before, after = (10.1, -590.9, 30.7), (22.2, -582.9, 30.9)
        self.assertLess(math.dist(before, after), hop)
        cross = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertIn("sPlayerbotAIConfig.followOwnerSteps", cross)
        self.assertIn("OwnerGapLanding(", cross)
        self.assertIn("gapWaitSaid", cross)
        self.assertIn("MoveTo2(", cross)

    def test_healer_can_take_a_complete_short_detour(self):
        self.assertEqual(limit(RAISE, "kPlayerPartyDetourYd"), 80.0)
        self.assertIn("kPlayerPartyDetourYd", body(REACH, "ai::RaiseWalkLeg ai::RaiseWalkLegFor("))
        self.assertIn("kPlayerPartyDetourYd", REACH_H)
        self.assertIn("ledge || playerDetour ? &nearestSegment", REACH_H)


if __name__ == "__main__":
    unittest.main()
