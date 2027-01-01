"""Player-follow regressions from the deck and Gnomeregan arrival recordings."""
import math
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
FOLLOW = (ACTIONS / "FollowActions.cpp").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
REACH = (ACTIONS / "ReachTargetActions.cpp").read_text()
REACH_H = (ACTIONS / "ReachTargetActions.h").read_text()
MOVE_H = (ACTIONS / "MovementActions.h").read_text()
POLICY = (ROOT / "ai/playerbot/RouteReplayPolicy.h").read_text()
LEDGE = (ROOT / "ai/playerbot/policy/dungeon/LedgeStepDownPolicy.h").read_text()
TRAIL = (ROOT / "ai/playerbot/policy/move/OwnerTrailPolicy.h").read_text()
RAISE = (ROOT / "ai/playerbot/policy/death/PartyRaisePolicy.h").read_text()
MANAGER = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
GROUND = (ROOT / "forever/src/host/TbGroundFollowWalk.h").read_text()
STALL = (ROOT / "ai/playerbot/DungeonFollowStallPolicy.h").read_text()
TRIGGERS = (ROOT / "ai/playerbot/strategy/triggers/RangeTriggers.h").read_text()

# Anonymized samples rounded to a tenth of a yard.
DECK_DROPS = (
    ((14.8, -588.9, 27.1), (17.4, -585.5, -17.8)),
    ((16.2, -586.7, 24.2), (3.9, -576.6, -17.4)),
    ((22.9, -588.9, 17.2), (21.1, -584.8, -17.9)),
)


def body(source, start):
    index = source.find(start)
    if index < 0:
        raise AssertionError(f"Missing {start}")
    return source[index:source.index("\n}\n", index)]


def limit(source, name):
    match = re.search(rf"\b{name} = (\d+(?:\.\d+)?)f;", source)
    if match is None:
        raise AssertionError(f"Missing {name}")
    return float(match[1])


