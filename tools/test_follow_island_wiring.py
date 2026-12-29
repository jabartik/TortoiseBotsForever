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
GROUND = (ROOT / "forever/src/host/TbGroundFollowWalk.h").read_text()
RETRY = (ROOT / "ai/playerbot/RouteReplayPolicy.h").read_text()
LAST_MOVE = (ACTIONS.parent / "values/LastMovementValue.h").read_text()


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class FollowIslandWiring(unittest.TestCase):
    def test_unmapped_crossing_keeps_the_live_sample_and_retries_a_floor_only_detour_hold(self):
        with self.subTest("turn after launch"):
            policy = body(POLICY, "bool FollowGroundTrailWalk(")
            trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
            self.assertIn("append(to, i == trail.steps.size());", policy)
            self.assertIn("usesLiveStep = liveStep;", trail)
            self.assertRegex(trail, r"if \(init\.Launch\(\) <= 0\)\s*return false;\s*if \(usesLiveStep\)\s*"
                                    r"ai::TrailPush\(\*trail, goal\.x, goal\.y, goal\.z, "
                                    r"WorldTimer::getMSTime\(\), false, 0\);")

        with self.subTest("missing floor on a shorter crossing"):
            detour = body(MOVE, "static std::optional<Movement::PointsArray> FollowDetourReplacement(")
            hold = detour[detour.index("if (ai::FollowDetourHoldNear("):detour.index('"follow-detour-hold"')]
            self.assertLess(detour.index("if (straightClear(points.back()))"), detour.index("if (ai::FollowDetourHoldNear("))
            self.assertRegex(hold, r"CanTryPlayerGroundTrail\(ai, bot, leader\) && straightClear\(end, false\)\)\s*"
                                   r"ai->GetAiObjectContext\(\)->GetValue<LastMovement&>\(\"last movement\"\)->Get\(\)\s*"
                                   r"\.BlockFollow\(leader->GetGUID\(\), WorldTimer::getMSTime\(\)\);")
            self.assertIn("bool checkFloor = true", detour)
            self.assertIn("FollowGroundLineClear(ai, bot, start, end, 0.5f, checkFloor)", detour)
            self.assertIn("return routeClear(line, checkFloor);", detour)
            self.assertIn("FollowRouteClear(ai, bot, line, nullptr, {}, !checkFloor) && (!guard || (*guard)(line))", detour)
            self.assertEqual(detour.count(".BlockFollow("), 1)

    def test_complete_path_allows_trail_after_two_seconds_of_missing_support(self):
        trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        self.assertRegex(trail, r"supportRefused = move\.gapBlocked == leader->GetGUID\(\) &&\s*"
                                r"move\.followRefusal\.SupportRefusalDue\(WorldTimer::getMSTime\(\)\)")
        self.assertRegex(trail, r"if \(!supportRefused\)\s*floorReaches = ai::DungeonFollowFloorReaches\(.*\);"
                                r"\s*if \(floorReaches\.value_or\(false\)\)\s*return false;")
        refusal = body(RETRY, "struct FollowRefusalRetry")
        self.assertIn("now - *unsupportedSinceMs >= kFollowRefusalRetryMs", refusal)
        self.assertIn("kFollowRefusalRetryMs = 2000u", RETRY)
        block = body(LAST_MOVE, "void BlockFollow(")
        self.assertRegex(block, r"if \(unsupportedMs && !followRefusal\.unsupportedSinceMs\)\s*"
                                r"followRefusal\.unsupportedSinceMs = unsupportedMs;")
        land = body(MOVE, "bool MovementAction::LaunchLandWalk(")
        self.assertLess(land.index("lastMove.BlockFollow(leader->GetGUID(), WorldTimer::getMSTime())"),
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
        self.assertIn("i = trail.steps.size(); i > 0; --i", policy)
        self.assertRegex(policy, r"bool const (\w+) = b\.jump && dot > 0\.0f;\s*"
                                 r"if \(gap >= nearest \|\| gap > kOwnerGapHopYd \|\| "
                                 r"\(!\1 && gap > 0\.001f && !clear\(from, point, false\)\)\)")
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
        self.assertLess(trail.index("ai->StopMoving()"), trail.index("move.followGroundTrailSpline ="))

    def test_trail_refusal_allows_the_landing_search(self):
        recovery = body(MOVE, "bool MovementAction::TryFollowFromOffMesh(")
        self.assertRegex(recovery, r"if \(!launchGuard && TryFollowGroundTrail\(leader, floorReaches\)\)\s*return true;")
        self.assertLess(recovery.index("TryFollowGroundTrail("), recovery.index("if (trail)"))
        self.assertIn("(point - from).length() <= range && PathTurnPointOnMesh(bot, point) && walk(point, true)", recovery)

    def test_only_the_join_checks_map_height_when_replaying_the_bridge(self):
        policy = body(POLICY, "bool FollowGroundTrailWalk(")
        self.assertIn("clear(from, point, false)", policy)
        self.assertIn("clear(from, to, i != first)", policy)
        trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        self.assertRegex(trail, r"GroundCrossingLineClear\([\s\S]*?\}, false, recorded\)")
        crossing = body(GROUND, "bool GroundCrossingLineClear(")
        self.assertIn("recorded ? p.z : GroundCrossingFloor(", crossing)
        self.assertLess(crossing.index("FindClosedDoorOnSegment("), crossing.index("recorded ? p.z"))
        self.assertLess(crossing.index("recorded ? p.z"), crossing.index("PointRefused("))

    def test_ground_trail_rejects_a_low_section_endpoint_before_launch(self):
        trail = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        gate = trail[trail.index("if (!ai::FollowGroundTrailWalk("):trail.index("!FollowRouteClear(")]
        self.assertIn("||\n        ai::FollowFallbackTooLow(start.z, goal.z, points.back().z, true) ||", gate)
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
        self.assertRegex(recovery, r"if \(!floorReaches\)\s*floorReaches = ai::DungeonFollowFloorReaches\(bot, from,")
        self.assertIn("TryFollowGroundTrail(leader, floorReaches)", recovery)
        safe = recovery[recovery.index("auto const safe ="):recovery.index("unsigned int searchesLeft")]
        self.assertRegex(safe, r"FollowFallbackTooLow\(from.z, goal.z, end.z,[\s\S]+?&&\s*!connectedFromStart\(\)")
        self.assertIn("points.size() != 2 || !safe(points.back())", recovery)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("!followLanding && FollowFallbackDrops(ai, bot, dropCheckLeader, pointPath.back().z)", dispatch)

    def test_formation_walk_checks_the_final_drop_like_follow(self):
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertRegex(dispatch, r'dropCheckLeader = !swimLeg && \(getName\(\) == "follow" \|\| '
                                   r'getName\(\) == "formation station"\) \?\s*'
                                   r'\(followTarget \? following : ai::GroundFollowLeader\(ai, bot\)\) : nullptr;')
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
        self.assertLess(hold.index("MoveTo2("), hold.index("RecoverPlayerFollow(followTarget)"))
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
