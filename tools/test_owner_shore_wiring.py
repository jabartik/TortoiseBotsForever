"""Check the dungeon shore replay's movement and interruption wiring."""

from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1] / "ai/playerbot"
AI = (ROOT / "PlayerbotAI.cpp").read_text()
FOLLOW = (ROOT / "strategy/actions/FollowActions.cpp").read_text()
RANGE = (ROOT / "strategy/triggers/RangeTriggers.h").read_text()


def body(source, signature):
    return source.split(signature, 1)[1].split("\n}", 1)[0]


class OwnerShoreWiring(unittest.TestCase):
    def test_scoped_sampling_and_interruption(self):
        self.assertIn("UpdateOwnerShoreTrail();", body(AI, "void PlayerbotAI::UpdateAI("))
        update = body(AI, "void PlayerbotAI::UpdateOwnerShoreTrail(")
        for guard in ("followOwnerSteps", "DungeonRunSwimOn", "IsRealPlayer", "GetGroup()", "FindMap()",
                      "IsBeingTeleported()", "IsAlive()", "CanMove()", '"stay"', '"explicit attack target"',
                      "IsInCombat()", "StopMoving()"):
            self.assertIn(guard, update)
        self.assertIn("ownerShore = {};", body(AI, "void PlayerbotAI::NoteTeleportAcked("))

    def test_replay_owns_follow_and_formation(self):
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertLess(follow.index("FollowOwnerShore("), follow.index("RescueStalledDungeonFollow("))
        for method in ("Execute", "isUseful"):
            self.assertIn("OwnerShoreReady()", body(FOLLOW, f"bool FormationStationAction::{method}("))
        self.assertIn("OwnerShoreReady()", RANGE.split("class UpdateFollowTrigger", 1)[1].split("\n    };", 1)[0])

    def test_launch_uses_recorded_vertices_and_safety_checks(self):
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        for call in ("OwnerShoreJoin", "ReplayPoints", "OwnerShoreOpenPrefix", "PlayerDungeonShutDoorOnWay",
                     "ClipBeforePack", "SurfacingForBreath", "MovebyPath", "Launch", "playerDungeonDoors.splineId"):
            self.assertIn(call, replay)
        self.assertNotIn("getPathStepFrom", replay)
        self.assertNotIn("TrySwimLeg", replay)


if __name__ == "__main__":
    unittest.main()