class PlayerFollowLedgeTest(unittest.TestCase):
    def test_stationary_player_follow_retries_the_normal_route_after_a_floor_refusal(self):
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        retry = follow[follow.index("if (FollowHoldingBeforePacks("):follow.index("if (RescueStalledOpenFollow(")]
        for check in ('refusedWalk', 'gapBlocked == followTarget->GetGUID()', '!stationStop', '!resting',
                      '!ai->RunHoldActive()', '!ai->SightHoldActive()', '!ai::StandLeashHoldsMember(',
                      '!AI_VALUE(bool, "can free move")', '!followTarget->isMoving()',
                      'followRefusal.Probed(', 'HealSightWalkWakes(', 'MoveTo2(goal,'):
            self.assertIn(check, retry)
        self.assertIn('MOVE_FAIL_FOLLOW_RETRY', follow[follow.index('!ai::GroundFollowRetryDue('):])
        retry_ms = int(re.search(r"kFollowRefusalRetryMs = (\d+)u", POLICY)[1])
        self.assertLessEqual(retry_ms, 2000)

    def test_follow_names_the_dry_wait_without_a_formation(self):
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertRegex(follow, r"moved = Follow\(followTarget\);\s*else if \(!lastMove.heldReason\)"
                                 r"\s*lastMove.heldReason = MOVE_FAIL_NO_FORMATION;")

    def test_complete_stair_path_can_start_below_a_mesh_supported_tread(self):
        walk = body(GROUND, "int32 GroundWalkBlockedAt(")
        step = walk[walk.index("auto const stepFloor"):walk.index("stepFloor,")]
        self.assertIn("proof == GroundPathProof::Complete && mesh(start)", walk)
        self.assertIn("p.z + kGroundDepartureYd", step)
        self.assertIn("std::fabs(*onMesh - floor) > 0.5f", step)
        self.assertIn("GroundMeshLine(mesh, *previous, atFloor, 1)", step)
        reach = limit(POLICY, "kGroundDepartureYd")

        def supported(z, floor, polygon, complete=True, connected=True):
            return complete and connected and polygon is not None and 0 <= floor - z <= reach and abs(polygon - floor) <= .5

        self.assertTrue(supported(85.1, 86.5, 86.5))
        self.assertTrue(supported(85.0, 87.0, 87.0))
        self.assertFalse(supported(85.0, 87.1, 87.1))
        self.assertFalse(supported(85.1, 86.5, None))
        self.assertFalse(supported(85.1, 86.5, 85.1))
        self.assertFalse(supported(85.1, 86.5, 86.5, complete=False))
        self.assertFalse(supported(85.1, 86.5, 86.5, connected=False))

    def test_unsupported_follow_walks_try_mesh_floor_points_before_blocking(self):
        for signature, route in (("bool MovementAction::LaunchLandWalk(", "points"),
                                 ("bool MovementAction::DispatchMovement(", "pointPath")):
            with self.subTest(signature=signature):
                walk = body(MOVE, signature)
                refused = walk.index('"follow-unsupported-walk"')
                self.assertIn("TryFollowFloorPoints(", walk[:refused])
                attempt = walk.rindex("TryFollowFloorPoints(", 0, refused)
                self.assertIn(route, walk[attempt:refused])
                self.assertIn("BlockFollow(", walk[attempt:refused])
                launched = walk.index("init.Launch()", refused)
                self.assertIn("repair.links", walk[refused:launched])
                self.assertIn("RememberFollowFloorRepair(", walk[launched:])
        repair = body(MOVE, "static ai::FollowFloorRepair TryFollowFloorPoints(")
        for check in ("IsNonRaidDungeon()", "isRaidGroup()", "GroundFollowLeader(", "CanJudgeFollowDetour(",
                      "GroundWalkBlockedAt(", "FollowRouteClear(", "FollowGroundLineClear(", "GroundMeshChain(",
                      "GroundMapLink(", "GroundFollowFloor("):
            self.assertIn(check, repair)
        self.assertIn('"follow-map-link-refused"', repair)
        chain = body(GROUND, "inline bool GroundMeshChain(")
        for check in ("moveAlongSurface(", "visited[count - 1]", "getPolyHeight(", "closestPointOnPoly(",
                      "FollowFloorStep(", "FollowFloorEnd("):
            self.assertIn(check, chain)
        link = body(GROUND, "inline bool GroundMapLink(")
        for check in ("firstLink", "DT_POLYTYPE_OFFMESH_CONNECTION", "getOffMeshConnectionPolyEndPoints(",
                      "FollowMapLinkMatches("):
            self.assertIn(check, link)
        trace = body(MOVE, "static void RememberFollowFloorRepair(")
        for event in ('"follow-floor-points"', '"follow-map-link"'):
            self.assertIn(event, trace)

    def test_periodic_ground_brake_reads_only_links_of_the_active_spline(self):
        brake = body(MOVE, "bool ai::BrakePlayerGroundWalk(")
        self.assertIn("GroundSplineBlockedAt(bot, trail, first, end, links)", brake)
        self.assertIn("move.followMapLinkSpline == id", brake)
        spline = body(GROUND, "inline int32 GroundSplineBlockedAt(")
        self.assertIn("GroundSplineOnMapLink(", spline)
        self.assertIn("GroundWalkBlockedAt(", spline)
        check = body(GROUND, "int32 GroundWalkBlockedAt(")
        self.assertLess(check.index("GroundWalkBlockedAt(bot, trail, first, link,"), check.index("first = link + 1"))
        self.assertLess(check.index("first = link + 1"), check.index("FirstGroundDeparture("))
        line = body(MOVE, "static bool FollowGroundLineClear(")
        for check in ("!checkFloor && ai::FollowFindClosedDoorOnSegment(", "i = checkFloor ? 1 : 0",
                      "checkFloor && !ai::GroundFollowFloor("):
            self.assertIn(check, line)
        self.assertIn("GroundSplineBlockedAt(me, wasFollowing ? &guard.trail : nullptr, first, end)",
                      body(MANAGER, "void BotMgr::CheckBasicFollowWalk("))

    def test_ground_checks_share_height_first_mesh_support(self):
        for signature in ("inline bool GroundFollowFloor(", "inline std::optional<float> GroundFootFloor(",
                          "inline bool GroundDropLine("):
            with self.subTest(signature=signature):
                self.assertIn("GroundFloorSupport(", body(GROUND, signature))
        shared = body(POLICY, "std::optional<float> GroundFloorSupport(")
        self.assertLess(shared.index("height(point)"), shared.index("mesh(point)"))
        walk = body(GROUND, "int32 GroundWalkBlockedAt(")
        self.assertEqual(walk.count("GroundMeshProbe mesh"), 1)
        for check in ("GroundFootFloor(mesh,", "GroundFollowFloor(mesh,"):
            self.assertIn(check, walk)
        self.assertIn("GroundWalkBlockedAt(", body(GROUND, "inline int32 GroundSplineBlockedAt("))
        flt = body(GROUND, "inline dtQueryFilter GroundMeshFilter(")
        self.assertIn("setIncludeFlags(NAV_GROUND | NAV_ROAD | NAV_GROUND_STEEP)", flt)
        self.assertIn("setExcludeFlags(NAV_MAGMA_SLIME | NAV_WATER)", flt)

    def test_stops_and_anchors_require_a_height_miss_before_using_mesh(self):
        support = body(POLICY, "bool GroundStopMeshSupport(")
        self.assertLess(support.index("height(point)"), support.index("mesh(point)"))
        self.assertIn("GroundStopHeightInReach(point.z, *floor)", support)
        nearby = body(GROUND, "inline std::optional<float> GroundStopHeight(")
        self.assertIn("mesh.Height(point.x, point.y, point.z + kGroundMeshVerticalYd,", nearby)
        sample = body(GROUND, "inline bool GroundStopFloor(")
        self.assertIn("GroundStopHeight(mesh, point)", sample)
        self.assertIn("GroundStopMeshSupport(point,", sample)
        self.assertEqual(sample.count("GroundStopHeight("), 1)
        anchor = body(GROUND, "inline GroundAnchorSupport GroundAnchorFloor(")
        self.assertLess(anchor.index("GroundStopFloorNear("), anchor.index("GroundStopMeshSupport(mesh, feet)"))
        remember = body(GROUND, "inline void RememberGroundStop(")
        self.assertIn("anchor.Remember(feet, GroundAnchorFloor(mesh, feet))", remember)
        restore = body(GROUND, "inline bool RestoreGroundStop(")
        self.assertEqual(restore.count("GroundMeshProbe mesh"), 1)
        self.assertIn("anchor.Remember(feet, support)", restore)
        self.assertIn("anchor.Correction(feet, bool(support))", restore)
        stop = body(GROUND, "bool StopGroundWalk(")
        stopped = stop.index("stop();")
        self.assertIn("GroundStopMeshSupport(mesh, start)", stop[:stopped])
        self.assertLess(stop.index("GroundFootHeight(", stopped), stop.index("GroundStopMeshSupport(mesh, now)", stopped))
        self.assertIn("(!floor || !GroundStopHeightInReach(now.z, *floor)) && GroundStopMeshSupport(mesh, now)", stop)

    def test_blocked_drop_sight_requires_a_connected_mesh_line(self):
        drop = body(GROUND, "inline bool GroundDropLine(")
        self.assertIn("lineOfSight ? std::nullopt : GroundMeshLine(", drop)
        self.assertIn("!lineOfSight && !corridorFloor", drop)
        corridor = body(GROUND, "inline std::optional<float> GroundMeshLine("
                                "GroundMeshProbe& mesh, TrailStep const& start, TrailStep const& end, int samples)\n{")
        for check in ("GroundMeshNearFloor(", "raycast(", "getPolyHeight(", "endPoly"):
            self.assertIn(check, corridor)

    def test_short_player_led_drops_use_the_checked_line_and_keep_its_spline(self):
        drop = body(GROUND, "inline bool GroundDropLine(")
        for check in ("GroundDropAllowed(", "GroundFootFloor(mesh,", "isInLineOfSight(",
                      "FindClosedDoorOnSegment(", "GetLiquidStatus(", "InExitTrigger("):
            self.assertIn(check, drop)
        for signature in ("bool MovementAction::LaunchLandWalk(", "bool MovementAction::DispatchMovement("):
            launch = body(MOVE, signature)
            self.assertLess(launch.index("GroundDropRoute("), launch.index("launchGuard", launch.index("GroundDropRoute(")))
            self.assertIn("gapDropSpline =", launch)
        brake = body(MOVE, "bool ai::BrakePlayerGroundWalk(")
        self.assertLess(brake.index("if (!lowerEnd && keepPrefix &&"), brake.index("GroundDropRoute("))
        self.assertLess(brake.index("GroundDropRoute("), brake.index("BrakeGroundFollow("))
        self.assertIn("gapDropSpline =", brake)
        basic = body(MANAGER, "void BotMgr::CheckBasicFollowWalk(")
        self.assertLess(basic.index("guard.hopSpline =="), basic.index("GroundSplineBlockedAt("))
        self.assertLess(basic.index("GroundDropRoute("), basic.index("BrakeGroundFollow("))
        fight = body(GROUND, "inline bool GroundFightReachable(")
        self.assertIn("GroundDropPathReaches(", fight)
        self.assertIn("GroundDropLine(", fight)
        self.assertIn("IsLeader(", body(MOVE, "static Player* GroundWalkLeader("))
        for signature in ("static bool SwapFollowDetour(", "bool MovementAction::StepDownOffLedge("):
            launch = body(MOVE, signature)
            self.assertLess(launch.index("GroundDropRoute("), launch.index("init.Launch()"))
            self.assertIn("gapDropSpline =", launch)
        for signature in ("MovementAction::TryFollowFromOffMesh(", "bool MovementAction::LaunchFollowRecovery("):
            self.assertIn("GroundDropLine(", body(MOVE, signature))
        self.assertIn("GroundDropRoute(", body(MANAGER, "bool LaunchGroundPoint("))
        h4 = (ROOT / "forever/src/host/TbH4.cpp").read_text()
        self.assertIn("BuildServerAtShape(", body(h4, "bool InExitTrigger("))
        self.assertEqual(h4.count("bool InExitTrigger("), 1)

    def test_raise_preflight_keeps_the_landing_and_both_actions_wait_after_refusal(self):
        route = body(REACH, "ai::RaiseWalkLeg ai::RaiseWalkLegFor(")
        self.assertLess(route.index("GroundDropRoute("), route.index("float remain ="))
        reach = REACH_H.split("class ReachPartyMemberToResurrectAction", 1)[1]
        self.assertLess(reach.index("PartyRaiseWalkRetryHeld("), reach.index("OwnStepShutDoorPathVetoed("))
        launch = reach.index("WalkPartyRaiseLeg(raiseLeg_.route, &blockers")
        self.assertIn("PartyRaiseNoteWalkRefused(target)", reach[launch:])
        cast = (ACTIONS / "GenericSpellActions.cpp").read_text()
        for method in ("isUseful()", "isPossible()", "Execute(Event& event)"):
            spell = body(cast, f"bool ResurrectPartyMemberAction::{method}")
            self.assertIn("PartyRaiseWalkRetryHeld(", spell)
            self.assertIn("PartyRaiseDropMoving(", spell)
        self.assertIn("gapDropSpline", body(AI, "bool PlayerbotAI::PartyRaiseDropMoving("))
        self.assertIn("WalkRefusalRetry", (ROOT / "ai/playerbot/policy/move/WalkRefusalRetry.h").read_text())

    def test_combat_reach_refusals_share_a_gate_across_actions(self):
        reach = REACH_H.split("bool Execute(Event& event) final", 1)[1].split("protected:", 1)[0]
        self.assertLess(reach.index("GroundReachHeld(ai, target)"), reach.index("GroundFightApproachBlocked("))
        self.assertLess(reach.index("RememberPlayerGroundWalk(ai)"), reach.index("ExecuteReach(event)"))
        self.assertIn("NoteGroundReachRefused(ai, target)", reach)
        useful = REACH_H.split("virtual bool isUseful() override", 1)[1].split("class ", 1)[0]
        self.assertIn("GroundReachHeld(ai, target)", useful)
        for action in ("reach melee", "reach spell", "reach party member to heal", "ranged sight walk"):
            self.assertIn(f'getName() == "{action}"', MOVE_H)
        gate = body(MOVE, "bool ai::GroundReachHeld(")
        self.assertIn("Due(GameTime::GetGameTimeMS(), GroundFollowPoint(ai->GetBot()), GroundFollowPoint(target))", gate)
        brake = body(MOVE, "bool ai::BrakePlayerGroundWalk(")
        self.assertIn("NoteGroundReachRefused(ai, target)", brake)
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        self.assertIn("NoteGroundReachRefused(ai, target)", update)
        self.assertIn("NoteGroundReachRefused(ai, target)", body(REACH, "void ai::PlayerChaseSupervise("))
        leash = body(REACH, "void ai::StandLeashRouteSupervise(")
        self.assertEqual(leash.count("NoteGroundReachRefused("), 3)
        move_to = body(MOVE, "bool MovementAction::MoveTo2(")
        failed = move_to.index("if (!dispatchLaunched &&")
        self.assertIn("PacesGroundReach() && GroundReachOnFoot(ai, groundFightTarget)", move_to[failed:])

    def test_reach_clock_requires_a_player_led_instance(self):
        leader = body(MOVE, "static Player* GroundWalkLeader(")
        for condition in ("map->IsDungeon() || map->IsRaid()", "!group", "ai->IsRealPlayer(player)",
                          "player->GetGroup() == group", "!= ai::OwnerRunRole::BotLed"):
            self.assertIn(condition, leader)
        eligible = body(MOVE, "static bool GroundReachOnFoot(")
        for condition in ("GroundWalkLeader(ai, bot)", "GroundStopOnFoot(", "InWaterForApproach("):
            self.assertIn(condition, eligible)
        for method in ("bool ai::GroundReachHeld(", "void ai::NoteGroundReachRefused(", "void ai::NoteGroundReachSpline("):
            gate = body(MOVE, method)
            self.assertLess(gate.index("if (!GroundReachOnFoot(ai, target))"), gate.index("GroundReachState(ai)"), method)
        spline = body(MOVE, "Unit* ai::GroundReachSplineTarget(")
        self.assertLess(spline.index("if (!GroundWalkLeader("), spline.index("GroundReachState(ai)"))

    def test_chase_and_mesh_hole_keep_their_ordinary_fallbacks_without_a_player_leader(self):
        chase = body(MOVE, "bool MovementAction::ChaseNearTarget(")
        self.assertIn("init.Launch() <= 0 && PacesGroundReach() && GroundReachOnFoot(ai, chased)", chase)
        self.assertIn("rearSlot || (PacesGroundReach() && GroundReachOnFoot(ai, chased))", chase)
        guarded = body(MOVE, "bool MovementAction::GuardedChase(")
        self.assertLess(guarded.index("GroundFightApproachBlocked("), guarded.index("MeshHoleUnitWalk("))
        held = body(MOVE, "bool ai::GroundFightHeld(")
        self.assertLess(held.index("GroundWalkLeader(ai, bot)"), held.index("fight.retry.Due("))
        mesh = body(MOVE, "std::optional<bool> MovementAction::MeshHoleUnitWalk(")
        self.assertIn("return MoveTo2(destination,", mesh)

    def test_ground_fight_retry_cannot_wake_a_bot_led_run(self):
        note = body(MOVE, "static void NoteGroundFightBlocked(")
        self.assertLess(note.index("GroundWalkLeader(ai, bot)"), note.index("fight.retry.Due("))
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        recovery = update[update.index("if (fight.pending"):update.index("Unit* const retryTarget")]
        self.assertRegex(recovery, r"if \(Player\* const leader = GroundWalkLeader\(ai, bot\)\)\s*\{")
        self.assertIn("fight.wakeAtRetry && GroundWalkLeader(ai, bot)", update)

    def test_ground_stops_restore_before_any_post_stop_refusal(self):
        for method, stop, next_check in (
            ("bool MovementAction::LaunchLandWalk(", "GetMotionMaster()->Update(0)", "WalkStartLeft("),
            ("bool MovementAction::DispatchMovement(", "mm.Update(0)", "WalkStartLeft("),
            ("bool MovementAction::ChaseNearTarget(", "mm.Update(0)", "PlayerGroundRouteBlocked("),
            ("bool MovementAction::StepDownOffLedge(", "mm.Update(0)", "WalkStartLeft("),
            ("bool ai::RunDoorPoint(", "GetMotionMaster()->Update(0)", "PlayerGroundRouteBlocked("),
            ("std::optional<bool> MeshHoleEscape(", "mm.Update(0)", "WalkStartLeft("),
            ("static bool SwapFollowDetour(", "GetMotionMaster()->Update(0)", "WalkStartLeft("),
        ):
            launch = body(MOVE, method)
            after_stop = launch.index(stop)
            self.assertLess(launch.index("RestorePlayerGroundWalk(", after_stop),
                            launch.index(next_check, after_stop), method)
        stop = body(MOVE, "void ai::StopPlayerGroundWalk(")
        self.assertLess(stop.index("RememberPlayerGroundWalk("), stop.index("bot->StopMoving()"))
        self.assertLess(stop.index("bot->StopMoving()"), stop.index("RestorePlayerGroundWalk("))
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        self.assertLess(update.index("footing.checkedStop != id"), update.index("RestorePlayerGroundWalk("))
        brake = body(GROUND, "uint32 BrakeGroundFollow(")
        self.assertLess(brake.index("RememberGroundStop("), brake.index("stop();"))
        self.assertLess(brake.index("stop();"), brake.index("RestoreGroundStop("))
        on_foot = body(GROUND, "inline bool GroundStopOnFoot(")
        for condition in ("GroundFollowOnFoot(", "IsFalling()", "UNIT_STATE_JUMPING", "EFFECT_MOTION_TYPE"):
            self.assertIn(condition, on_foot)

    def test_player_ground_stop_prefers_the_floor_at_its_feet(self):
        floor = body(GROUND, "inline bool RestoreGroundStop(")
        self.assertIn("GroundStopFloorAbove(", floor)
        lookup = floor.index("GroundStopFloorAbove(")
        fallback = floor.index("anchor.Correction(")
        self.assertLess(floor.index("GroundStopOnFoot("), lookup)
        lift = floor[lookup:fallback]
        self.assertIn("feet.x, feet.y, probeZ", lift)
        self.assertRegex(lift, r"if \(anchor\.StandOn\(feet, \*floor\)\)\s*"
                         r"bot->NearTeleportTo\(feet\.x, feet\.y, \*floor, bot->GetOrientation\(\)\);\s*return false;")
        self.assertIn("bot->NearTeleportTo(safe->x, safe->y, safe->z, bot->GetOrientation());", floor[fallback:])
        support = body(GROUND, "GroundAnchorFloor(")
        self.assertIn("feet.z + kGroundStopNoPacketYd", support)
        self.assertIn("GroundStopFloorNear(feet.z, height)", support)
        anchor = body(MOVE, "static ai::GroundStopAnchor<ai::TrailStep>* PlayerGroundStopAnchor(")
        self.assertIn("!GroundWalkLeader(ai, bot)", anchor)
        self.assertIn("id = bot->movespline->GetId()", anchor)
        self.assertIn("move.gapDropSpline == id", anchor)
        self.assertIn("move.followMapLinkSpline == id && ai::GroundSplineOnMapLink(", anchor)

    def test_player_follow_uses_the_same_floor_fallback_as_the_station(self):
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        check = execute.index("PlayerDungeonFormationSpot(ai, bot, followTarget, loc)")
        self.assertLess(check, execute.index("MoveTo2(loc,", check))
        self.assertLess(check, execute.index("formation->getOffset()", check))
        rescue = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        self.assertLess(rescue.index("PlayerDungeonFormationSpot(ai, bot, followTarget, destination)"),
                        rescue.index("PlayerDungeonFollowSpot(ai, bot, destination, false)"))
        hold = body(FOLLOW, "bool FollowAction::FollowHoldingBeforePacks(")
        floor = hold.index("PlayerDungeonFormationSpot(ai, bot, followTarget, destination)")
        self.assertLess(hold.index("PlayerDungeonFollowSpot(ai, bot, destination, false)"), floor)
        self.assertLess(floor, hold.index("MoveTo2(destination,"))

    def test_maraudon_ramp_can_override_formation_after_a_stall(self):
        bot = (783.3, -192.0, -75.4)
        player = (772.8, -170.7, -56.7)
        self.assertAlmostEqual(math.dist(bot, player), 30.2, places=1)
        self.assertAlmostEqual(abs(bot[2] - player[2]), 18.7, places=1)
        useful = body(FOLLOW, "bool FollowAction::isUseful()")
        catch_up = useful.index("GroundFollowCatchUpNeeded(")
        for hold in ('HasStrategy("stay",', "IsFollowDrinkHold(", "FollowBlockedByCast(", "ai->PartyHoldFollow("):
            self.assertLess(useful.index(hold), catch_up)
        self.assertLess(catch_up, useful.index("FormationStationOwns("))
        self.assertLess(catch_up, useful.index("FOLLOW_MOTION_TYPE"))
        check = body(MOVE, "bool ai::GroundFollowCatchUpNeeded(")
        for condition in ("bot->GetExactDist(target)", "target->GetPositionZ()", "ObserveGround(",
                          "GroundFollowLeader(", "BOT_STATE_COMBAT"):
            self.assertIn(condition, check)
        self.assertNotIn('GetRange("follow")', check)

    def test_ground_catch_up_wakes_idle_follow_without_interrupting_free_move(self):
        idle = TRIGGERS.split("class UpdateFollowTrigger", 1)[1].split("\n    };", 1)[0]
        cadence, active = idle.split("bool IsActive()", 1)
        self.assertIn("NotNearMasterTrigger::needCheck() ||", cadence)
        self.assertIn("GroundFollowCatchUpNeeded(", cadence)
        catch_up = active.index("GroundFollowCatchUpNeeded(")
        self.assertLess(active.index("IsFollowDrinkHold("), catch_up)
        self.assertLess(catch_up, active.index("NotNearMasterTrigger::IsActive()"))
        self.assertLess(catch_up, active.index("FormationStationOwns("))
        urgent = TRIGGERS.split("class OutOfFreeMoveRangeTrigger", 1)[1]
        self.assertIn('return !AI_VALUE(bool, "can free move");', urgent)
        self.assertNotIn("GroundFollowCatchUpNeeded(", urgent)

    def test_ground_stall_shares_the_refusal_retry(self):
        rescue = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        self.assertIn("RecoverPlayerFollow(followTarget, &destination)", rescue)
        self.assertIn("!ground && !watch.WalkDue(nowMs)", rescue)
        self.assertNotIn("GroundNoticeDue(", rescue)
        self.assertNotIn("TryRecordedFollowWalk(", MOVE)
        retry = body(POLICY, "struct FollowRefusalRetry")
        self.assertIn("now - checkedMs >= kFollowRefusalRetryMs", retry)
        self.assertIn("dx * dx + dy * dy + dz * dz >= 1.0f", retry)
        self.assertIn("now - *sinceMs >= 10000u", retry)
        self.assertIn("kFollowRefusalRetryMs = 2000u", POLICY)
        self.assertIn("followRefusal.WakeDue(", body(MOVE, "bool ai::UpdatePlayerFollowWalk("))
        move_to = body(MOVE, "bool MovementAction::MoveTo2(")
        self.assertIn("!recheckRecordedRoute && ai::ShaftRefusalActive(", move_to)

    def test_a_running_bot_may_run_out_two_yards_when_it_stops(self):
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        stop = dispatch.index("mm.Update(0); // Idle initialization calls StopMoving.")
        left = dispatch.index("WalkStartLeft(bot, pointPath.front())", stop)
        again = dispatch.index("GroundWalkSupported(bot, groundTrail", left)
        self.assertLess(again, dispatch.index("init.Launch()", stop))
        # Both the recorded descent and the sampled mesh route need the exact checked start.
        exact = re.findall(r"[^\n]*pointPath\.front\(\)\)\.squaredLength\(\) > 0\.0f", dispatch)
        self.assertEqual(len(exact), 1)
        self.assertRegex(dispatch, r"\(recordedRunFollow \|\| repair \|\| followLanding \|\| refusedPrefix\) \?\s*" +
                         re.escape(exact[0].strip()))

    def test_a_mounted_bot_far_behind_still_gets_the_older_walk(self):
        self.assertIn("!bot->IsMounted()", body(MOVE, "static bool CanJudgeFollowDetour("))
        rescue = body(FOLLOW, "bool FollowAction::RescueStalledDungeonFollow(")
        ground = rescue[rescue.index("    if (ground)\n"):]
        self.assertRegex(ground, r"RecoverPlayerFollow\(followTarget, &destination\);\s*if \(recovered\)\s*\{"
                                 r"[^{}]*return true;\s*\}\s*\}\s*auto const doorRead")
        self.assertLess(ground.index("MoveTo2(destination"), ground.index("if (ground && moved)"))

    def test_a_leader_who_runs_ahead_does_not_make_the_follow_stalled(self):
        needed = body(MOVE, "bool ai::GroundFollowCatchUpNeeded(")
        self.assertIn("watch.goalAway - bot->GetExactDist(watch.goalX, watch.goalY, watch.goalZ)", needed)
        self.assertIn("ObserveGround(now, distance, dz, held, advanced, playerLed)", needed)

    def test_deck_walks_check_the_launch_start(self):
        for name, check, launch in (
            ("bool MovementAction::LaunchLandWalk(", "GroundWalkSupported(", "init.Launch()"),
            ("bool MovementAction::DispatchMovement(", "GroundWalkSupported(", "init.Launch()"),
            ("static bool SwapFollowDetour(", "GroundWalkSupported(", "init.Launch()"),
            ("bool ai::RunDoorPoint(", "PlayerGroundRouteBlocked(", "init.Launch()"),
            ("bool MovementAction::GuardedFollow(", "GroundCoreStartBlocked(", "MoveFollow("),
            ("bool MovementAction::GuardedChase(", "GroundCoreStartBlocked(", "MoveChase("),
        ):
            with self.subTest(name=name):
                route = body(MOVE, name)
                self.assertIn(check, route)
                self.assertLess(route.index(check), route.index(launch))
        dispatch = body(MOVE, "bool MovementAction::DispatchMovement(")
        self.assertIn("if (fixedSpline || approachingDoor || groundLeader)", dispatch)
        land = body(MOVE, "bool MovementAction::LaunchLandWalk(")
        self.assertIn("if (replacement || groundLeader)", land)
        mesh = body(MOVE, "std::optional<bool> PrepareMeshHoleWalk(")
        self.assertLess(mesh.index("ai::OwnerRunRole::BotLed"), mesh.index("MeshHoleEscape("))
        escape = body(MOVE, "std::optional<bool> MeshHoleEscape(")
        self.assertLess(escape.index("if (floor(p) < p.z - 1.0f)"), escape.index("init.Launch()"))
        for role in ("ReachMeleeAction", "ReachSpellAction", "ReachPartyMemberToHealAction"):
            reach = REACH_H.split("class " + role, 1)[1].split("\n    class ", 1)[0]
            self.assertIn("ReachTargetAction::ExecuteReach(event)", reach)
        leader = body(FOLLOW, "bool ReachLeaderFightAction::Execute(")
        self.assertLess(leader.index("MoveTo2("), leader.index("RecoverPlayerFollow("))
        self.assertIn("FirstGroundDeparture(", body(GROUND, "int32 GroundWalkBlockedAt("))
        self.assertIn("GroundCoreStartBlocked(", body(MOVE, "bool ai::UpdatePlayerFollowWalk("))
        self.assertIn("GroundCoreStartBlocked(", body(MANAGER, "void BotMgr::CheckBasicFollowWalk("))
        self.assertLess(body(MANAGER, "void BotMgr::Think(").index("GroundCoreStartBlocked("),
                        body(MANAGER, "void BotMgr::Think(").index("MoveChase("))

    def test_off_mesh_player_follow_can_walk_part_way(self):
        player = (-37.1, -580.1, 29.5)
        for start in ((18.4, -593.4, 30.5), (14.7, -592.2, 30.0)):
            self.assertGreater(math.dist(start, player), limit(TRAIL, "kOwnerGapHopYd"))
        walk = body(MOVE, "MovementAction::TryFollowFromOffMesh(")
        self.assertIn("GroundCrossingEnd(", walk)
        self.assertIn("TryFollowFromOffMesh(", body(MOVE, "MovementAction::RecoverPlayerFollow("))

    def test_the_ground_stop_checks_for_run_out_below_the_floor(self):
        stop = body(AI, "void PlayerbotAI::StopMoving(")
        self.assertIn("StopPlayerGroundWalk(", stop)
        stopped = body(GROUND, "bool StopGroundWalk(")
        self.assertLess(stopped.index("GroundStopFloor("), stopped.index("stop();"))
        self.assertLess(stopped.index("stop();"), stopped.index("GroundStopBelowFloor("))

    def test_stratholme_refusal_uses_one_order_and_clock(self):
        tank = (3517.1, -3405.9, 134.1)
        stopped = (3519.4, -3403.8, 134.0)
        guides = ((3512.0, -3401.0, 134.8), (3511.1, -3400.0, 134.6),
                  (3514.8, -3403.1, 134.2), (3510.9, -3400.6, 134.6))
        goals = ((3549.5, -3378.7, 133.0), (3554.8, -3384.6, 133.4), (3549.0, -3386.3, 133.2))
        for start in (tank, stopped):
            self.assertTrue(all(math.dist(start, p) < limit(TRAIL, "kFollowTrailJoinYd") for p in guides))
        for goal in goals:
            self.assertGreater(math.dist(stopped, goal), limit(POLICY, "kFollowDetourSpotYd"))
            self.assertLess(abs(stopped[2] - goal[2]), limit(POLICY, "kGroundWalkCheckDz"))
        recover = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertLess(recover.index("followRefusal.ProbeDue("), recover.index("FollowWalkTrail("))
        self.assertLess(recover.index("FollowWalkTrail("), recover.index("GetRecentFollowTrail("))
        self.assertLess(recover.index("GetRecentFollowTrail("), recover.index("TryFollowStartAside("))
        self.assertLess(recover.index("followRefusal.CanTell("), recover.index("I cannot find a safe way"))
        self.assertNotIn("GroundNoticeDue", FOLLOW)
        self.assertNotIn("gapRetryMs", MOVE)

    def test_follow_recovery_checks_the_final_line_and_records_only_in_player_led_dungeons(self):
        route = body(MOVE, "static bool FollowRouteClear(")
        for check in ("GroundWalkSupported(", "PathCrossesExit(", "PlayerDungeonFollowRouteBlocked(",
                      "RunWalkDoorVetoed(", "SideRoomRouteRefused(", "LedgeHoldRouteRefused(", "HealSightWalkWakes("):
            self.assertIn(check, route)
        recover = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertLess(recover.index("FollowRouteClear("), recover.index("TryFollowStartAside("))
        aside = body(MOVE, "bool MovementAction::TryFollowStartAside(")
        self.assertIn("{2.0f, 5.0f}", aside)
        self.assertIn("LaunchFollowRecovery(", aside)
        launch = body(MOVE, "bool MovementAction::LaunchFollowRecovery(")
        self.assertIn("FollowGroundLineClear(", launch)
        self.assertIn("savedGuard(launched)", launch)
        self.assertIn("dispatchLaunched", launch)
        record = body(AI, "void PlayerbotAI::UpdateOwnTrail(")
        appending = record[:record.index("TrailRecord(recentFollowTrail,")]
        for check in ("IsNonRaidDungeon()", "group->GetLeaderGUID()", "IsRealPlayer(", "OwnerRunRole::BotLed"):
            self.assertIn(check, appending)

    def test_gnomeregan_follow_recovers_from_the_unmeshed_start(self):
        arrival = (-329.1, -3.2, -152.9)
        tank_start = (-328.6, -2.0, -152.3)
        player_steps = ((-331.9, -1.0, -152.8), (-334.6, 1.1, -152.7), (-340.9, 6.0, -152.3))
        self.assertLess(math.dist(arrival, tank_start), 2)

        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertIn("TryFollowFromOffMesh(", follow)
        self.assertLess(follow.index("FollowOwnerSteps("), follow.index("TryFollowFromOffMesh("))
        # A healer on his way back after a death takes the legs first; for everybody else the start off the mesh comes first.
        self.assertIn("if (returning && FollowOwnerLegs(followTarget, moved))", follow)
        self.assertLess(follow.index("TryFollowFromOffMesh("),
                        follow.index("if (!returning && !refusedWalk && FollowOwnerLegs("))
        recovery = body(MOVE, "MovementAction::TryFollowFromOffMesh(")
        walk_range = limit(recovery, "range")
        self.assertEqual(walk_range, 15)
        self.assertTrue(all(math.dist(arrival, step) <= walk_range for step in player_steps))
        self.assertIn("GroundFollowLeader(", recovery)
        for check in (r"\bai::GroundFollowOnFoot\(leader\)", r"\bGroundCrossingLineClear\("):
            with self.subTest(check=check):
                self.assertRegex(recovery, check)
        self.assertIn("bot->IsInCombat()", recovery)
        self.assertIn("leader->IsInCombat()", recovery)
        self.assertIn("PathTurnPointOnMesh(bot, meshStart)", recovery)
        self.assertLess(recovery.index("getPathStepFrom("), recovery.index("FollowWalkTrail("))
        self.assertLess(recovery.index("FollowWalkTrail("), recovery.index("queryPolygons("))
        self.assertLess(recovery.index("std::sort(points.begin()"), recovery.index("std::any_of(points.begin()"))
        self.assertIn("rim.empty() ? std::vector<WorldPosition>{start, end}", recovery)
        self.assertNotIn("Teleport", recovery)
        for check in ("GroundWalkSupported(", "directFollowerSplineId"):
            self.assertIn(check, recovery)
        crossing = body(GROUND, "bool GroundCrossingLineClear(")
        for check in ("GroundCrossingFloor(", "GetLiquidStatus(", "FindClosedDoorOnSegment(",
                      "0.5f", "GetCollisionHeight()"):
            self.assertIn(check, crossing)

    def assert_combat_drop_braked(self, samples):
        drop = limit(POLICY, "kGroundWalkCheckDz")
        self.assertTrue(all(start[2] - end[2] < drop for start, end in zip(samples, samples[1:])))
        self.assertGreater(samples[0][2] - samples[-1][2], drop)
        guard = body(MOVE, "bool ai::BrakePlayerGroundWalk(")
        self.assertIn("GroundWalkLeader(ai, bot)", guard)
        self.assertLess(guard.index("GroundSplineBlockedAt("), guard.index("BrakeGroundFollow("))
        self.assertIn("NoteGroundFightBlocked(", guard)

    def test_rogue_combat_reach_brakes_the_deck_drop(self):
        self.assert_combat_drop_braked((
            (22.1, -589.3, 31.6), (21.3, -589.1, 29.3), (21.2, -588.9, 26.6), (21.2, -588.7, 24.2),
        ))
        self.assertIn("groundFight", body(REACH_H, "bool Execute(Event& event) final"))

    def test_tank_native_chase_brakes_the_deck_drop(self):
        self.assert_combat_drop_braked((
            (24.0, -589.5, 31.7), (24.4, -589.4, 30.4), (24.3, -589.2, 27.6), (24.1, -589.1, 24.8),
        ))
        guard = body(MOVE, "bool ai::BrakePlayerGroundWalk(")
        self.assertIn("CHASE_MOTION_TYPE", guard)
        self.assertIn("GetChaseTarget(bot)", guard)

    def test_all_player_led_walks_use_the_same_check(self):
        leader = body(MOVE, "static Player* GroundWalkLeader(")
        for requirement in ("IsDungeon()", "IsRaid()", "IsRealPlayer(player)", "OwnerRunRole::BotLed"):
            self.assertIn(requirement, leader)
        for mover in ("bool MovementAction::DispatchMovement(", "bool MovementAction::LaunchLandWalk("):
            launch = body(MOVE, mover)
            self.assertIn("GroundWalkLeader(", launch)
            self.assertIn("GroundWalkSupported(", launch)
        self.assertIn("PlayerGroundRouteBlocked(", body(MOVE, "bool ai::RunDoorPoint("))
        self.assertIn("followed == leader", body(MOVE, "bool ai::BrakePlayerGroundWalk("))
        basic = body(MANAGER, "void BotMgr::CheckBasicFollowWalk(")
        self.assertIn("wasFollowing ? &guard.trail : nullptr", basic)
        self.assertIn("guard.blockedEnemy = enemy->GetGUID()", basic)
        moving = body(GROUND, "inline bool GroundFollowMoving(")
        for exemption in ("isFalling()", "UNIT_STATE_JUMPING", "UNIT_STATE_CHARGING", "EFFECT_MOTION_TYPE"):
            self.assertIn(exemption, moving)

    def test_combat_recovery_hops_then_switches_or_returns_to_player(self):
        recovery = body(MOVE, "bool MovementAction::RecoverGroundFight(")
        self.assertIn("GroundFightHopTarget(bot, target)", recovery)
        self.assertIn("kOwnerGapHopYd", body(GROUND, "inline bool GroundFightHopTarget("))
        retarget = recovery.index("AttackGroundFightTarget(leader, other)")
        self.assertLess(recovery.index("TryGroundGapHop("), retarget)
        self.assertLess(retarget, recovery.index("Follow(leader)"))
        self.assertNotIn("StepDownOffLedge(", recovery)
        self.assertIn("kGroundFightRetryMs = kFollowRefusalRetryMs", POLICY)
        guard = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        self.assertIn("fight.retry.Due(now, GroundFollowPoint(bot), GroundFollowPoint(retryTarget))", guard)
        self.assertIn("return retryDue;", guard)

    def test_twenty_short_follow_starts_preserve_deck_height(self):
        brake = body(GROUND, "uint32 BrakeGroundFollow(")
        floor_check = "GroundStopFloor" if "GroundStopFloor(" in brake else "GroundFollowFloor"
        floor = body(GROUND, f"inline bool {floor_check}(")
        tolerance = float(re.search(r"(?:\*?height <= z \+ |std::fabs\(height - z\) <= )([\d.]+)f", floor)[1])
        deck = z = 26.8
        for _ in range(20):
            previous = z
            z -= 0.28
            if deck > z + tolerance and deck <= previous + tolerance:
                z = previous
        self.assertEqual(z, deck)
        self.assertLess(brake.index("LastGroundWalkPoint("), brake.index("stop();"))
        self.assertLess(brake.index("stop();"), brake.index("NearTeleportTo("))
        stop = body(AI, "void PlayerbotAI::StopMoving(")
        self.assertLess(stop.index("BrakePlayerGroundWalk("), stop.index("bot->StopMoving()"))

    def test_follow_retry_is_held_before_native_launch(self):
        brake = body(MOVE, "bool ai::BrakePlayerGroundWalk(")
        self.assertIn("move.gapBlockedMs = now", brake)
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        self.assertLess(follow.index("kGroundFightRetryMs"), follow.index("MoveFollow("))
        basic = body(MANAGER, "void BotMgr::Think(")
        self.assertLess(basic.index("blockedFollowMs"), basic.index("MoveFollow("))

    def test_height_difference_checks_the_route_before_chase(self):
        route = body(GROUND, "inline bool GroundFightNeedsPath(")
        self.assertIn("std::fabs(", route)
        self.assertIn("> kGroundWalkCheckDz", route)
        guard = body(MOVE, "bool ai::GroundFightApproachBlocked(")
        self.assertIn("GroundFightNeedsPath(", guard)
        self.assertIn("GroundFightReachable(", guard)
        self.assertIn("NoteGroundFightBlocked(", guard)
        self.assertIn("GroundFightApproachBlocked(ai, target)", body(REACH_H, "bool Execute(Event& event) final"))
        chase = body(MOVE, "bool MovementAction::GuardedChase(")
        self.assertLess(chase.index("GroundFightApproachBlocked("), chase.index("MoveChase("))
        basic = body(MANAGER, "void BotMgr::Think(")
        self.assertLess(basic.index("GroundFightReachable(me, target"), basic.index("MoveChase("))
        recovery = body(MOVE, "bool MovementAction::RecoverGroundFight(")
        self.assertIn("!melee && bot->IsWithinLOSInMap(target", recovery)

    def test_lbrs_melee_checks_the_plank_and_the_gap_at_equal_height(self):
        start = (-64.0, -318.3, 71.3)
        guard = body(MOVE, "bool ai::GroundFightApproachBlocked(")
        for target, crosses_gap in (((-62.8, -318.3, 29.0), True),
                                    ((-61.0, -318.3, 71.3), True),
                                    ((-63.5, -318.3, 71.3), False)):
            with self.subTest(target=target):
                samples = math.ceil(math.dist(start, target))
                points = [tuple(a + (b - a) * i / samples for a, b in zip(start, target))
                          for i in range(samples + 1)]
                self.assertEqual(any(-63.0 < x < -61.5 or z < 70.3 for x, _, z in points), crosses_gap)
                self.assertIn("!GroundCrossingLineClear(", guard)
                self.assertIn("!meleeFloor && GroundDropLeader(ai, bot)", guard)
        path = body(GROUND, "inline bool GroundFightReachable(")
        self.assertIn("!requirePath && bot->IsWithinMeleeRange(target)", path)
        self.assertIn("path.GetPathType() == PATHFIND_NORMAL && endGap <= (requirePath ? 1.0f", path)
        self.assertIn("!requirePath || bot->GetExactDist(start.x, start.y, start.z) <= 1.0f", path)
        chase = body(MOVE, "bool MovementAction::ChaseTo(")
        gate = "GroundFightApproachBlocked(ai, orderedUnit, true)"
        self.assertIn(gate, chase)
        self.assertLess(chase.index(gate), chase.index("return MoveTo("))
        self.assertIn("GroundFightApproachBlocked(ai, groundFightTarget, true)", body(MOVE, "bool MovementAction::MoveTo2("))

    def test_lbrs_off_floor_recovery_runs_before_combat_or_follow_retries(self):
        feet = (20.1, -588.7, 29.0)
        lower_floor = (16.0, -585.0, -17.7)
        self.assertGreater(feet[2] - lower_floor[2], 3.0)
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        recovery = update[update.index("if (dungeonLeader && GroundStopOnFoot(bot))"):
                          update.index("if (ledgeFoot &&")]
        self.assertIn("GroundFloorMissing(ai, bot, false)", recovery)
        self.assertIn("footing.anchor.last", recovery)
        self.assertIn("footing.instanceId != bot->GetInstanceId()", body(MOVE, "static bool GroundFloorMissing("))
        self.assertLess(recovery.index("StopMoving(false)"), recovery.index("NearTeleportTo("))
        self.assertIn("move.BlockFollow(dungeonLeader->GetGUID(), false, now)", recovery)
        self.assertNotIn("IsInCombat()", recovery)
        self.assertEqual(limit((ROOT / "ai/playerbot/policy/combat/LedgeHoldPolicy.h").read_text(),
                               "kLedgeHoldFloorBelowYd"), 3.0)
        for signature in ("GuardedFollow", "LaunchLandWalk", "DispatchMovement", "StepDownOffLedge"):
            self.assertRegex(body(MOVE, f"bool MovementAction::{signature}("), r"GroundFloorMissing\((ai|botAi), bot\)")

    def test_lbrs_repair_leaves_recorded_walks_and_bot_led_runs_alone(self):
        scope = body(MOVE, "static Player* PlayerDungeonGroundLeader(")
        for check in ("IsNonRaidDungeon()", "isRaidGroup()", "GetMembersCount() <= 5",
                      "GroundWalkLeader(ai, bot, true, ledge)"):
            self.assertIn(check, scope)
        self.assertIn("!= ai::OwnerRunRole::BotLed", body(MOVE, "static Player* GroundWalkLeader("))
        recovery = body(MOVE, "static bool GroundFloorMissing(")
        for check in ("move.followGroundTrailSpline", "move.gapDropSpline", "GroundSplineOnMapLink(", "GroundStopOnFoot("):
            self.assertIn(check, recovery)

    def test_footing_recovery_can_walk_the_trail_beyond_the_short_landing(self):
        walk = body(MOVE, "bool MovementAction::TryFollowGroundTrail(")
        self.assertNotRegex(walk, r"else if \(recoverFooting\)\s*return false;")
        self.assertLess(walk.index("if (shortLanding)"), walk.index("FollowGroundTrailWalk("))

    def test_each_footing_return_traces_its_origin_destination_and_reason(self):
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        trace_start = 'std::string const detail = "from "'
        self.assertIn(trace_start, update)
        trace = update[update.index(trace_start):update.index("bot->NearTeleportTo(safe.x")]
        for check in ("from.x", "from.y", "from.z", "safe.x, safe.y, safe.z", "longWay", "kFollowFootingRescue"):
            self.assertIn(check, trace)
        records = (ROOT / "runtime/RunTraceRecords.h").read_text()
        self.assertRegex(body(records, "inline uint32_t FollowPlaceIntervalMs("),
                         r"if \(why == kFollowFootingRescue\)\s*return 0;")

    def test_thorn_bridge_between_legs_and_during_combat_uses_recorded_support(self):
        deck = (2064.6, 1557.3, 81.1)
        for seconds, point in ((0, deck), (5, deck), (5, (2066.6, 1557.8, 81.5))):
            with self.subTest(seconds=seconds, point=point):
                self.assertLessEqual(math.dist(deck[:2], point[:2]), 3.0)
                self.assertLessEqual(abs(deck[2] - point[2]), limit(TRAIL, "kGroundTrailHeightYd"))
        support = body(TRAIL, "inline TrailStep const* GroundTrailSupport(")
        self.assertIn("!step.jump", support)
        self.assertIn("std::hypot(step.x - point.x, step.y - point.y) <= kTrailStepYd", support)
        missing = body(MOVE, "static bool GroundFloorMissing(")
        self.assertLess(missing.index("GroundTrailSupports("), missing.index("LedgeHoldFloorBelow("))
        approach = body(MOVE, "bool ai::GroundFightApproachBlocked(")
        self.assertIn("FollowWalkTrail(ai, bot, leader)", approach)
        self.assertIn("GroundTrailSupports(trail, {p.x, p.y, p.z})", body(GROUND, "bool GroundCrossingLineClear("))

    def test_plank_height_loss_uses_the_saved_height_without_waiting(self):
        start_z = 71.3
        allowed = limit(TRAIL, "kGroundTrailHeightYd")
        self.assertEqual(allowed, 1.5)
        self.assertEqual(next(z for z in (71.3, 70.8, 69.6, 67.1) if start_z - z > allowed), 69.6)
        self.assertGreater(69.6 - 44.9, 3.0)
        self.assertGreater(30.7 - 29.0, allowed)
        missing = body(MOVE, "static bool GroundFloorMissing(")
        self.assertIn("footing.anchor.last->z - feet.z <= ai::kGroundTrailHeightYd", missing)
        self.assertIn("move.gapDropSpline", missing)
        self.assertIn("isFalling()", missing)

    def test_sinking_sideways_returns_to_the_recorded_plank_once(self):
        plank = (0, 0, 71.3)
        feet = ((0, 0, 71.3), (2, 0, 70.8), (2.4, 0, 69.6), (2.8, 0, 67.1))
        remember = body(MOVE, "static ai::GroundStopAnchor<ai::TrailStep>* PlayerGroundStopAnchor(")
        self.assertRegex(remember, r"if \(GroundTrailWalkArrived\(bot, move\)\)\s*\{\s*footing.anchor = \{feet, false\}")
        anchor = plank
        returns = []
        for tick, point in enumerate(feet):
            if returns:
                point = returns[-1][1]
            drop = anchor[2] - point[2]
            if drop > limit(TRAIL, "kGroundTrailHeightYd"):
                returns.append((tick, anchor))
            elif math.dist(point[:2], plank[:2]) <= 3 and abs(point[2] - plank[2]) <= 1.5:
                anchor = plank
        self.assertEqual(returns, [(2, plank)])
        self.assertIn("footing.anchor = {*step, false}", remember)

    def test_descending_recorded_walk_finishes_each_leg_without_a_floor_map(self):
        start, end = (0, 0, 10), (14, 0, 3)
        distance = math.dist(start, end)
        piece = limit(TRAIL, "kFollowGroundTrailPieceYd")
        missing = body(MOVE, "static bool GroundFloorMissing(")
        arrived = "GroundTrailWalkArrived(bot, move)" in missing
        anchor = start
        bot = start
        for walked in (piece, 2 * piece, distance):
            destination = tuple(a + (b - a) * walked / distance for a, b in zip(start, end))
            near_sample = any(math.dist(destination[:2], sample[:2]) <= 3 and abs(destination[2] - sample[2]) <= 1.5
                              for sample in (start, end))
            lost_floor = anchor[2] - destination[2] > 1.5 and not near_sample
            self.assertGreater(destination[0], bot[0])
            bot = anchor if lost_floor and not arrived else destination
            self.assertEqual(bot, destination)
        self.assertEqual(bot, end)
        arrival = body(MOVE, "static bool GroundTrailWalkArrived(")
        for check in ("followGroundTrailSpline", "Finalized()", "FinalDestination()", "GetExactDist("):
            self.assertIn(check, arrival)

    def test_normal_walk_endpoint_on_a_deck_needs_proven_footing_to_anchor(self):
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        end = update[update.index("GroundFloorMissing("):update.index("auto& fight = move.groundFight")]
        self.assertIn("Finalized()", end)
        self.assertNotIn("footing.anchor = {GroundFollowPoint(bot)", end)
        self.assertLess(end.index("NearTeleportTo("), end.index("RestorePlayerGroundWalk(ai)"))
        restore = body(GROUND, "inline bool RestoreGroundStop(")
        self.assertIn("anchor.Remember(feet, support)", restore)
        self.assertIn("GroundAnchorFloor(mesh, feet)", restore)

    def test_floor_above_feet_and_stalled_recovery_keep_the_old_rescue_available(self):
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        rescue = update[update.index("if (GroundFloorMissing("):update.index("auto& fight = move.groundFight")]
        self.assertEqual(limit(rescue, "kShortFootingReturnYd"), 8.0)
        self.assertIn("GroundWalkDistance(from, safe) > kShortFootingReturnYd", rescue)
        self.assertRegex(rescue, r"if \(auto const floor = mesh\(from\); floor && \*floor <= from\.z")
        self.assertEqual(rescue.count("footing.anchor = {};"), 1)
        self.assertNotIn("DungeonFollowFloorReaches(", rescue)
        self.assertRegex(rescue, r"!recovering && .*\n\s*MovementAction.*TryFollowGroundTrail.*\n\s*\{\s*"
                                 r"footing\.recoveryProgress = from;\s*footing\.recoveryProgressMs = now;")
        self.assertRegex(update, r"if \(GroundWalkDistance\(footing\.recoveryProgress, from\) >= 0\.5f\)\s*\{\s*"
                                 r"footing\.recoveryProgress = from;\s*footing\.recoveryProgressMs = now;")
        self.assertRegex(update, r"if \(now - \*footing\.recoveryProgressMs >= kDungeonFollowStallMs\)\s+"
                                 r"move\.followGroundTrailSpline\.reset\(\);\s*\}\s*if \(GroundFloorMissing\(")
        self.assertIn("NearTeleportTo(safe.x, safe.y, safe.z", rescue)
        anchor = body(MOVE, "static ai::GroundStopAnchor<ai::TrailStep>* PlayerGroundStopAnchor(")
        self.assertRegex(anchor, r"footing\.recoveryProgressMs && !GroundTrailWalkArrived\(bot, move\)\)\s+return nullptr;")

    def test_capped_footing_returns_let_the_follower_follow_again(self):
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        rescue = update[update.index("if (GroundFloorMissing("):]
        rescue = rescue[:rescue.index("if (spline.Finalized() || move.followGroundTrailSpline != id)")]
        gate = rescue.index("if (!footing.olderReturn || now - *footing.olderReturn >= 30000)")
        self.assertLess(gate, rescue.index("ai->StopMoving(false)"))
        self.assertLess(gate, rescue.index("move.BlockFollow(dungeonLeader->GetGUID(), false, now)"))
        self.assertLess(rescue.index("ai->StopMoving(false)"), rescue.index("NearTeleportTo("))
        self.assertNotIn("footing.anchor", rescue[gate:])
        self.assertRegex(rescue[gate:], r"NearTeleportTo\(safe\.x, safe\.y, safe\.z, bot->GetOrientation\(\)\);\s*"
                                      r"return true;\s*\}\s*return false;")

    def test_the_capped_return_wait_lets_follow_and_chase_walk_on_floor(self):
        # During the 30 s wait after two returns the safe point stays set; movement gates let the bot walk while its
        # path has floor support, while the follow-walk update still detects the missing floor and tries the trail.
        missing = body(MOVE, "static bool GroundFloorMissing(")
        self.assertIn("bool allowWalkDuringReturn = true", missing)
        self.assertRegex(missing, r"if \(allowWalkDuringReturn && footing\.olderReturn &&\s*"
                                  r"WorldTimer::getMSTime\(\) - \*footing\.olderReturn < 30000\)\s+return false;")
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        self.assertIn("GroundFloorMissing(ai, bot, false)", update)
        for signature in ("GuardedFollow", "GuardedChase", "DispatchMovement"):
            with self.subTest(signature=signature):
                step = body(MOVE, f"bool MovementAction::{signature}(")
                self.assertRegex(step, r"GroundFloorMissing\((ai|botAi), bot\)")

    def test_running_chase_is_checked_before_waiting_for_the_next_action(self):
        start, enemy = (-63.0, -318.2, 71.3), (-60.0, -320.7, 72.0)
        self.assertLess(abs(start[2] - enemy[2]), 1.5)
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        self.assertIn("GroundFightApproachBlocked(ai, chaseTarget, true)", update)
        chase = body(MOVE, "bool MovementAction::GuardedChase(")
        self.assertLess(chase.index("GroundFightApproachBlocked(ai, target, true)"), chase.index("MoveChase("))

    def test_recorded_drops_need_ground_in_both_directions(self):
        drop = limit(POLICY, "kGroundWalkCheckDz")
        self.assertEqual(drop, 6.0)
        for samples in DECK_DROPS:
            for start, end in zip(samples, samples[1:]):
                self.assertGreater(abs(end[2] - start[2]), drop)
        update = body(MOVE, "bool ai::UpdatePlayerFollowWalk(")
        guard = body(MOVE, "bool ai::BrakePlayerGroundWalk(")
        self.assertIn("_currentSplineIdx()", guard)
        self.assertIn("kGroundWalkCheckMs = 300u", POLICY)
        self.assertIn("gapRead.Due(", update)
        self.assertIn("BrakePlayerGroundWalk(ai, true)", update)
        self.assertLess(guard.index("GroundSplineBlockedAt("), guard.index("StopMoving(false)"))
        self.assertIn("UpdatePlayerFollowWalk(this)", body(AI, "void PlayerbotAI::UpdateAI("))
        self.assertIn("GroundSplineBlockedAt(", body(MANAGER, "void BotMgr::CheckBasicFollowWalk("))
        for name in ("bool MovementAction::DispatchMovement(", "bool MovementAction::LaunchLandWalk("):
            self.assertIn("GroundWalkSupported(", body(MOVE, name))

    def test_flat_ground_keeps_native_follow(self):
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        self.assertIn("MoveFollow(", follow)
        self.assertNotIn("CheckedPlayerFollow", follow)
        self.assertNotIn("getPathStepFrom(", body(MOVE, "bool ai::UpdatePlayerFollowWalk("))
        self.assertLess(POLICY.index("std::fabs(dz) <= kGroundWalkCheckDz"), POLICY.index("!floor(ax +"))
        fallback = body(MANAGER, "void BotMgr::Think(")
        self.assertIn("MoveFollow(", fallback)
        self.assertNotIn("basicGroundFollowMs", fallback)

    def test_same_floor_hop_uses_the_dungeon_trail_with_steps_off(self):
        hop = limit(TRAIL, "kOwnerGapHopYd")
        self.assertEqual(hop, 15.0)
        before, after = (10.1, -590.9, 30.7), (22.2, -582.9, 30.9)
        self.assertLess(math.dist(before, after), hop)
        follow_hop = body(MOVE, "bool MovementAction::TryPlayerFollowGapHop(")
        self.assertIn("TryGroundGapHop(leader, leader)", follow_hop)
        cross = body(MOVE, "bool MovementAction::TryGroundGapHop(")
        self.assertNotIn("sPlayerbotAIConfig.followOwnerSteps", cross)
        self.assertIn("OwnerGapLanding(", cross)
        self.assertIn("MoveTo2(", cross)
        record = body(AI, "void PlayerbotAI::UpdateOwnerSteps(")
        self.assertIn("TrimOwnerGapTrail(", record)
        self.assertIn("recordSteps = stepsOn || gapTrail", record)
        self.assertIn("if (stepsOn &&", record)

    def test_player_drop_stays_available(self):
        guard = body(GROUND, "int32 GroundWalkBlockedAt(")
        self.assertIn("OwnerTrailFollowsDrop(", guard)
        self.assertIn("followsDown", body(MOVE, "bool MovementAction::StepDownOffLedge("))

    def test_four_yard_floor_without_trail_uses_the_ledge_step(self):
        self.assertLessEqual(limit(LEDGE, "kLedgeStepMinDrop"), 4.0)
        self.assertGreaterEqual(limit(LEDGE, "kLedgeStepMaxDrop"), 4.0)
        step = body(MOVE, "bool MovementAction::StepDownOffLedge(")
        self.assertIn("bool const ledge = UseLedgeStepDown(", step)
        self.assertIn("result.normal = static_cast<uint32>(probe.GetPathType()) == PATHFIND_NORMAL;", step)
        recover = body(MOVE, "std::optional<bool> MovementAction::RecoverPlayerFollow(")
        self.assertLess(recover.index("TryPlayerFollowGapHop(leader)"), recover.index("StepDownOffLedge("))
        self.assertLess(recover.index("StepDownOffLedge("), recover.index("movement.followRefusal.CanTell("))
        self.assertLess(step.index("(*recoveryGuard)(legs)"), step.index("init.MovebyPath(legs)"))
        self.assertIn("from.z - choice.point.z > ai::kGroundWalkCheckDz", step)
        self.assertNotIn("gapWaitSaid", body(AI, "void PlayerbotAI::UpdateOwnerSteps(").split("if (catchUpOn)", 1)[1])

    def test_ledge_step_cannot_reach_the_floor_below_the_deck(self):
        maximum = limit(LEDGE, "kLedgeStepMaxDrop")
        for start, end in DECK_DROPS:
            self.assertGreater(start[2] - end[2], maximum)
        selector = body(LEDGE, "inline LedgeStepDownChoice SelectLedgeStepDownPoint(")
        candidate_check = selector.index("!IsLedgeStepDownPoint(bot, candidate)")
        self.assertLess(candidate_check, selector.index("pathFromLanding(candidate)"))
        self.assertIn("drop <= kLedgeStepMaxDrop", body(LEDGE, "inline bool IsLedgeStepDownPoint("))

    def test_drop_permission_uses_the_latest_drop_after_the_player_runs_upslope(self):
        match = body(TRAIL, "inline bool OwnerTrailFollowsDrop(")
        self.assertNotIn("owner.z", match)
        self.assertIn("return closeToStep(from, takeoff) && closeToStep(to, landing);", match)
        step = body(MOVE, "bool MovementAction::StepDownOffLedge(")
        self.assertIn("ai::OwnerTrailFollowsDrop(", step)

    def test_floor_probe_sees_a_bulging_slope(self):
        floor = body(GROUND, "inline bool GroundFollowFloor(")
        offset, depth = map(float, re.search(r"z \+ ([\d.]+)f, ([\d.]+)f", floor).groups())
        tolerance = float(re.search(r"std::fabs\(height - z\) <= ([\d.]+)f", floor)[1])
        z = 10.0
        for height in (z + 1.75, z - 2.5):
            self.assertLessEqual(height, z + offset)
            self.assertGreaterEqual(height, z + offset - depth)
            self.assertLessEqual(abs(height - z), tolerance)
        self.assertEqual((offset, tolerance), (2.0, 2.5))

    def test_open_world_and_bot_led_runs_skip_the_guard(self):
        leader = body(MOVE, "Player* ai::GroundFollowLeader(")
        self.assertIn("IsDungeon()", leader)
        self.assertIn("OwnerRunRole::BotLed", leader)
        self.assertIn("GetGroup()", leader)
        self.assertIn("IsFalling()", leader)
        self.assertIn("GroundFollowOnFoot(bot)", leader)
        foot = body(GROUND, "bool GroundFollowOnFoot(")
        for bypass in ("GetTransport()", "MOVEMENTFLAG_SWIMMING"):
            self.assertIn(bypass, foot)
        self.assertNotIn("groundFollower", body(MOVE, "bool MovementAction::DispatchMovement(").split(
            "if (fixedSpline || approachingDoor", 1)[-1].split(")", 1)[0])

    def test_healer_can_take_a_complete_short_detour(self):
        self.assertEqual(limit(RAISE, "kPlayerPartyDetourYd"), 80.0)
        self.assertIn("kPlayerPartyDetourYd", body(REACH, "ai::RaiseWalkLeg ai::RaiseWalkLegFor("))
        self.assertIn("kPlayerPartyDetourYd", REACH_H)
        self.assertIn("ledge || playerDetour ? &nearestSegment", REACH_H)

    def test_razorfen_kraul_follow_detour_exceeds_both_limits(self):
        start = (2135, 1721, 51)
        spot = (2130, 1732, 52)
        lower_floor = ((2134, 1761, 46), (2133, 1782, 46))
        walked = math.dist(start, lower_floor[0]) + math.dist(*lower_floor)
        straight = math.dist(start, spot)
        self.assertEqual(limit(POLICY, "kFollowDetourSpotYd"), 25)
        self.assertEqual(limit(POLICY, "kFollowDetourRatio"), 2.5)
        self.assertEqual(limit(POLICY, "kFollowDetourExtraYd"), 20)
        self.assertLess(straight, 25)
        self.assertGreater(walked, straight * 2.5)
        self.assertGreater(walked - straight, 20)
        self.assertEqual(limit(POLICY, "kFollowDetourHoldYd"), 15)

    def test_follow_detour_reads_both_existing_routes(self):
        swap = body(MOVE, "static bool SwapFollowDetour(")
        self.assertIn("spline.getPoint(i)", swap)
        self.assertIn("FollowDetourReplacement(", swap)
        self.assertIn("SwapFollowDetour(", body(MOVE, "bool ai::UpdatePlayerFollowWalk("))
        for name in ("bool MovementAction::DispatchMovement(", "bool MovementAction::LaunchLandWalk("):
            launch = body(MOVE, name)
            self.assertLess(launch.index("FollowDetourReplacement("), launch.rindex("init.MovebyPath("))
        helper = body(MOVE, "static std::optional<Movement::PointsArray> FollowDetourReplacement(")
        for query in ("CalculatePath(", "getPathStepFrom(", "GetPathTo("):
            self.assertNotIn(query, helper)

    def test_short_ground_route_replaces_a_190_yard_detour_through_40_yards(self):
        owner_legs = body(FOLLOW, "bool FollowAction::FollowOwnerLegs(")
        replacement = body(MOVE, "static std::optional<Movement::PointsArray> FollowDetourReplacement(")
        self.assertIn("kPlayerFollowDetourSpotYd", owner_legs)
        self.assertIn("FollowDetourSpotLimit(bot)", replacement)
        self.assertIn("walked, spotLimit)", replacement)
        self.assertIn("distance > spotLimit", replacement)
        self.assertIn("straight <= spotLimit", body(POLICY, "inline bool IsFollowDetour("))
        bound = limit(POLICY, "kPlayerFollowDetourSpotYd")
        for distance in (26, 30, 40, 41):
            with self.subTest(distance=distance):
                height = (190 - distance) / 2
                detour = ((0, 0), (0, height), (distance, height), (distance, 0))
                walked = sum(math.dist(a, b) for a, b in zip(detour, detour[1:]))
                self.assertEqual(walked, 190)
                short = distance <= bound and walked > distance * limit(POLICY, "kFollowDetourRatio")
                route = [(min(x, distance), 0) for x in range(0, distance + 12, 12)] if short else detour
                self.assertEqual(route[-1], (distance, 0))
                self.assertEqual(sum(math.dist(a, b) for a, b in zip(route, route[1:])),
                                 distance if distance <= 40 else 190)

    def test_razorfen_kraul_follow_can_take_the_players_walk_to_the_lower_floor(self):
        bot = (2120.9, 1728.7, 52.9)
        player_start = (2130.6, 1730.1, 52.4)
        player_end = (2127, 1776, 46)
        detour = (2062, 1710, 59)
        healer_walk = ((2134, 1761, 46), (2133, 1782, 46))
        long_way = math.dist(bot, detour) + math.dist(detour, player_end)
        player_walk = math.dist(player_start, player_end)
        lower_walk = math.dist(bot, healer_walk[0]) + math.dist(*healer_walk)
        self.assertGreater(math.dist(bot, player_end), limit(POLICY, "kFollowDetourSpotYd"))
        leader_range = limit(TRAIL, "kFollowTrailLeaderYd")
        join_range = limit(TRAIL, "kFollowTrailJoinYd")
        ratio = limit(TRAIL, "kFollowTrailDetourRatio")
        self.assertEqual((leader_range, join_range, ratio), (80, 10, 2))
        self.assertLess(math.dist(bot, player_end), leader_range)
        self.assertLess(math.dist(bot, player_start), join_range)
        self.assertGreater(long_way, ratio * player_walk)
        self.assertLess(lower_walk, ratio * player_walk)

        helper = body(MOVE, "static std::optional<Movement::PointsArray> FollowDetourReplacement(")
        self.assertLess(helper.index("FollowTrailDetourJoin("), helper.index("IsFollowDetour("))
        swap = body(MOVE, "static bool SwapFollowDetour(")
        self.assertLess(swap.index("CanReadFollowTrail("), swap.index("FollowDetourReplacement("))
        move_to = body(MOVE, "bool MovementAction::MoveTo2(")
        self.assertIn("CanReadFollowTrail(bot, followLeader)", move_to)

    def test_follow_trail_keeps_one_recording_and_checks_the_walk(self):
        self.assertIn("kOwnerGapTrailYd = kFollowTrailLeaderYd;", TRAIL)
        join = body(TRAIL, "int FollowTrailDetourJoin(")
        for check in ("kFollowTrailJoinYd", "reachable(", ".jump", "walked > kFollowTrailDetourRatio * length"):
            self.assertIn(check, join)
        helper = body(MOVE, "static std::optional<Movement::PointsArray> FollowDetourReplacement(")
        self.assertIn("FollowWalkTrail(", helper)
        self.assertIn("FollowRouteClear(", helper)
        line = body(MOVE, "static bool FollowGroundLineClear(")
        for check in ("GroundFollowFloor(", "MapLineOfSight(", "TerrainLiquidStatus("):
            self.assertIn(check, line)

    def test_follow_detour_counts_the_walk_to_the_first_step(self):
        join = body(TRAIL, "int FollowTrailDetourJoin(")
        self.assertRegex(join, r"float length = nearest;\s*for")
        self.assertIn("walked > kFollowTrailDetourRatio * length", join)

    def test_the_ground_brake_never_stops_through_itself(self):
        # PlayerbotAI::StopMoving() asks the brake first: a plain StopMoving() or a detour swap in it would never return.
        brake = body(MOVE, "bool ai::BrakePlayerGroundWalk(")
        self.assertNotRegex(brake, r"StopMoving\(\s*\)")
        self.assertNotIn("SwapFollowDetour(", brake)
        self.assertNotIn("FollowDetourReplacement(", brake)

    def test_empty_detour_delays_the_same_core_follow(self):
        swap = body(MOVE, "static bool SwapFollowDetour(")
        self.assertRegex(swap, r"if \(replacement->empty\(\)\)\s*move\.BlockFollow\(followLeader->GetGUID\(\)\);")
        follow = body(MOVE, "bool MovementAction::GuardedFollow(")
        self.assertLess(follow.index("RecoverPlayerFollow(target, &spot)"), follow.index("MoveFollow("))
        self.assertIn("WalkStartLeft(bot, start)", swap)

    def test_follow_detour_tries_original_then_side_then_hold(self):
        helper = body(MOVE, "static std::optional<Movement::PointsArray> FollowDetourReplacement(")
        self.assertLess(helper.index("straightClear(points.back())"), helper.index("SameLevelFloorHeight("))
        self.assertLess(helper.index("SameLevelFloorHeight("), helper.index("FollowDetourHoldNear("))
        self.assertLess(helper.index("FollowDetourHoldNear("),
                        helper.index("HealSightWalkWakes(ai, bot, goal, &points, true)"))
        self.assertIn("bot->IsWithinLOSInMap(leader)", helper)
        self.assertIn("GroundFollowFloor(", helper)
        self.assertIn("FollowGroundLineClear(", helper)
        self.assertIn("HealSightWalkWakes(ai, bot, spot, &line, true)", body(MOVE, "static bool FollowRouteClear("))
        gate = body(MOVE, "static bool CanJudgeFollowDetour(")
        for check in ("bot->IsInCombat()", "InWaterForApproach(bot)", "InWaterForApproach(leader)", "OwnerShoreReady()"):
            self.assertIn(check, gate)


if __name__ == "__main__":
    unittest.main()
