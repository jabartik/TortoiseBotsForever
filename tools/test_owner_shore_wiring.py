"""Check the dungeon shore replay's movement and interruption wiring."""

from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
BOT = ROOT / "ai/playerbot"
AI = (BOT / "PlayerbotAI.cpp").read_text()
FOLLOW = (BOT / "strategy/actions/FollowActions.cpp").read_text()
RANGE = (BOT / "strategy/triggers/RangeTriggers.h").read_text()
DOORS = (BOT / "strategy/actions/ReachTargetActions.cpp").read_text()
TRAVEL = (BOT / "TravelNode.cpp").read_text()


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
                      "IsBeingTeleported()", "IsAlive()"):
            self.assertIn(guard, update)
        self.assertRegex(update, r"auto const stop = \[&\]\s*\{\s*if \(live\)\s*StopMoving\(\);")
        self.assertRegex(update, r"following = .*?&& !HasStrategy\(\"stay\"")
        self.assertRegex(update, r"fighting = bot->IsInCombat\(\) \|\| guide->IsInCombat\(\);")
        self.assertRegex(update, r'blocked = !CanMove\(\)[^;]*"explicit attack target"[^;]*;\s*'
                                 r"bool const wasReady = ownerShore.ready;\s*"
                                 r"ownerShore.Interrupt\(following, fighting, blocked, live, stop\);")
        self.assertIn("ownerShore = {};", body(AI, "void PlayerbotAI::NoteTeleportAcked("))

    def test_replay_owns_follow_and_formation(self):
        update = body(AI, "void PlayerbotAI::UpdateAI(")
        self.assertRegex(update, r"if \(OwnerShoreReady\(\)\)\s+ownerSteps.ResetWalk\(\);\s+else\s+UpdateOwnerSteps\(\);")
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertLess(follow.index("FollowOwnerShore("), follow.index("FollowOwnerSteps("))
        for method in ("Execute", "isUseful"):
            self.assertIn("OwnerShoreReady()", body(FOLLOW, f"bool FormationStationAction::{method}("))
        self.assertIn("OwnerShoreReady()", RANGE.split("class UpdateFollowTrigger", 1)[1].split("\n    };", 1)[0])

    def test_wet_track_takes_over_running_follow_before_it_can_detour(self):
        update = body(AI, "void PlayerbotAI::UpdateOwnerShoreTrail(")
        self.assertRegex(update, r"if \(wet && ownerShore.ready && !wasReady[^\n]*\)\s*\{[^}]+StopMoving\(\);")
        execute = body(FOLLOW, "bool FollowAction::Execute(Event&)")
        self.assertIn("!ai->OwnerShoreReady() && trail->swimSpline", execute)
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        self.assertLess(replay.index("SurfacingForBreath("), replay.index("MovebyPath("))
        self.assertLess(replay.index("if (live)"), replay.index("OwnerShoreWetGoal("))
        urgent = RANGE.split("class OutOfFreeMoveRangeTrigger", 1)[1]
        self.assertIn("!shore.WaitingForSwimmer() && shore.ProbeDue(", urgent)

    def test_door_checks_follow_the_replay_guide_and_exits_release_follow(self):
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        self.assertRegex(replay, r"PathCrossesExit\(bot, points\)\)\s*\{\s*shore.Exhaust\(\);\s*return false;")
        self.assertIn("PlayerDungeonShutDoorOnWay(ai, bot, prefix, followTarget)", replay)
        way = body(DOORS, "bool ai::PlayerDungeonShutDoorOnWay(")
        self.assertIn("PlayerDungeonHasShutDoor(ai, bot, nullptr, followed)", way)
        door_net = body(DOORS, "void PlayerDungeonFollowDoorNet(")
        self.assertIn("GetOwnerShoreTrail().spline", door_net)
        self.assertIn("PlayerDungeonFollowLeader(ai, bot, followed)", door_net)

    def test_replay_pack_check_looks_ahead_from_underwater(self):
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        self.assertIn("ClipBeforePack(ai, bot, false, pack, true)", replay)
        pack = body(TRAVEL, "void TravelPath::ClipBeforePack(")
        self.assertIn('"possible targets no los"', pack)
        self.assertRegex(pack, r"alongRoute \?[^;]*:\s*creature->CanStartAttack\(mover, false\)")

    def test_launch_uses_recorded_vertices_and_safety_checks(self):
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        for call in ("OwnerShoreJoin", "ReplayPoints", "OwnerShoreOpenPrefix", "PlayerDungeonShutDoorOnWay",
                     "ClipBeforePack", "SurfacingForBreath", "MovebyPath", "Launch", "playerDungeonDoors.splineId"):
            self.assertIn(call, replay)
        self.assertNotIn("getPathStepFrom", replay)
        self.assertNotIn("TrySwimLeg", replay)


if __name__ == "__main__":
    unittest.main()
