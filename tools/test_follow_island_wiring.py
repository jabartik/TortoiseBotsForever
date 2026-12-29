"""Dungeon followers only step onto floor with a route back to the leader."""
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
FOLLOW = (ACTIONS / "FollowActions.cpp").read_text()
REACH = (ACTIONS / "ReachTargetActions.cpp").read_text()
TRIGGERS = (ACTIONS.parent / "triggers/RangeTriggers.h").read_text()
POLICY = (ROOT / "ai/playerbot/policy/move/OwnerTrailPolicy.h").read_text()


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class FollowIslandWiring(unittest.TestCase):
    def test_door_closing_during_ground_trail_reaches_live_stop(self):
        trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        self.assertRegex(trail[trail.index("init.Launch()"):],
                         r"move\.playerDungeonDoors\.splineId = bot->movespline->GetId\(\);")
        door_net = body(REACH, "void PlayerDungeonFollowDoorNet(")
        self.assertIn("movement.playerDungeonDoors.splineId != bot->movespline->GetId()", door_net)
        self.assertLess(door_net.index("world.Running(true)"), door_net.index("FirstShutDoorOnRoute("))
        self.assertLess(door_net.index("FirstShutDoorOnRoute("), door_net.index("FollowDoorStop(ai, bot)"))

    def test_each_ground_trail_piece_rechecks_the_pack_hold_margin(self):
        policy = body(POLICY, "bool FollowGroundTrailWalk(")
        self.assertIn("remaining = kOwnerGapHopYd", policy)
        self.assertIn("remaining / length", policy)
        trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        for check in ("FollowGroundTrailWalk(", "dungeonFollowHoldBeforePacks", "ClipBeforePack(", "if (hold.hold ||"):
            self.assertLess(trail.index(check), trail.index("init.Launch()"))

    def test_single_point_drop_refusal_enables_pack_hold_recovery(self):
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        point = dispatch[dispatch.index("if (FollowFallbackDrops(ai, bot, dropCheckLeader, checkedZ))"):]
        point = point[:point.index("if (CloudWalkVerdict(")]
        self.assertRegex(point, r"checkedZ\)\)\s*\{\s*dispatchMove\.moveFailReason = MOVE_FAIL_NO_LAND_PATH;\s*"
                                r"dispatchMove\.BlockFollow\(dropCheckLeader->GetGUID\(\)\);\s*return false;")
        hold = body(FOLLOW, "bool FollowAction::FollowHoldingBeforePacks(")
        self.assertLess(hold.index("MoveTo2("), hold.index("RecoverPlayerFollow(followTarget)"))
        recover = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertLess(recover.index("moveFailReason == MOVE_FAIL_NO_LAND_PATH"), recover.index("if (TryFollowGroundTrail"))

    def test_ledge_refuses_low_candidates_before_choosing_a_landing(self):
        ledge = body(MOVE, "bool MovementAction::StepDownOffLedge(")
        safety = ledge[ledge.index("auto const landingSafe ="):ledge.index("auto const clearLine =")]
        self.assertIn("FollowFallbackTooLow(from.z, goal.z, point.z,", safety)
        self.assertIn("CanTryPlayerGroundTrail(ai, bot, playerLeader)", safety)
        self.assertIn("UseLedgeStepDown(true, incomplete,", ledge)
        self.assertIn("followSideStep = incomplete &&", ledge)
        search = ledge[ledge.index("SelectLedgeRecovery("):ledge.index("if (!choice.valid)")]
        for selector in ("SelectLedgeStepDownPoint", "SelectMeshSideStep"):
            self.assertIn(f"{selector}(from, goal, groundAt, landingSafe,", search)
        self.assertNotIn("FollowFallbackDrops(", ledge[ledge.index("if (!choice.valid)"):])

    def test_player_ground_trail_is_checked_before_launch_and_lower_fallbacks_are_refused(self):
        trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        launch = trail.index("init.Launch()")
        for check in ("FollowWalkTrail(", "DungeonFollowFloorReaches(", "FollowGroundTrailWalk(",
                      "GroundCrossingLineClear(", "IsHazardNearPosition(", "FollowRouteClear(",
                      "CollisionIdlePacksRead(", "WalkWakesIdlePack("):
            self.assertLess(trail.index(check), launch)
        self.assertLess(trail.index("DungeonFollowFloorReaches("), trail.index("FollowGroundTrailWalk("))
        route = body(MOVE, "static bool FollowRouteClear(")
        self.assertLess(route.index("PathCrossesExit("), route.index("RunWalkDoorVetoed("))
        scope = body(MOVE, "static bool CanTryPlayerGroundTrail(")
        for check in ("IsNonRaidDungeon()", "isRaidGroup()", "GetMembersCount() <= 5", "GroundFollowLeader(",
                      "CanJudgeFollowDetour(", "leader->IsInCombat()", "leader->IsMounted()"):
            self.assertIn(check, scope)
        off_mesh = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        self.assertLess(off_mesh.index("TryFollowGroundTrail(leader)"), off_mesh.index("PathTurnPointOnMesh("))
        recovery = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertLess(recovery.index("TryFollowGroundTrail(leader)"), recovery.index("TryFollowFromOffMesh("))
        for signature, launch_call in (("bool ai::BrakePlayerGroundWalk(", "BrakeGroundFollow("),
                                       ("bool MovementAction::DispatchMovement(", "init.Launch()")):
            walk = body(MOVE, signature)
            self.assertLess(walk.index("FollowFallbackDrops("), walk.rindex(launch_call))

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
        self.assertIn("memory.floorChecks.Reaches(", station)
        self.assertIn("checkFloor(points.back())", station)
        self.assertIn("DungeonFollowFloorReaches(bot, end,", station)
        self.assertLess(station.index("memory.floorChecks.Reaches("), station.index("MoveTo(memory.slotMap"))
        self.assertIn('"station-floor-refused"', station)

    def test_refused_station_tries_existing_spots_before_the_trail(self):
        station = TRIGGERS[TRIGGERS.index("class FormationStationTrigger"):]
        self.assertIn("memory.floorChecks.Refused(", station)
        self.assertLess(station.index("FormationStationSafeSlot("), station.index("FormationStationBackSpot("))
        self.assertLess(station.index("FormationStationBackSpot("), station.index("DungeonFormationTrailSpot("))

    def test_nearby_height_difference_is_checked_before_direct_formation_follow(self):
        spot = body(REACH, "bool ai::PlayerDungeonFormationSpot(")
        self.assertIn("FormationFollowNeedsFloorProof(", spot)
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        self.assertLess(follow.index("PlayerDungeonFormationSpot("), follow.index("->MoveFollow("))


if __name__ == "__main__":
    unittest.main()
