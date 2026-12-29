"""Bot-led follow regressions from the Shaper's Terrace entrance."""
import math
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
FOLLOW = (ACTIONS / "FollowActions.cpp").read_text()
MOUNT = (ACTIONS / "CheckMountStateAction.cpp").read_text()
HOST = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
REACH = (ACTIONS / "ReachTargetActions.cpp").read_text()
FLOOR = (ROOT / "ai/playerbot/policy/move/FloorLevelPolicy.h").read_text()
STALL = (ROOT / "ai/playerbot/DungeonFollowStallPolicy.h").read_text()
TRAIL = (ROOT / "ai/playerbot/policy/move/RunFollowTrailPolicy.h").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
MEAL = (ACTIONS / "UseItemAction.h").read_text()
TRACE = (ROOT / "runtime/RunTrace.cpp").read_text()
TRACE_RECORDS = (ROOT / "runtime/RunTraceRecords.h").read_text()
LIQUID = (ROOT / "ai/playerbot/policy/combat/RunnerLiquidPolicy.h").read_text()


def body(source, signature):
    start = source.find(signature)
    if start < 0:
        raise AssertionError(f"Missing {signature}")
    return source[start:source.index("\n}\n", start)]


class RunSlopeFollowTest(unittest.TestCase):
    def test_drop_join_uses_the_same_checked_walk_for_dismount_and_dispatch(self):
        requires_foot = body(MOVE, "bool ai::RunFollowRequiresFoot(")
        self.assertIn("follow->WalkStalledRunFollow(target, true)", requires_foot)
        self.assertRegex(requires_foot, r"if \(ai->RunFollowSplineRunning\(\)\)\s+return true;")
        walk = body(MOVE, "std::optional<bool> MovementAction::WalkStalledRunFollow(")
        self.assertIn("(!probeOnly && bot->IsMounted())", walk)
        self.assertIn("RunFollowDropClear(bot, from, to)", walk)
        accepted_probe = walk.index("if (probeOnly)\n        return true;")
        self.assertLess(walk.index("RunFollowTrailCrossesShutDoor(bot, route)"), accepted_probe)
        self.assertLess(accepted_probe, walk.index("MoveTo2("))
        sight = body(MOVE, "static bool RunFollowDropClear(")
        self.assertIn("FindClosedDoorOnSegment(", sight)
        self.assertIn("sight(1.0f, LINEOFSIGHT_CHECK_GOBJECT) &&", sight)
        self.assertIn("RunFollowJoinSightAllows(sight(1.0f, LINEOFSIGHT_CHECK_VMAP)", sight)
        route = body(TRAIL, "std::vector<ApproachPoint> RunFollowGroundRoute(")
        self.assertIn("!join && clearDrop && trail.botsOnly && !floor(start)", route)
        self.assertIn('"drop-far"', route)
        self.assertIn('"drop-blocked"', route)

    def test_track_prevents_mounting_and_dismounts_a_follower_before_walking(self):
        decide = body(MOUNT, "bool CheckMountStateAction::Decide(")
        self.assertRegex(decide, r"if \(ai::RunFollowRequiresFoot\(ai, bot\)\)\s+return UnMount\(\);")
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertLess(follow.index("RunFollowRequiresFoot(ai, bot, followTarget)"), follow.index("boostFollow"))
        self.assertLess(follow.index("ai->Unmount();"), follow.index("RescueStalledDungeonFollow("))
        requires_foot = body(MOVE, "bool ai::RunFollowRequiresFoot(")
        for check in ("IsNonRaidDungeon()", "BotRunStalledFollowTrail(bot)", "trail->botsOnly",
                      "BotLedRunLead(bot)", "TrackStalled(", "RunFollowFloorSupported("):
            self.assertIn(check, requires_foot)

    def test_only_bot_only_foot_tracks_use_the_wider_same_level_join(self):
        join = body(TRAIL, "inline std::optional<RunFollowJoin> FindRunFollowJoin(")
        self.assertIn("trail.botsOnly", join)
        self.assertIn("kRunFollowJoinHeightYd", join)
        self.assertIn("kRunFollowJoinYd = 6.0f", TRAIL)
        record = body(HOST, "static void NoteStalledFollowTrail(")
        self.assertIn("!PartyHasPlayer(", record)

    def test_foot_recording_handles_update_jitter_and_a_short_rest(self):
        note = TRAIL[TRAIL.index("void NoteFoot("):TRAIL.index("std::optional<ApproachPoint> lastFootPoint;")]
        self.assertIn("RunFollowFootRead::Break", note)
        self.assertIn("RunFollowFootRead::Standing", note)
        self.assertIn("kRunFollowSampleSpacingYd", note)
        link = body(TRAIL, "inline bool RunFollowFootGap(")
        for check in ("kRunFollowFootLinkMs", "kRunFollowFootGapYd", "kRunFollowFootRiseYd"):
            self.assertIn(check, link)

    def test_foot_track_distinguishes_a_short_fall_from_forced_movement(self):
        record = body(HOST, "static void NoteStalledFollowTrail(")
        for check in ("RunFollowFootRead::Break", "RunFollowFootRead::Standing", "IsBeingTeleported()",
                      "UNIT_STATE_JUMPING | UNIT_STATE_CHARGING", "EFFECT_MOTION_TYPE",
                      "movespline->isFalling()", "movespline->Finalized()"):
            self.assertIn(check, record)
        self.assertNotIn("MOVEMENTFLAG_MASK_MOVING", record)
        self.assertRegex(record, r"if \(botsOnly && lead && lead->IsMounted\(\).*\)\s+rec.stalledFollowTrail =")

    def test_only_bot_parties_record_a_seated_lead_as_resting(self):
        record = body(HOST, "static void NoteStalledFollowTrail(")
        on_foot = record.index("if (!forced && ai::GroundFollowOnFoot(")
        grounded = record.index("if (!lead->IsFalling()", on_foot)
        seated = r"if \(splineDone && botsOnly && lead->IsSitState\(\)\)\s+read = ai::RunFollowFootRead::Sitting;"
        self.assertRegex(record[grounded:], seated)
        self.assertLess(record.index("!lead->IsBeingTeleported()"), on_foot)
        self.assertLess(record.index("EFFECT_MOTION_TYPE"), on_foot)

    def test_only_bot_parties_record_shallow_water_on_the_foot_track(self):
        record = body(HOST, "static void NoteStalledFollowTrail(")
        for check in ("botsOnly && lead->GetLiquidStatus()", "RunFollowLiquidAt(*lead,",
                      "GroundFollowOnFoot(lead, liquid == ai::RunFollowLiquid::Shallow)",
                      "stalledFollowTrail.NoteFoot(nowMs, point, botsOnly, read, liquid)"):
            self.assertIn(check, record)
        liquid = (ROOT / "forever/src/host/run/TbRunFollowLiquid.h").read_text()
        for check in ("GetLiquidStatus(player.GetPhaseShift()", "liquid.level", "liquid.depth_level",
                      "::Magma", "::Slime", "::DarkWater", "type->SpellID"):
            self.assertIn(check, liquid)

    def test_foot_route_checks_shallow_water_and_hands_back_to_follow(self):
        walk = body(MOVE, "std::optional<bool> MovementAction::WalkStalledRunFollow(")
        self.assertIn("!ai::GroundFollowOnFoot(bot)", walk)
        self.assertIn("ai::RunFollowLiquidAt(*bot, p) == ai::RunFollowLiquid::Refused", walk)
        self.assertLess(walk.index("RunFollowLiquidAt(", walk.index("auto const safePoint")),
                        walk.index("RunFollowGroundRoute("))
        route = body(TRAIL, "std::vector<ApproachPoint> RunFollowGroundRoute(")
        self.assertIn("if (next.wet)", route)
        self.assertLess(route.index("if (next.wet)"), route.index("floor(next.point)"))
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertLess(follow.index("->Finalized()"), follow.index("SwimStalledRunFollow("))
        self.assertLess(follow.index("SwimStalledRunFollow("), follow.index("RescueStalledDungeonFollow("))

    def test_mount_cast_restarts_the_bots_only_track_clock(self):
        mount = body(MOUNT, "bool CheckMountStateAction::Mount(")
        self.assertLess(mount.index("if (didMount)"), mount.index("RestartRunTrackStall("))
        reset = body(FOLLOW, "void FollowAction::RestartRunTrackStall(")
        self.assertIn("trail->botsOnly", reset)
        self.assertIn("followStallWatch.trackAnchorMs =", reset)

    def test_grounded_slot_keeps_the_leads_level(self):
        samples = ((-5909.2, -988.2, 12.0, 48.8), (-5908.6, -989.2, 12.0, 47.1),
                   (-5905.4, -985.4, 14.85, 49.30), (-5909.09, -982.07, 26.19, 57.25))
        limit = re.search(r"kGroundedFollowMaxDropYd = ([0-9.]+)f", FLOOR)
        self.assertIsNotNone(limit)
        self.assertEqual(float(limit[1]), 3.0)
        for _, _, floor, feet in samples:
            self.assertGreater(feet - floor, float(limit[1]))
        feet = samples[0][3]
        self.assertFalse(feet - (feet - 3.0) > float(limit[1]))
        self.assertTrue(feet - (feet - 3.1) > float(limit[1]))
        protect = body(MOVE, "bool MovementAction::CorrectRunFollowGoal(")
        self.assertIn("PreserveGroundedFollowHeight(", protect)
        self.assertIn("ai::GroundFollowOnFoot(", protect)
        self.assertIn("target->IsFalling()", protect)
        self.assertIn("z = target->GetPositionZ();", protect)

    def test_working_follows_stay_on_the_release_path(self):
        follow = body(MOVE, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertFalse("WalkGroundedRunFollow(" in MOVE + FOLLOW)
        self.assertFalse("IsGroundedRunFollowTarget(" in MOVE + FOLLOW)
        self.assertIn("return GuardedFollow(target, distance, angle);", follow)
        self.assertNotIn("else if (checkedStation ||", execute)

    def test_a_follower_whose_follow_works_keeps_the_native_walk(self):
        follow = body(MOVE, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        # The lead's feet are walked to only for a goal that sank under him; every other order ends in the core's follow.
        self.assertEqual(follow.count("return walkToLeadFeet();"), 2)
        for part in follow.split("return walkToLeadFeet();")[:-1]:
            self.assertRegex(part[-80:], r"if \(sunkRunGoal\)\s*$")
        self.assertIn("bool sunkRunGoal = false;", follow)
        self.assertIn("GuardedFollow(", follow[follow.rindex("return walkToLeadFeet();"):])
        correct = body(MOVE, "bool MovementAction::CorrectRunFollowGoal(")
        self.assertLess(correct.index("PreserveGroundedFollowHeight(target->GetPositionZ(), z) == z"),
                        correct.index("return false;"))
        for guard in ("BotLedRunLead(bot)", "BotInRunningRun(bot)", "IsNonRaidDungeon()"):
            self.assertIn(guard, correct)

    def test_stalled_run_attempts_the_recorded_descent(self):
        start = (-5912.0, -980.0, 60.0)
        stuck = (-5909.09, -982.07, 57.25)
        end = (-5891.0, -1007.0, 11.0)
        self.assertLess(math.dist(start, stuck), 6.0)
        self.assertGreater(stuck[2] - end[2], 14.5)
        rescue = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        self.assertIn("watch.TrackStalled(nowMs)", rescue)
        self.assertIn("constexpr uint32_t kDungeonFollowStallMs = 2000", STALL)
        self.assertLess(rescue.index("if (!stalled)"), rescue.index("WalkStalledRunFollow("))
        self.assertLess(rescue.index("WalkStalledRunFollow("), rescue.index("StepDownOffLedge("))
        walk = body(MOVE, "std::optional<bool> MovementAction::WalkStalledRunFollow(")
        for guard in ("BotRunStalledFollowTrail(bot)", "PATHFIND_INCOMPLETE", "RunFollowGroundRoute(",
                      "SpotInExitTrigger(", "LeaveLiquidNearAt(", "CloudWalkVerdict("):
            self.assertIn(guard, walk)
        self.assertIn("if (supported && reaches(lead))", walk)
        self.assertNotIn("if (!safePoint(", walk)
        self.assertIn("&route, true, false, target, true, false, true, true)", walk)
        self.assertNotIn("Teleport", walk)

        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("bool const recordedRunFollow = exactRoute && leadTrackPath;", dispatch)
        self.assertIn("shaftCheck = !drop && !swimLeg && !recordedRunFollow", dispatch)
        self.assertIn("shaftAt = !shaftCheck ? path.size() : ai::FirstShaftIndex(", dispatch)
        self.assertIn("!swimLeg && !recordedRunFollow && DispatchPointAirborne(", dispatch)
        self.assertIn("recordedRunFollow && (pointPath.front() - botPos.getVector3()).squaredLength()", dispatch)
        self.assertIn("RunWalkDoorVetoed(ai, bot, pointPath,", dispatch)
        self.assertIn("PathCrossesExit(bot, pointPath)", dispatch)
        self.assertIn("RunFollowTrailCrossesShutDoor(bot, route)", walk)
        door = body(REACH, "bool ai::RunFollowTrailCrossesShutDoor(")
        self.assertIn("BotRunNearShutDoors(bot)", door)

    def test_track_stall_survives_gaps_between_actions(self):
        observe = body(STALL, "bool Observe(uint32_t nowMs,")
        self.assertRegex(observe, r"if \(!seen \|\| moved \|\| held\)\s+trackAnchorMs = nowMs;")
        self.assertIn("return seen && nowMs - trackAnchorMs >= kDungeonFollowStallMs;", STALL)

    def test_short_same_level_join_uses_the_track_and_keeps_the_door_check(self):
        walk = body(MOVE, "std::optional<bool> MovementAction::WalkStalledRunFollow(")
        self.assertNotIn("LINEOFSIGHT_ALL_CHECKS", walk)
        join = walk[walk.index("auto const clearJoin ="):walk.index("auto const points =")]
        self.assertIn("std::fabs(from.z - to.z) <= 2.5f", join)
        self.assertIn("LINEOFSIGHT_CHECK_VMAP", join)
        self.assertLess(join.index("LINEOFSIGHT_CHECK_GOBJECT"), join.index('blocked = "join-object"'))
        self.assertLess(join.index('blocked = "join-object"'), join.index("LINEOFSIGHT_CHECK_VMAP"))
        self.assertIn("from.z + height, to.x, to.y, to.z + height", join)
        self.assertIn("bool const lowClear = staticSight(1.0f);", join)
        self.assertIn("bool const highClear = !lowClear && staticSight(3.0f);", join)
        self.assertRegex(join, r'if \(TortoiseBots::DungeonRun::RunFollowJoinSightAllows\(lowClear, highClear\)\)'
                               r'\s+return true;\s+blocked = "join-wall";')
        self.assertLess(join.index("LINEOFSIGHT_CHECK_VMAP"), join.index("return true;"))
        self.assertLess(walk.index("RunFollowTrailCrossesShutDoor(bot, route)"), walk.index("MoveTo2("))

    def test_damaging_liquid_is_read_at_track_height_through_launch(self):
        walk = body(MOVE, "std::optional<bool> MovementAction::WalkStalledRunFollow(")
        self.assertIn("LeaveLiquidNearAt(map->GetTerrain(), p.x, p.y, p.z, true)", walk)
        liquid = body(LIQUID, "inline bool LiquidPresentAtTrackHeight(")
        self.assertIn("level + kLiquidLevelSlackYd >= z", liquid)
        self.assertIn("LiquidPresentAt(status, level, z)", liquid)
        move = body(MOVE, "bool MovementAction::MoveTo2(")
        self.assertIn("recordedRunFollow && !swimLeg && exactRoute && exactRoute->size() >= 2", move)
        self.assertIn("if (magmaGuard && !recordedFootTrack)", move)
        self.assertIn("if (magmaGuard && !recordedFootTrack && !movePath.empty() && RouteEntersMagma(", move)
        self.assertIn("lastMove.magmaTurnBacks.Resting(", move)

    def test_track_refusal_traces_the_first_check_at_most_once_per_bot_in_five_seconds(self):
        walk = body(MOVE, "std::optional<bool> MovementAction::WalkStalledRunFollow(")
        for check in ("foot", "falling", "jumping", "exit-latch", "stand-leash", "normal-path",
                      "liquid", "exit", "cloud", "join-height", "join-object", "progress", "door"):
            self.assertIn(f'"{check}"', walk)
        self.assertNotIn('"landing"', walk)
        for check in ("join-missing", "link", "too-long", "no-floor"):
            self.assertIn(f'"{check}"', TRAIL)
        for field in ("from-z", "to-z", "gap-yd", "gap-ms"):
            self.assertIn(field, walk)
        self.assertIn("MoveFailReasonName(", walk)
        self.assertLess(walk.index("sPlayerbotAIConfig.runTrace"), walk.index("RunFollowSampleFresh("))
        self.assertIn("kRunTrackRefused, check", walk)
        session = body(TRACE, "void RunTraceSession::NoteFollowPlace(")
        self.assertIn("uint32_t const interval = RunTrace::FollowPlaceIntervalMs(why);", session)
        self.assertIn('char const* key = why;\n'
                      '    if (interval == 2000)\n'
                      '        key = "swim-refused";\n'
                      '    else if (std::string_view(why).rfind("follow-ground-trail-end:", 0) == 0)\n'
                      '        key = "follow-ground-trail-end";', session)
        self.assertIn("followPlaceMs_.emplace(RunTrace::GuidHex(guid) + key, elapsedMs_)", session)
        self.assertIn("FollowPlaceIntervalMs(why)", session)
        self.assertIn("kRunTrackRefused[] = \"run-track-refused\"", TRACE_RECORDS)
        self.assertIn("why == kRunTrackRefused ? 5000", TRACE_RECORDS)

    def test_link_proof_is_required_at_join_and_on_each_later_leg(self):
        link = body(TRAIL, "inline bool RunFollowFootLink(")
        for check in ("to.linked", "RunFollowSampleFresh(nowMs, from)", "RunFollowSampleFresh(nowMs, to)",
                      "to.atMs - from.stoodAtMs.value_or(from.atMs)", "kRunFollowMaxFootYds"):
            self.assertIn(check, link)
        self.assertIn("RunFollowDistance(from.point, to.point)", link)
        join = body(TRAIL, "inline std::optional<RunFollowJoin> FindRunFollowJoin(")
        for check in ("RunFollowProjection(", "kRunFollowJoinYd", "RunFollowFootLink("):
            self.assertIn(check, join)
        route = body(TRAIL, "std::vector<ApproachPoint> RunFollowGroundRoute(")
        self.assertIn("FindRunFollowJoin(", route)
        self.assertIn("RunFollowFootLink(", route)
        self.assertIn("rested && from.point.z - next.point.z <= 1.0f", route)
        self.assertIn("(rested || walked >= kRunFollowLandingYd) && floor(next.point)", route)

    def test_the_same_recovery_spline_runs_until_landing_or_a_safety_stop(self):
        walk = body(MOVE, "std::optional<bool> MovementAction::WalkStalledRunFollow(")
        self.assertIn("movement.directFollowerSplineId = movement.runFollowSplineId =", walk)
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertLess(follow.index("lastMove.directFollowerSplineId"), follow.index("RescueStalledDungeonFollow("))
        combat = body(AI, "void PlayerbotAI::OnCombatStarted()")
        self.assertIn("!(RunFollowSplineRunning() && !bot->IsInCombat())", combat)

    def test_meals_only_wait_at_a_stopped_unsupported_spot_near_the_track(self):
        for meal in ("DrinkAction", "EatAction"):
            guard = MEAL[MEAL.index(f"class {meal}"):].split("bool isPossible()", 1)[0]
            self.assertIn("RunFollowDefersMeal(ai, bot)", guard)
        meal = body(MOVE, "bool ai::RunFollowDefersMeal(")
        first_value = meal.index("AI_VALUE(")
        self.assertLess(meal.index("context = ai->GetAiObjectContext()"), first_value)
        self.assertLess(meal.index("if (!context)"), first_value)
        first_delay = meal.index("return true;")
        for check in ("!bot->movespline->Finalized()", "FindRunFollowJoin(", "RunFollowFloorSupported(",
                      "IsNonRaidDungeon()", "BotRunStalledFollowTrail(bot)", "HasStrategy(\"stay\"",
                      "ExitLatchBlocks(", "StandLeashHoldsMember(",
                      "if (sameSpot && now - delay.since >= ai::kDungeonFollowWalkMaxIntervalMs)"):
            self.assertLess(meal.index(check), first_delay)
        self.assertNotIn("RunFollowSplineRunning()", meal)
        self.assertRegex(meal, r"if \(!sameSpot\)\s+delay = \{")
        self.assertIn("constexpr uint32_t kDungeonFollowWalkMaxIntervalMs = 8000", STALL)

    def test_magma_refusal_retries_the_leads_actual_position(self):
        rescue = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        first_walk = rescue.index("moved = MoveTo2(destination,")
        retry = "if (!moved && !inWater)\n        moved = RetryRunFollowAfterMagma(followTarget, destination);"
        self.assertIn(retry, rescue[first_walk:rescue.index("watch.Walked(nowMs, moved);", first_walk)])
        fallback = body(MOVE, "bool MovementAction::RetryRunFollowAfterMagma(")
        launch = fallback.index('MoveTo2(lead, false, false, false, false, nullptr, "move_follow",')
        for guard in ("moveFailReason != MOVE_FAIL_MAGMA", "IsNonRaidDungeon()", "BotLedRunLead(bot)",
                      "BotInRunningRun(bot)", "StandLeashHoldsMember(ai, bot)", "FormationWalkRefused(ai, bot,",
                      "lead.distance(refusedGoal)", "lastMove.setPath(TravelPath());"):
            self.assertIn(guard, fallback[:launch])
        self.assertIn("WorldPosition const lead(leader);", fallback[:launch])
        self.assertIn("nullptr, true, false, leader, true)", fallback[launch:])
        self.assertIn("bot->movespline->Finalized()", fallback[launch:])

    def test_door_readers_keep_their_original_trail(self):
        record = body(HOST, "static void NoteLeadTrail(")
        self.assertIn("FollowShutDoorWaitSec()", record)
        self.assertIn("GateTrailNote(rec.run,", record)
        self.assertNotIn("stalledFollowTrail", record)
        read = body(HOST, "std::vector<ai::ApproachPoint> const* BotRunLeadTrail(")
        self.assertIn("rec->run.gateTrail", read)
        self.assertNotIn("stalledFollowTrail", read)

    def test_host_samples_the_foot_trail_on_every_update(self):
        record = body(HOST, "static void NoteStalledFollowTrail(")
        for check in ("State::Running", "IsPlayerLed(rec)", "IsNonRaidDungeon()", "InRunInstance(",
                      "GroundFollowOnFoot(", "IsMounted()", "IsFalling()", "isRaidGroup()"):
            self.assertIn(check, record)
        self.assertIn("stalledFollowTrail.NoteFoot(nowMs, point, botsOnly, read, liquid)", record)
        self.assertIn("EFFECT_MOTION_TYPE", record)
        update = body(HOST, "void Update(uint32 diffMs)")
        self.assertRegex(update, r"NoteStalledFollowTrail\(rec, doorNowMs\);\n        if \(doorWatchTick\)")
        read = body(HOST, "ai::RunFollowTrail const* BotRunStalledFollowTrail(")
        for check in ("State::Running", "IsPlayerLed(*rec)", "isRaidGroup()", "InRunInstance("):
            self.assertIn(check, read)


if __name__ == "__main__":
    unittest.main()
