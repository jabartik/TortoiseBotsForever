"""Dungeon followers only step onto floor with a route back to the leader."""
from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
FOLLOW = (ACTIONS / "FollowActions.cpp").read_text()
REACH = (ACTIONS / "ReachTargetActions.cpp").read_text()
TRIGGERS = (ACTIONS.parent / "triggers/RangeTriggers.h").read_text()
STATION = TRIGGERS[TRIGGERS.index("class FormationStationTrigger"):]


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class FollowIslandWiring(unittest.TestCase):
    def test_stalled_landing_can_check_a_hop_over_a_low_rim(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        self.assertIn("FollowIslandRimClear(", recovery)
        self.assertIn("stalled && blocked && rimPath(landing, rim)", recovery)
        self.assertIn("&& clearLeg(a, b, true)", recovery)
        self.assertIn("points != rim", recovery)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertLess(dispatch.index("launchGuard && !launchGuard(pointPath)"),
                        dispatch.index("init.MovebyPath(pointPath)"))

    def test_only_player_island_recovery_uses_the_relaxed_drop_checks(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        self.assertIn("GroundDropLine(bot, leader, end, stalled)", recovery)
        self.assertIn("followIsland = stalled;", recovery)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("GroundDropLine(bot, dropTarget, pointPath.back(), followIsland)", dispatch)
        recover = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertIn("FollowRouteClear(ai, bot, line, leader, {}, followIsland)", recover)

    def test_ordinary_drop_keeps_both_path_to_landing_checks(self):
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("bool const reaches = followIsland ||", dispatch)
        calls = re.findall(r"GroundDropRoute\(bot, dropTarget, (?:line|pointPath), ([^)]+)\)", dispatch)
        self.assertEqual(calls, ["followIsland, followIsland"] * 2)

    def test_disconnected_partial_station_walk_arms_recovery_before_the_standing_hold(self):
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        refused = station[station.index("if (!moved && checkedLanding"):]
        self.assertLess(refused.index("if (!floorReaches)"), refused.index("MOVE_FAIL_DISCONNECTED_LANDING"))
        self.assertLess(refused.index("MOVE_FAIL_DISCONNECTED_LANDING"), refused.index("RecoverPlayerFollow(leader)"))
        self.assertIn("lastMove.BlockFollow(floorLeader->GetGUID(), true)", refused)
        recovery = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertIn("movement.gapBlocked == leader->GetGUID()", recovery)
        self.assertIn("TryFollowFromOffMesh(leader, true)", recovery)
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertLess(execute.index("GroundFollowRetryDue("), execute.index("if (stationStop)"))

    def test_owner_proximity_keeps_a_matching_floor_refusal(self):
        owner = body((ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text(), "void PlayerbotAI::UpdateOwnerSteps()")
        identity = owner[owner.index("if (ownerSteps.ownerKey !="):owner.index("if (owner->GetTransport())")]
        self.assertIn("move.ClearFollowRefusal();", identity)
        nearby = owner[owner.index('gap <= GetRange("follow")'):owner.index("if (recordSteps)")]
        self.assertRegex(nearby, r"if \(!move.gapFloorBlocked \|\| move.gapBlocked != owner->GetGUID\(\)\)"
                                 r"\s+move.ClearFollowRefusal\(\);")

    def test_bot_led_runs_keep_their_station_search_and_ledge_recovery(self):
        for source, signature, target in (
            (MOVE, "bool MovementAction::TryFollowFromOffMesh(", "target"),
            (REACH, "Player* ai::DungeonFormationLeader(", "followed"),
        ):
            with self.subTest(signature=signature):
                scope = body(source, signature)
                self.assertNotIn("botLed", scope)
                self.assertNotIn("RunFormationStationApplies(", scope)
                self.assertIn(f"leader = {'ai::' if source == MOVE else ''}GroundFollowLeader(ai, bot, {target});", scope)
        checked = STATION[STATION.index("auto const read = FormationStationCheckedSlot("):
                          STATION.index("bool const allowed = onFloor(")]
        self.assertNotIn("onFloor(", checked)

    def test_intermediate_floor_crossing_does_not_need_a_mesh_landing(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        self.assertIn("walk({end.x, end.y, floor}, false)", recovery)
        guard = recovery[recovery.index("launchGuard ="):recovery.index("bool const moved = MoveTo2(")]
        self.assertIn("(needsMesh || checkLanding) && PathTurnPointOnMesh(bot, meshEnd)", guard)
        self.assertIn("return (!needsMesh || onMesh) &&", guard)
        self.assertRegex(guard, r"if \(onMesh && checkLanding\)[\s\S]*DungeonFollowFloorReaches\(")

    def test_missing_station_route_checks_feet_without_refusing_slot(self):
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertIn("checkFloor(WorldPosition(bot).getVector3(), true);", station)
        self.assertIn("atFeet ? point : memory.floorSlot, point", station)

    def test_missing_station_route_spends_an_attempt_before_yielding(self):
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertRegex(station, r"if \(noRoute \|\| [^\n]+\)\s+FormationStationAimed\(")
        self.assertRegex(station, r"if \(!noRoute\)\s*\{[^}]+memory.walking = memory.settled = false;")

    def test_finalized_native_follow_cannot_interrupt_landing(self):
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        start = dispatch.index("if (fixedSpline || approachingDoor || groundLeader)")
        checked = dispatch[start:dispatch.rindex("init.Launch()")]
        self.assertRegex(checked, r"if \(followLanding && groundLeader\)\s+mm\.Clear\(\);")
        self.assertIn("else if (groundLeader)\n            ai->StopMoving();", checked)

    def test_formation_trigger_yields_to_the_matching_direct_spline(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        self.assertIn("movement.directFollowerSplineId = bot->movespline->GetId();", recovery)
        self.assertRegex(STATION, r"if \(!bot->movespline->Finalized\(\) && "
                                 r"bot->movespline->GetId\(\) == lastMove\.directFollowerSplineId\)"
                                 r"\s+return false;\s+FormationStationMemory& memory")

    def test_onward_floor_proof_checks_magma_from_the_proposed_start(self):
        floor = body(MOVE, "bool ai::DungeonFollowFloorReaches(")
        self.assertIn("route.insert(route.begin(), WorldPosition(bot->GetMapId(), from.x, from.y, from.z))", floor)
        self.assertRegex(floor, r"TravelPath walk\(route\);[\s\S]*!RouteEntersMagma\(bot, route\.front\(\), walk, magmaAt\)")

    def test_cached_no_spot_returns_before_the_back_search(self):
        checked = STATION[STATION.index("auto const read = FormationStationCheckedSlot("):
                          STATION.index("bool const allowed = onFloor(")]
        self.assertNotIn("return FormationSlotRead::NoSpot;", checked)
        self.assertIn("return read;", checked)
        self.assertNotIn("DungeonFormationTrailSpot(", STATION)

    def test_settling_on_a_shelf_requires_a_paced_walk_from_the_bots_feet(self):
        tick = STATION[STATION.index("FormationStationTick(memory,"):].split("}, apartYd);", 1)[0]
        self.assertIn("FormationStationDistance(botX, botY, spot.x, spot.y) <= kFormationStationEnterYd", tick)
        self.assertIn("floorChecks.Reaches(feet, feet, nowMs", tick)
        self.assertIn("DungeonFollowFloorReaches(ai, bot, {botX, botY, botZ}, floorLeader, true)", tick)
        self.assertIn("return reaches ? FormationSlotRead::NoSpot : FormationSlotRead::Waiting;", tick)
        self.assertIn("LeaderFloorStraightYd(memory.floorChecks.feet->end, {botX, botY, botZ}) <= 0.1f", STATION)

    def test_definite_feet_refusal_arms_player_recovery(self):
        tick = STATION[STATION.index("FormationStationTick(memory,"):].split("}, apartYd);", 1)[0]
        self.assertIn("bool const proveAtFeet = floorLeader", STATION)
        self.assertRegex(tick, r"if \(reaches == false\)\s+"
                               r"lastMove.BlockFollow\(floorLeader->GetGUID\(\), true\);")
        self.assertIn("}, true);", tick)

    def test_slot_refusals_clear_after_recovery_or_a_floor_change(self):
        off_mesh = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        self.assertIn("movement.formationStation.ResetFloorChecks();", off_mesh[off_mesh.index("if (!moved ||"):])
        current = STATION[STATION.index("FormationStationLeader const floorGuide"):
                          STATION.index("bool const checkCurrent")]
        self.assertIn("std::fabs(botZ - memory.floorChecks.fromZ)", current)
        self.assertIn("memory.ResetFloorChecks();", current)

    def test_a_matching_endpoint_cannot_make_a_long_return_valid(self):
        spot = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFormationSpot(")
        self.assertIn("DungeonFollowFloorReaches(ai, bot, goal.getVector3(), leader, true, nearbyHeight)", spot)
        floor = body(MOVE, "bool ai::DungeonFollowFloorReaches(")
        self.assertIn("!FormationStationReturnShort(", floor)
        self.assertIn("PathLengthCompat(path)", floor)
        self.assertIn("DungeonFollowFloorReaches(ai, bot, end, floorLeader, true)",
                      body(FOLLOW, "bool FormationStationAction::Execute("))

    def test_bent_return_route_crossing_a_closed_gate_is_refused_and_rechecked(self):
        floor = body(MOVE, "bool ai::DungeonFollowFloorReaches(")
        for check in ("fromPointsArray(points)", "PlayerDungeonShutDoorOnWay(", "RouteCrossesShutDoor("):
            self.assertIn(check, floor)
        policy = (ACTIONS.parents[1] / "FormationStationPolicy.h").read_text()
        self.assertIn("next.doorRevision == leader->doorRevision", policy)
        self.assertIn("next.shutDoors == leader->shutDoors", policy)
        direct = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFormationSpot(")
        self.assertIn("doorRevision, RunFormationStationShutDoors(bot)", direct)
        gates = body(REACH, "std::vector<DoorWatch::NearDoor> const* PlayerDungeonGates(")
        self.assertRegex(gates, r"else if \(readState\)\s+for \(auto const& spot : doors.nearby\)")
        self.assertIn("revision && followed", body(REACH, "bool ai::PlayerDungeonHasShutDoor("))

    def test_zero_distance_uses_the_native_near_point_before_follow(self):
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        before = follow[:follow.index("if (target && target->GetMap()")]
        self.assertIn("target ? ai::DungeonFormationLeader(ai, bot, target) : nullptr", before)
        self.assertIn("StandLeashFollowDestination(target, bot, distance, angle, spot.x, spot.y, spot.z)", before)
        self.assertIn("bot->UpdateAllowedPositionZ(spot.x, spot.y, spot.z);", before)
        self.assertIn("PlayerDungeonFormationSpot(ai, bot, target, landing, true)", before)

    def test_landing_path_is_checked_at_the_spline_end(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        guard = recovery[recovery.index("launchGuard ="):recovery.index("bool const moved = MoveTo2(")]
        self.assertIn("DungeonFollowFloorReaches(ai, bot, points.back(), leader)", guard)
        self.assertIn("points != rim", guard)
        complete = body(MOVE, "bool ai::DungeonFollowFloorReaches(")
        for check in ("ExcludeSteepSlopes", "!= PATHFIND_NORMAL", "points.front()", "points.back()"):
            self.assertIn(check, complete)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("if (groundLeader && !followLanding)\n            ai::RestorePlayerGroundWalk(ai);", dispatch)
        self.assertLess(dispatch.index("launchGuard && !launchGuard(pointPath)"), dispatch.rindex("init.Launch()"))

    def test_return_checks_real_start_height_before_using_the_path(self):
        proof = body(MOVE, "bool ai::DungeonFollowFloorReaches(")
        self.assertIn("auto start = from;", proof)
        self.assertLess(proof.index("!PathTurnPointOnMesh(bot, start)"), proof.index("path.CalculatePath("))

    def test_launch_check_has_its_own_clock_and_only_a_refusal_reroutes(self):
        spot = body(REACH, " ai::PlayerDungeonFormationSpot(")
        self.assertIn("atLanding ? movement.followLandingReturn : movement.followReturn", spot)
        self.assertIn("FormationSlotRead::Waiting", spot)
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        self.assertIn("PlayerDungeonFormationSpot(ai, bot, target, landing, true)", follow)
        self.assertIn("read == ai::FormationSlotRead::Replaced && walk(WorldPosition(leader), leader)", follow)

    def test_island_probe_is_paced_and_only_used_in_recovery(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        for check in ("IsNonRaidDungeon()", "isRaidGroup()", "GroundFollowLeader(ai, bot, target)", "followIslandStep.Due",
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
        self.assertIn("DungeonFollowFloorReaches(ai, bot, end, floorLeader, true)", station)
        self.assertLess(station.index("memory.floorChecks.Reaches("), station.index("MoveTo(memory.slotMap"))
        self.assertIn('"station-floor-refused"', station)

    def test_refused_station_tries_existing_spots(self):
        station = TRIGGERS[TRIGGERS.index("class FormationStationTrigger"):]
        self.assertIn("memory.floorChecks.Refused(", station)
        self.assertLess(station.index("FormationStationSafeSlot("), station.index("FormationStationBackSpot("))

    def test_nearby_height_difference_is_checked_before_direct_formation_follow(self):
        spot = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFormationSpot(")
        self.assertIn("FormationFollowNeedsFloorProof(", spot)
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        self.assertIn("!ai::FormationStationSameFloor(leader->GetPositionZ(), spot.z)", follow)
        self.assertLess(follow.index("PlayerDungeonFormationSpot("), follow.index("->MoveFollow("))


if __name__ == "__main__":
    unittest.main()
