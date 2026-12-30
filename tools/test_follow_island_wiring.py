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
POLICY = (ROOT / "ai/playerbot/policy/move/OwnerTrailPolicy.h").read_text()
GROUND = (ROOT / "forever/src/host/TbGroundFollowWalk.h").read_text()
RETRY = (ROOT / "ai/playerbot/RouteReplayPolicy.h").read_text()
LAST_MOVE = (ACTIONS.parent / "values/LastMovementValue.h").read_text()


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
        self.assertIn("FollowRouteClear(ai, bot, line, leader, {}, false, followIsland)", recover)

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
        self.assertRegex(STATION, r"memory.wantWalk = false;\s*"
                                 r"if \(lastMove\.directFollowerSplineId && !bot->movespline->Finalized\(\) &&\s*"
                                 r"bot->movespline->GetId\(\) == lastMove\.directFollowerSplineId\)"
                                 r"\s+return false;")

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
        self.assertIn("DungeonFollowFloorReaches(ai, bot, goal.getVector3(), leader, true)", spot)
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

    def test_unmapped_crossing_keeps_the_live_sample_and_retries_a_floor_only_detour_hold(self):
        with self.subTest("turn after launch"):
            policy = body(POLICY, "bool FollowGroundTrailWalk(")
            trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
            self.assertIn("append(to, live && (!longTail || length <= remaining));", policy)
            self.assertIn("usesLiveStep = liveStep;", trail)
            self.assertRegex(trail, r'if \(init\.Launch\(\) <= 0\)\s*return refuse\("follow-ground-trail-end: launch"\);'
                                    r"\s*if \(usesLiveStep\)\s*"
                                    r"ai::TrailPush\(\*trail, goal\.x, goal\.y, goal\.z, "
                                    r"WorldTimer::getMSTime\(\), false, 0\);")

        with self.subTest("missing floor on a shorter crossing"):
            detour = body(MOVE, "static std::optional<Movement::PointsArray> FollowDetourReplacement(")
            hold = detour[detour.index("ai::FollowDetourHoldNear("):detour.index('"follow-detour-hold"')]
            self.assertLess(detour.index("if (straightClear(points.back()))"), detour.index("ai::FollowDetourHoldNear("))
            self.assertRegex(hold, r"CanTryPlayerGroundTrail\(ai, bot, leader\) && straightClear\(end, false\)\)\s*"
                                   r"ai->GetAiObjectContext\(\)->GetValue<LastMovement&>\(\"last movement\"\)->Get\(\)\s*"
                                   r"\.BlockFollow\(leader->GetGUID\(\), false, WorldTimer::getMSTime\(\)\);")
            self.assertIn("bool checkFloor = true", detour)
            self.assertIn("FollowGroundLineClear(ai, bot, start, end, 0.5f, checkFloor)", detour)
            self.assertIn("return routeClear(line, checkFloor);", detour)
            self.assertIn("FollowRouteClear(ai, bot, line, nullptr, {}, !checkFloor) && (!guard || (*guard)(line))", detour)
            self.assertEqual(detour.count(".BlockFollow("), 1)

    def test_complete_path_allows_trail_after_two_seconds_of_missing_support(self):
        trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        self.assertRegex(trail, r"supportRefused = move\.gapBlocked == leader->GetGUID\(\) &&\s*"
                                r"move\.followRefusal\.SupportRefusalDue\(WorldTimer::getMSTime\(\)\)")
        self.assertRegex(trail, r"if \(!continuing && !supportRefused\)\s*"
                                r"floorReaches = ai::DungeonFollowFloorReaches\(.*\);"
                                r"\s*if \(!continuing && floorReaches\.value_or\(false\)\)\s*"
                                r'return refuse\("follow-ground-trail-end: mesh"\);')
        refusal = body(RETRY, "struct FollowRefusalRetry")
        self.assertIn("now - *unsupportedSinceMs >= kFollowRefusalRetryMs", refusal)
        self.assertIn("kFollowRefusalRetryMs = 2000u", RETRY)
        block = body(LAST_MOVE, "void BlockFollow(")
        self.assertRegex(block, r"if \(unsupportedMs && !followRefusal\.unsupportedSinceMs\)\s*"
                                r"followRefusal\.unsupportedSinceMs = unsupportedMs;")
        land = body(MOVE, "bool MovementAction::LaunchLandWalk(")
        self.assertLess(land.index("lastMove.BlockFollow(leader->GetGUID(), false, WorldTimer::getMSTime())"),
                        land.index('"follow-unsupported-walk"'))
        self.assertGreater(land.index("lastMove.followRefusal.unsupportedSinceMs.reset()"), land.index("init.Launch()"))
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertLess(dispatch.index("lowerFollow ? std::nullopt : std::optional{WorldTimer::getMSTime()}"),
                        dispatch.index('"follow-unsupported-walk"'))
        brake = body(MOVE, "bool ai::BrakePlayerGroundWalk(")
        self.assertLess(brake.index("lowerEnd ? std::nullopt : std::optional{now}"), brake.index('"follow-unsupported-leg"'))
        self.assertIn("followRefusal = {};", body(LAST_MOVE, "void ClearFollowRefusal()"))
        self.assertGreater(trail.index("move.ClearFollowRefusal()"), trail.index("init.Launch()"))

    def test_ground_trail_can_join_before_a_jump_and_stops_at_takeoff(self):
        policy = body(POLICY, "bool FollowGroundTrailWalk(")
        forward = policy.split("float remaining =")[1]
        self.assertRegex(forward, r"if \(i != first && step\(i\).jump\)\s*break;")

    def test_nearest_segment_considers_the_approach_to_a_future_jump(self):
        policy = body(POLICY, "bool FollowGroundTrailWalk(")
        self.assertIn("i = trail.steps.size(); i > (piece ? piece->nextJoin : 0); --i", policy)
        self.assertRegex(policy, r"bool const (\w+) = b\.jump && dot > 0\.0f;[\s\S]*?"
                                 r"if \(!\1 && gap > 0\.001f && !clearLeg\(point, resume, afterJump\)\)")
        self.assertRegex(policy, r"if \(nearestIsJump\)\s*continue;\s*join = point;")

    def test_ground_trail_keeps_its_endpoint_through_the_stop_before_the_next_section(self):
        anchor = body(MOVE, "static ai::GroundStopAnchor<ai::TrailStep>* PlayerGroundStopAnchor(")
        self.assertRegex(anchor, r"if \(move\.followGroundTrailSpline == id \|\|[\s\S]*?\n    \{\n"
                                r"        footing\.anchor = \{\};\n"
                                r"        if \(move\.followGroundTrailSpline == id && bot->movespline->Finalized\(\)\)\n"
                                r"            footing\.anchor\.last = ai::GroundFollowPoint\(bot\);\n"
                                r"        return nullptr;")
        for signature in ("void ai::RememberPlayerGroundWalk(", "bool ai::RestorePlayerGroundWalk("):
            self.assertIn("PlayerGroundStopAnchor(ai)", body(MOVE, signature))
        tick = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        self.assertRegex(tick, r"else if \(\(footing\.anchor\.last \|\| move\.followGroundTrailSpline == id\) &&\s*"
                              r"bot->movespline->Finalized\(\) && footing\.checkedStop != id\)")
        self.assertLess(tick.index("RestorePlayerGroundWalk(ai)"), tick.index("if (!GroundFollowMoving(bot))"))
        trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        self.assertLess(trail.index("ai->StopMoving(!recoverFooting && !perchDrop)"),
                        trail.index("move.followGroundTrailSpline = move."))

    def test_trail_refusal_allows_the_landing_search(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        self.assertRegex(recovery, r"if \(!launchGuard && TryFollowGroundTrail\(leader, floorReaches\)\)\s*return true;")
        self.assertLess(recovery.index("TryFollowGroundTrail("), recovery.index("if (trail)"))
        self.assertIn("(point - from).length() <= range && PathTurnPointOnMesh(bot, point) && walk(point, true)", recovery)

    def test_only_the_join_checks_map_height_when_replaying_the_bridge(self):
        policy = body(POLICY, "bool FollowGroundTrailWalk(")
        self.assertIn("clearLeg(point, resume, afterJump)", policy)
        self.assertIn("clearLeg(to, !unrecorded && (i != first || recordedJoin)", policy)
        trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        self.assertRegex(trail, r"GroundCrossingLineClear\([\s\S]*?\},\s*false, recorded, "
                                r"afterJump \? nullptr : trailSupport, &failure, true, shortJoin\)")
        crossing = body(GROUND, "bool GroundCrossingLineClear(")
        self.assertIn("recorded ? p.z : trailLanding ? mesh.Height(", crossing)
        floor = crossing.index("recorded ? p.z : trailLanding")
        self.assertLess(crossing.index("FindClosedDoorOnSegment("), floor)
        self.assertLess(floor, crossing.index("PointRefused("))

    def test_ground_trail_rejects_a_low_section_endpoint_before_launch(self):
        trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        gate = trail[trail.index("if (ai::FollowGroundTrailWalk("):trail.index("!FollowRouteClear(")]
        self.assertIn('bool const tooLow = ai::FollowFallbackTooLow(start.z, goal.z, points.back().z, true)', gate)
        self.assertRegex(gate, r'if \(perchDrop\)[\s\S]*?else if \(tooLow\)\s*'
                               r'return refuse\("follow-ground-trail-end: height"\)')
        self.assertIn('return refuse("follow-ground-trail-end: height")', gate)
        self.assertLess(trail.index("FollowFallbackTooLow("), trail.index("init.Launch()"))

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
        self.assertIn("kFollowGroundTrailPieceYd = 7.0f", POLICY)
        self.assertIn("remaining = kFollowGroundTrailPieceYd", policy)
        self.assertIn("remaining / length", policy)
        trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        for check in ("FollowGroundTrailWalk(", "dungeonFollowHoldBeforePacks", "ClipBeforePack(", "if (hold.hold ||"):
            self.assertLess(trail.index(check), trail.index("init.Launch()"))
        self.assertRegex(trail, r"if \(sPlayerbotAIConfig\.dungeonFollowHoldBeforePacks\)\s*"
                                r"TravelPath\(.*\)\.ClipBeforePack\(ai, bot, false, hold, true\);")

    def test_low_landing_candidates_reuse_the_failed_floor_check(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        self.assertRegex(recovery, r"if \(!floorReaches\)\s*floorReaches = ai::DungeonFollowFloorReaches\(ai, bot, from,")
        self.assertIn("TryFollowGroundTrail(leader, floorReaches)", recovery)
        safe = recovery[recovery.index("auto const safe ="):recovery.index("auto const rimPath =")]
        self.assertRegex(safe, r"FollowFallbackTooLow\(from.z, goal.z, end.z,[\s\S]+?&&\s*!connectedFromStart\(\)")
        self.assertIn("rim.empty() ? points.size() != 2 || !safe(points.back(), blocked) : points != rim", recovery)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("!followLanding && FollowFallbackDrops(ai, bot, dropCheckLeader, pointPath.back().z)", dispatch)

    def test_formation_walk_checks_the_final_drop_like_follow(self):
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("bool const recordedRunFollow = exactRoute && leadTrackPath;", dispatch)
        self.assertIn("bool const checkGroundFollow = !swimLeg && !recordedRunFollow;", dispatch)
        self.assertIn("following = checkGroundFollow && followTarget ? ai::GroundFollowLeader(ai, bot, followTarget)",
                      dispatch)
        self.assertRegex(dispatch, r'dropCheckLeader = checkGroundFollow && \(getName\(\) == "follow" \|\| '
                                   r'getName\(\) == "formation station"\) \?\s*'
                                   r'\(followTarget \? following : ai::GroundFollowLeader\(ai, bot\)\) : nullptr;')
        follow = body(FOLLOW, "bool FollowAction::FollowHoldingBeforePacks(")
        self.assertRegex(follow, r'MoveTo2\(destination,.*"move_follow",\s*nullptr, false, false, followTarget\)')
        station = body(FOLLOW, "bool FormationStationAction::Execute(")
        self.assertRegex(station, r'swim \? \*swim : MoveTo\(memory\.slotMap,.*\n'
                                  r'\s*true, false, false, false, "move_follow"\)')
        move_to = body(MOVE, "bool MovementAction::MoveTo(uint32 mapId")
        self.assertIn("castCancelSite, nullptr, supportWalkRouteGuard, keepWalkStart);", move_to)
        move = body(MOVE, "bool MovementAction::MoveTo2(")
        self.assertIn("bool const exactPath = exactRoute && exactRoute->size() >= 2;", move)
        self.assertRegex(move, r"DispatchMovement\(movePath, endPos, generatePath, masterWalking, exactPath,.*"
                               r"\s*travelDispatch, walkStartRestored, clouds, leadTrackPath, .*?, swimLeg,")
        defaults = (ACTIONS / "MovementActions.h").read_text()
        self.assertIn("bool fixedSpline = false, bool swimLeg = false,", defaults)
        self.assertIn("bool recordedRunFollow = false", defaults)
        actions = (ACTIONS / "FollowActions.h").read_text()
        self.assertIn('std::string name = "follow") : MovementAction(ai, name)', actions)
        self.assertIn('FormationStationAction(PlayerbotAI* ai) : MovementAction(ai, "formation station")', actions)
        endpoint = dispatch.index("FollowFallbackDrops(ai, bot, dropCheckLeader, pointPath.back().z)")
        self.assertLess(endpoint, dispatch.index("if (lowerFollow ||"))
        self.assertLess(endpoint, dispatch.rindex("init.Launch()"))

    def test_single_point_drop_refusal_enables_pack_hold_recovery(self):
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        point = dispatch[dispatch.index("if (FollowFallbackDrops(ai, bot, dropCheckLeader, checkedZ))"):]
        point = point[:point.index("if (CloudWalkVerdict(")]
        self.assertRegex(point, r"checkedZ\)\)\s*\{\s*dispatchMove\.moveFailReason = MOVE_FAIL_NO_LAND_PATH;\s*"
                                r"dispatchMove\.BlockFollow\(dropCheckLeader->GetGUID\(\)\);\s*return false;")
        hold = body(FOLLOW, "bool FollowAction::FollowHoldingBeforePacks(")
        self.assertLess(hold.index("MoveTo2("), hold.index("RecoverPlayerFollow(followTarget,"))
        recover = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertLess(recover.index("moveFailReason == MOVE_FAIL_NO_LAND_PATH"), recover.index("TryFollowGroundTrail("))

    def test_ledge_refuses_low_candidates_before_choosing_a_landing(self):
        ledge = body(MOVE, "bool MovementAction::StepDownOffLedge(")
        safety = ledge[ledge.index("auto const landingSafe ="):ledge.index("auto const clearLine =")]
        self.assertIn("FollowLedgeLandingTooLow(trail,", safety)
        self.assertIn("CanTryPlayerGroundTrail(ai, bot, playerLeader)", safety)
        self.assertIn("UseLedgeStepDown(true, incomplete,", ledge)
        self.assertIn("followSideStep = incomplete &&", ledge)
        search = ledge[ledge.index("SelectLedgeRecovery("):ledge.index("if (!choice.valid)")]
        for selector in ("SelectLedgeStepDownPoint", "SelectMeshSideStep"):
            self.assertIn(f"{selector}(from, goal, groundAt, landingSafe,", search)
        self.assertNotIn("FollowFallbackDrops(", ledge[ledge.index("if (!choice.valid)"):])

    def test_recorded_drop_is_recognized_during_landing_selection(self):
        ledge = body(MOVE, "bool MovementAction::StepDownOffLedge(")
        self.assertIn("FollowLedgeLandingTooLow(trail,", ledge)
        self.assertLess(ledge.index("FollowLedgeLandingTooLow(trail,"), ledge.index("SelectLedgeRecovery("))
        self.assertIn("!OwnerTrailFollowsDrop(*trail, from, landing)", body(POLICY, "bool FollowLedgeLandingTooLow("))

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
        self.assertLess(off_mesh.index("TryFollowGroundTrail(leader, floorReaches)"), off_mesh.index("PathTurnPointOnMesh("))
        recovery = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertLess(recovery.index("TryFollowGroundTrail(leader, floorReaches)"),
                        recovery.index("TryFollowFromOffMesh("))
        for signature, launch_call in (("bool ai::BrakePlayerGroundWalk(", "BrakeGroundFollow("),
                                       ("bool MovementAction::DispatchMovement(", "init.Launch()")):
            walk = body(MOVE, signature)
            self.assertLess(walk.index("FollowFallbackDrops("), walk.rindex(launch_call))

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

    def test_stalled_probe_stamps_the_clock_before_trying_the_trail(self):
        recovery = body(MOVE, "MovementAction::TryFollowFromOffMesh(")
        due = recovery.index("movement.followIslandStep.Due(")
        trail = recovery.index("TryFollowGroundTrail(")
        self.assertRegex(recovery[due:trail], r"leaderKey\)\)\s*return (?:false|std::nullopt);\s*"
                                             r"movement\.followIslandStep\.Probed\(now, ai::LedgeProbeResult::NotStuck\);")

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

    def test_low_formation_places_are_checked_before_direct_follow(self):
        spot = body(REACH, "ai::FormationSlotRead ai::PlayerDungeonFormationSpot(")
        self.assertIn("goal.distance(player) <= 0.1f", spot)
        self.assertNotIn("FormationStationSameFloor(", spot)
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        self.assertIn("!ai::FormationStationSameFloor(leader->GetPositionZ(), spot.z)", follow)
        self.assertLess(follow.index("PlayerDungeonFormationSpot("), follow.index("->MoveFollow("))


if __name__ == "__main__":
    unittest.main()
