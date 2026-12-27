"""Check the dungeon shore replay's movement and interruption wiring."""

from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
BOT = ROOT / "ai/playerbot"
AI = (BOT / "PlayerbotAI.cpp").read_text()
FOLLOW = (BOT / "strategy/actions/FollowActions.cpp").read_text()
RANGE = (BOT / "strategy/triggers/RangeTriggers.h").read_text()


def body(source, signature):
    return source.split(signature, 1)[1].split("\n}", 1)[0]


class OwnerShoreWiring(unittest.TestCase):
    def test_water_track_has_its_own_disabled_switch(self):
        key = "AiPlayerbot.FollowPlayerWaterTrack"
        config = (BOT / "PlayerbotAIConfig.cpp").read_text()
        self.assertIn(f'followPlayerWaterTrack = config.GetBoolDefault("{key}", false);', config)
        self.assertIn(f"\n{key} = 0\n", (ROOT / "forever/conf/aiplayerbot.conf.dist").read_text())
        update = body(AI, "void PlayerbotAI::UpdateOwnerShoreTrail(")
        self.assertIn("if (!sPlayerbotAIConfig.followPlayerWaterTrack && !ownerShoreMap)", update)
        self.assertNotIn("followOwnerSteps", update)

    def test_scoped_sampling_and_interruption(self):
        self.assertIn("UpdateOwnerShoreTrail();", body(AI, "void PlayerbotAI::UpdateAI("))
        update = body(AI, "void PlayerbotAI::UpdateOwnerShoreTrail(")
        for guard in ("followPlayerWaterTrack", "DungeonRunSwimOn", "IsRealPlayer", "GetGroup()", "FindMap()",
                      "IsBeingTeleported()", "IsAlive()", "CanMove()", '"stay"', '"explicit attack target"',
                      "IsInCombat()", "StopMoving()"):
            self.assertIn(guard, update)
        self.assertIn("ownerShore = {};", body(AI, "void PlayerbotAI::NoteTeleportAcked("))

    def test_replay_owns_follow_and_formation(self):
        update = body(AI, "void PlayerbotAI::UpdateAI(")
        self.assertRegex(update, r"if \(OwnerShoreReady\(\)\)\s+ownerSteps.ResetWalk\(\);\s+else\s+UpdateOwnerSteps\(\);")
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertLess(follow.index("FollowOwnerShore("), follow.index("FollowOwnerSteps("))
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
