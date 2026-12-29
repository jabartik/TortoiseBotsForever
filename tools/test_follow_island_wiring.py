"""Dungeon followers only step onto floor with a route back to the leader."""
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
FOLLOW = (ACTIONS / "FollowActions.cpp").read_text()


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class FollowIslandWiring(unittest.TestCase):
    def test_landing_path_is_checked_at_the_spline_end(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        guard = recovery[recovery.index("launchGuard ="):recovery.index("bool const moved = MoveTo2(")]
        self.assertIn("DungeonFollowFloorReaches(bot, points.back(), goal.getVector3())", guard)
        self.assertIn("checkedEnd", guard)
        complete = body(MOVE, "bool ai::DungeonFollowFloorReaches(")
        for check in ("ExcludeSteepSlopes", "== PATHFIND_NORMAL", "points.front()", "points.back()"):
            self.assertIn(check, complete)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("if (groundLeader && !followLanding)\n            ai::RestorePlayerGroundWalk(ai);", dispatch)
        self.assertIn("GroundDropRoute(bot, dropTarget, pointPath, followLanding)", dispatch)
        self.assertLess(dispatch.index("launchGuard && !launchGuard(pointPath)"), dispatch.rindex("init.Launch()"))

    def test_island_probe_is_paced_and_only_used_in_recovery(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        for check in ("IsNonRaidDungeon()", "isRaidGroup()", "BotLedRunLead(bot)", "followIslandStep.Due",
                      "GroundDropLine", "FollowGroundLineClear", "PathCrossesExit", "WalkWakesIdlePack",
                      "TryFollowIslandLanding", '"follow-island-step"', '"follow-island-no-floor"'):
            self.assertIn(check, recovery)
        self.assertNotIn("Teleport", recovery)
        refused = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        stalled = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        self.assertIn("TryFollowFromOffMesh(leader, true)", refused)
        self.assertLess(stalled.index("if (!stalled)"), stalled.index("TryFollowFromOffMesh(followTarget, true)"))

    def test_station_checks_where_the_walk_would_end(self):
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertIn("DungeonFollowFloorReaches(bot, points.back(),", station)
        self.assertLess(station.index("DungeonFollowFloorReaches"), station.index("MoveTo(memory.slotMap"))
        self.assertIn("memory.slotRead = FormationSlotRead::NoSpot", station)


if __name__ == "__main__":
    unittest.main()
