"""Dungeon followers only step onto floor with a route back to the leader."""
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
FOLLOW = (ACTIONS / "FollowActions.cpp").read_text()
REACH = (ACTIONS / "ReachTargetActions.cpp").read_text()
TRIGGERS = (ACTIONS.parent / "triggers/RangeTriggers.h").read_text()
TARGETS = (ACTIONS.parent / "values/PossibleTargetsValue.cpp").read_text()
TRAVEL = (ROOT / "ai/playerbot/TravelNode.cpp").read_text()
POLICY = (ROOT / "ai/playerbot/policy/move/OwnerTrailPolicy.h").read_text()
RETRY = (ROOT / "ai/playerbot/RouteReplayPolicy.h").read_text()
LAST_MOVE = (ACTIONS.parent / "values/LastMovementValue.h").read_text()


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class FollowIslandWiring(unittest.TestCase):
    def test_cold_trail_scan_bypasses_a_clock_used_by_another_enemy_list(self):
        trail = body(MOVE, "MovementAction::TryFollowGroundTrail(")
        self.assertRegex(trail, r"ClipBeforePack\(\s*ai, bot, false, hold, true,\s*"
                                r"sPlayerbotAIConfig\.dungeonFollowHoldBeforePacks, true\)")
        pack = body(TRAVEL, "void TravelPath::ClipBeforePack(")
        self.assertIn('freshTargets ? "raise route"', pack)
        targets = body(TARGETS, "std::list<ObjectGuid> PossibleTargetsValue::Calculate()")
        self.assertIn('raiseRoute = qualifier == "raise route"', targets)
        self.assertIn("shouldIgnoreValidate = raiseRoute", targets)
        self.assertRegex(targets, r"if \(!raiseRoute && ai->ShouldReuseSpatialScan\(\)\)\s*return LazyGet\(\);"
                                  r"\s*FindPossibleTargets\(bot, targets, rangeCheck\);")

    def test_pack_veto_ends_recovery_even_with_a_landing_beyond_attack_range(self):
        trail = body(MOVE, "MovementAction::TryFollowGroundTrail(")
        self.assertIn("hold.hold || !FollowRouteClear(ai, bot, points, nullptr, {}, &hold.hold)", trail)
        self.assertIn("return hold.hold ? std::optional{false} : std::nullopt;", trail)
        self.assertRegex(trail, r"if \(ai::WalkWakesIdlePack\(bot, walk, packs\)\)\s*return false;")
        self.assertRegex(trail, r"FollowFallbackTooLow\([^\n]+\)\)\s*return std::nullopt;")
        route = body(MOVE, "static bool FollowRouteClear(")
        self.assertIn("wakesPack = groundTrailPackVeto ? *groundTrailPackVeto : packVeto", route)
        self.assertIn("wakesPack = ai::HealSightWalkWakes(ai, bot, spot, &line)", route)
        for signature, fallback in (("MovementAction::TryFollowFromOffMesh(", "PathTurnPointOnMesh("),
                                    ("MovementAction::RecoverPlayerFollow(", "auto savedGuard =")):
            recovery = body(MOVE, signature)
            before_fallback = recovery[:recovery.index(fallback)]
            self.assertRegex(before_fallback, r"if \(auto const trail = (?:launchGuard \? std::nullopt : )?"
                                              r"TryFollowGroundTrail\([^\n]+\)\)"
                                              r"\s*return trail;")
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertRegex(follow, r"\? TryFollowFromOffMesh\(followTarget\) : std::nullopt\)\s*return \*step;")
        stalled = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        self.assertIn("recovered || StepDownOffLedge(followTarget)", stalled)
        self.assertIn("moved = recovered.value_or(true);", stalled)

    def test_low_landing_candidates_reuse_the_failed_floor_check(self):
        off_mesh = body(MOVE, "MovementAction::TryFollowFromOffMesh(")
        self.assertIn("std::optional<bool> localFloor;", off_mesh)
        self.assertLess(off_mesh.index("std::optional<bool> localFloor;"), off_mesh.index("auto const walk"))
        self.assertIn("checkLanding ? recoveryFloor : nullptr)", off_mesh)
        self.assertIn("DungeonFollowFloorReaches(bot, from, goal.getVector3(), recoveryFloor)", off_mesh)
        self.assertIn("(botLed ? 24u : 23u) - (!stalled && !unsupportedStart)", off_mesh)
        move = body(MOVE, "bool MovementAction::MoveTo2(")
        self.assertIn("followTarget, allowShortDetour, recoveryFloor)", move)
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("FollowFallbackDrops(ai, bot, dropCheckLeader, pointPath.back().z, recoveryFloor)", dispatch)
        low = body(MOVE, "static bool FollowFallbackDrops(")
        self.assertIn("WorldPosition(leader).getVector3(), floor)", low)
        floor = body(MOVE, "bool ai::DungeonFollowFloorReaches(")
        self.assertRegex(floor, r"if \(recoveryFloor && recoveryFloor->has_value\(\)\)\s*return \*\*recoveryFloor;")
        self.assertLess(floor.index("return **recoveryFloor;"), floor.index("path.CalculatePath("))
        self.assertIn("*recoveryFloor = reaches", floor)

    def test_complete_path_allows_trail_after_two_seconds_of_missing_support(self):
        trail = body(MOVE, "MovementAction::TryFollowGroundTrail(")
        self.assertRegex(trail, r"supportRefused = move\.gapBlocked == leader->GetGUID\(\) &&\s*"
                                r"move\.followRefusal\.SupportRefusalDue\(WorldTimer::getMSTime\(\)\)")
        self.assertRegex(trail, r"if \(!supportRefused && ai::DungeonFollowFloorReaches\(.*\)\)\s*return std::nullopt;")
        refusal = body(RETRY, "struct FollowRefusalRetry")
        self.assertIn("now - *unsupportedSinceMs >= kFollowRefusalRetryMs", refusal)
        self.assertIn("kFollowRefusalRetryMs = 2000u", RETRY)
        block = body(LAST_MOVE, "void BlockFollow(")
        self.assertRegex(block, r"if \(unsupportedMs && !followRefusal\.unsupportedSinceMs\)\s*"
                                r"followRefusal\.unsupportedSinceMs = unsupportedMs;")
        land = body(MOVE, "bool MovementAction::LaunchLandWalk(")
        self.assertLess(land.index("lastMove.BlockFollow(playerFollow->GetGUID(), WorldTimer::getMSTime())"),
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
        reverse, forward = policy.split("float remaining =")
        self.assertNotIn("&& !step(i).jump", reverse)
        self.assertIn("b.jump ? a : between(", reverse)
        self.assertRegex(forward, r"if \(i != first && step\(i\).jump\)\s*break;")

    def test_ground_trail_rejects_a_low_section_endpoint_before_launch(self):
        trail = body(MOVE, "MovementAction::TryFollowGroundTrail(")
        gate = trail[trail.index("if (!ai::FollowGroundTrailWalk("):trail.index("PackHoldResult hold;")]
        self.assertRegex(gate, r"\|\|\s*ai::FollowFallbackTooLow\(start\.z, goal\.z, points\.back\(\)\.z, true\)\)"
                               r"\s*return std::nullopt;")
        self.assertLess(trail.index("FollowFallbackTooLow("), trail.index("init.Launch()"))

    def test_door_closing_during_ground_trail_reaches_live_stop(self):
        trail = body(MOVE, "MovementAction::TryFollowGroundTrail(")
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
        trail = body(MOVE, "MovementAction::TryFollowGroundTrail(")
        for check in ("FollowGroundTrailWalk(", "dungeonFollowHoldBeforePacks", "ClipBeforePack(", "if (hold.hold ||"):
            self.assertLess(trail.index(check), trail.index("init.Launch()"))

    def test_trail_reads_packs_outside_attack_range_even_without_the_hold_margin(self):
        trail = body(MOVE, "MovementAction::TryFollowGroundTrail(")
        self.assertRegex(trail, r"PackHoldResult hold;\s*TravelPath\(start.fromPointsArray\(points\)\)\.ClipBeforePack\("
                                r"ai, bot, false, hold, true,\s*sPlayerbotAIConfig\.dungeonFollowHoldBeforePacks, true\);")
        pack = body(TRAVEL, "void TravelPath::ClipBeforePack(")
        self.assertRegex(pack, r'if \(alongRoute\)\s*nearby = .*"possible targets no los"[^;]+\+ ":1"\);')
        self.assertIn("extraMargin ? kDungeonFollowHoldMarginYd : 0.0f", pack)
        targets = body(TARGETS, "std::list<ObjectGuid> PossibleTargetsValue::Calculate()")
        self.assertIn('shouldIgnoreValidate = Qualified::getMultiQualifierInt(qualifier, 1, ":")', targets)
        self.assertIn("shouldIgnoreValidate || AcceptUnit(unit)", targets)

    def test_formation_walk_checks_the_final_drop_like_follow(self):
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertRegex(dispatch, r'dropCheckLeader = !swimLeg && \(getName\(\) == "follow" \|\| '
                                   r'getName\(\) == "formation station"\) \?\s*'
                                   r'\(followTarget \? following : ai::GroundFollowLeader\(ai, bot\)\) : nullptr;')
        endpoint = dispatch.index("FollowFallbackDrops(ai, bot, dropCheckLeader, pointPath.back().z, recoveryFloor)")
        self.assertLess(endpoint, dispatch.index("if (lowerFollow ||"))
        self.assertLess(endpoint, dispatch.rindex("init.Launch()"))

    def test_single_point_drop_refusal_enables_pack_hold_recovery(self):
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        point = dispatch[dispatch.index("if (FollowFallbackDrops(ai, bot, dropCheckLeader, checkedZ, recoveryFloor))"):]
        point = point[:point.index("if (CloudWalkVerdict(")]
        self.assertRegex(point, r"checkedZ, recoveryFloor\)\)\s*\{\s*"
                                r"dispatchMove\.moveFailReason = MOVE_FAIL_NO_LAND_PATH;\s*"
                                r"dispatchMove\.BlockFollow\(dropCheckLeader->GetGUID\(\)\);\s*return false;")
        hold = body(FOLLOW, "bool FollowAction::FollowHoldingBeforePacks(")
        self.assertLess(hold.index("MoveTo2("), hold.index("RecoverPlayerFollow(followTarget)"))
        recover = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertLess(recover.index("moveFailReason == MOVE_FAIL_NO_LAND_PATH"), recover.index("TryFollowGroundTrail("))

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
        trail = body(MOVE, "MovementAction::TryFollowGroundTrail(")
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
        off_mesh = body(MOVE, "MovementAction::TryFollowFromOffMesh(")
        self.assertLess(off_mesh.index("TryFollowGroundTrail(leader,"), off_mesh.index("PathTurnPointOnMesh("))
        recovery = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertLess(recovery.index("TryFollowGroundTrail(leader,"), recovery.index("TryFollowFromOffMesh("))
        for signature, launch_call in (("bool ai::BrakePlayerGroundWalk(", "BrakeGroundFollow("),
                                       ("bool MovementAction::DispatchMovement(", "init.Launch()")):
            walk = body(MOVE, signature)
            self.assertLess(walk.index("FollowFallbackDrops("), walk.rindex(launch_call))

    def test_landing_path_is_checked_at_the_spline_end(self):
        recovery = body(MOVE, "MovementAction::TryFollowFromOffMesh(")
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
        recovery = body(MOVE, "MovementAction::TryFollowFromOffMesh(")
        for check in ("IsNonRaidDungeon()", "isRaidGroup()", "BotLedRunLead(bot)", "followIslandStep.Due",
                      "GroundDropLine", "FollowGroundLineClear", "PathCrossesExit", "WalkWakesIdlePack",
                      "TryFollowIslandLanding", '"follow-island-step"', '"follow-island-no-floor"'):
            self.assertIn(check, recovery)
        self.assertNotIn("Teleport", recovery)
        refused = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        stalled = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        self.assertIn("TryFollowFromOffMesh(leader, true, &recoveryFloor)", refused)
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
