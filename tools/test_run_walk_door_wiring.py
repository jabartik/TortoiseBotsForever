#!/usr/bin/env python3
"""Movement routes used by a run member reach the shared shut-door gate."""
from collections import Counter
import re
import unittest

if __package__:
    from .test_own_step_door_veto_wiring import FOLLOW, MOVES, REACH, REACH_H, ROOT, RUN, function_body, read
else:
    from test_own_step_door_veto_wiring import FOLLOW, MOVES, REACH, REACH_H, ROOT, RUN, function_body, read

ORDERS = "forever/src/host/TbOrders.cpp"
BRAIN = "forever/src/host/TbEngineBrain.cpp"
RAID_TACTICS = "forever/src/host/TbHostRaidTactics.cpp"
BOSS_PLAN = "forever/src/host/TbHostBossPlanFight.cpp"
BOSS_TACTICS = "forever/src/slice/SliceBossTactics.cpp"
ACTIONS = "ai/playerbot/strategy/actions"

MOTION = re.compile(
    r"(?:\.|->)\s*(Launch|LaunchMoveSpline|MovePoint|MoveFollow|MoveChase|MoveJump|MoveCharge)\s*\("
    r"|(?<!void )\b(Move(?:Point|Follow|Chase|Jump|Charge)Compat)\s*\("
)


class RunWalkDoorWiring(unittest.TestCase):
    def test_refused_leader_walk_can_use_a_checked_prefix(self):
        dispatch = function_body(read(MOVES), r"MovementAction::DispatchMovement\(")
        self.assertIn('getName() == "return to stay position"', dispatch)
        self.assertLess(dispatch.index("RunWalkDoorVetoed("), dispatch.index("init.MovebyPath(pointPath)"))
        trim = dispatch.index("pointPath.swap(doorPrefix)")
        self.assertLess(dispatch.index("pointPath = std::move(*replacement);"), trim)
        final_line = dispatch[trim:dispatch.index("init.MovebyPath(pointPath)")]
        for check in ("GroundWalkSupported(", "StandLeashJudgeDestination(", "StandLeashRouteVetoed(",
                      "CloudWalkVerdict(clouds, pointPath.back().x", "SideRoomRouteRefused(ai, bot, pointPath)",
                      "LedgeHoldStepOutRefused(ai, bot, pointPath", "LedgeHoldRouteRefused(ai, bot, pointPath)",
                      "launchGuard(pointPath)", "PathCrossesExit(bot, pointPath)"):
            self.assertIn(check, final_line)
        reach = read(REACH)
        approach = function_body(reach, r"bool LeadDoorWalkPrefix\(")
        self.assertIn("LeadDoorApproachPoint(", approach)
        self.assertIn("FirstShutDoorOnRoute(", approach)
        self.assertIn("BotRunDoorApproachClear(", approach)
        self.assertIn("BotRunDoorOpeningYd(bot, door.entry)", approach)

    def test_open_walk_stands_before_the_leaf(self):
        stand = function_body(read("forever/src/host/run/TbRunTasks.cpp"), r"bool StandPoint\(")
        self.assertIn("GAMEOBJECT_TYPE_DOOR", stand)
        self.assertIn("DoorWatch::DoorOpenStand(ReadBossDoorBox(*door)", stand)
        self.assertLess(stand.index("DoorOpenStand("), stand.index("GetHeightCompat("))

    def test_thick_gate_open_walk_stops_before_the_leaf_within_reach(self):
        stand = function_body(read("forever/src/host/run/TbRunTasks.cpp"), r"bool StandPoint\(")
        self.assertIn("INTERACTION_DISTANCE - RC::kInteractMargin", stand)
        self.assertIn("DoorWatch::DoorOpenStand(ReadBossDoorBox(*door), at, RC::kApproachBackoff, clear, reach)",
                      stand)
        policy = read("runtime/RunDoorWatchPolicy.h")
        self.assertRegex(policy, r"inline bool OpenStandBoxUsable\(DoorBox const& box\)")
        self.assertRegex(policy, r"inline bool DoorOpenStand\(DoorBox const& box, Spot const& bot, float minYd, "
                                 r"Spot& stand,\s*float maxYd = 0\.0f\)")
        self.assertIn("OpenStandBoxUsable(box)", function_body(policy, r"inline bool DoorOpenStand\("))
        test = read("tools/test_run_door_watch_policy.cpp")
        for needle in ("-618.608f", "691.118f", "-327.049f", "-647.59f", "696.65f", "-326.70f",
                       "4.01f", "24.96f", "20.52f", "165.0f", "TestThickGateOpenStand"):
            self.assertIn(needle, test)

    def test_closing_boss_door_waits_for_the_whole_party(self):
        policy = read("runtime/DungeonRunPolicy.h")
        gather = function_body(policy, r"inline bool BossDoorGatherTick\(")
        self.assertIn("f.unreadMemberSlots", gather)
        self.assertIn("f.members", gather)
        self.assertIn("f.players", gather)
        self.assertLess(gather.index("BossDoorOpen(f)"), gather.index("MoveOrder("))
        fight = function_body(policy, r"inline void FightStep\(")
        self.assertLess(fight.index("BossDoorGatherTick("), fight.index("PullUnit("))
        tick = function_body(policy, r"TB_RUN_FN std::string Tick\(")
        self.assertLess(tick.index("BossDoorClosedHold("), tick.index("SummonHeldToLead("))
        body = function_body(policy, r"inline std::string TickBody\([^;]+\)\s*\{")
        self.assertLess(body.index("BossDoorGatherTick("), body.index("MoveStep("))
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        step = function_body(facts, r"void ReadStep\(Ctx& c, Facts& f\)")
        self.assertRegex(step, r"auto const\* bossDoor = DungeonRun::BossDoorRow\(run\);[\s\S]*?"
                               r"if \(point && !f\.anyInCombat\)\s*world\.ReadBossDoor\(f, \*bossDoor, \*point\);")
        door = function_body(facts, r"void ReadBossDoor\(Facts& f, ai::PlanStep const& boss, ai::PlanStep const& point\)")
        self.assertRegex(door, r"fx::ReadWaitObject\(f, ReadObject\(boss\.door \? boss\.door : boss\.entry,\s*"
                               r"boss\.x, boss\.y, boss\.z, ai::kPlanDoorSearchYd, &door\)\);")

    def test_only_a_shut_door_crossing_replaces_native_target_motion(self):
        for name, point_walk, native in (("Follow", "MoveTo2", "->MoveFollow("),
                                         ("Chase", "MoveTo", "MoveChaseCompat("),
                                         ("Chase", "MoveTo", "->MoveChase(")):
            with self.subTest(name=name):
                body = function_body(read(MOVES), rf"MovementAction::Guarded{name}\(")
                self.assertRegex(body, rf"if \(ai::RunTargetWalkCrossesShutDoor\([^;]+\)\)\s*return {point_walk}\(")
                self.assertLess(body.index(f"return {point_walk}("), body.index(native))
        follow = function_body(read(MOVES), r"MovementAction::GuardedFollow\(")
        self.assertIn('"move_follow", nullptr, false, false, target)', follow)
        self.assertLess(follow.index("Clear()"), follow.index("->MoveFollow("))
        reach = read(REACH)
        probe = function_body(reach, r"bool ai::RunTargetWalkCrossesShutDoor\(")
        self.assertLess(probe.index("HasNearbyShutDoor("), probe.index("CalculatePath("))
        self.assertRegex(probe, r"return path.CalculatePath\(x, y, z\).*&&\s*"
                                r"RunWalkDoorVetoed\(ai, bot, path.GetPath\(\), action, false\);")

    def test_refusal_memory_and_range_filter_precede_own_step_path_search(self):
        reach = read(REACH)
        path = function_body(reach, r"bool ai::OwnStepShutDoorPathVetoed\(")
        query = path.index("GetPathTo(")
        self.assertRegex(path[:query], r"if \(DoorVeto::RefusedBefore\([^;]+\)\)\s*return true;")
        self.assertLess(path.index("RefusedBefore("), query)
        self.assertLess(path.index("HasNearbyShutDoor("), query)
        self.assertLess(query, path.index("NoteRefused("))
        nearby = function_body(reach, r"bool HasNearbyShutDoor\(")
        self.assertIn("DoorVeto::WithinPathQueryRange(x, y, z, spot) ? FollowDoorObject(bot, spot) : nullptr", nearby)
        self.assertIn("FollowDoorShut(door)", nearby)

    def test_the_rescue_step_down_asks_doors_before_its_launch(self):
        drop = function_body(read(MOVES), r"bool MovementAction::TryFollowRescueDrop\(")
        launch = drop.index("init.Launch()")
        for check in ("FindClosedDoorOnSegment(", "ai::PlayerDungeonShutDoorOnWay(", "ai::DropWakesPack("):
            self.assertLess(drop.index(check), launch)

    def test_inventory_of_direct_engine_launches(self):
        checked = {
            # The eleventh is the walk in the player's own steps: FollowRouteClear asks doors and exits before it (below).
            # The twelfth is the ten-second return to a saved place, with its own door checks.
            MOVES: {"Launch": 12, "LaunchMoveSpline": 1, "MovePoint": 1, "MoveFollow": 1,
                    "MoveJump": 1, "MoveChaseCompat": 1, "MoveChase": 1},
            # The second one is the walk to and through a gate that shuts by itself; it asks the door check first.
            REACH: {"Launch": 2},
            FOLLOW: {"MoveJump": 1, "Launch": 1},
            ORDERS: {"Launch": 1},
            RAID_TACTICS: {"MoveCharge": 1},
            BOSS_TACTICS: {"Launch": 1},
            # Travel launches here board or leave a transport. Camp jobs run outdoors. The last follow is a pet.
            ACTIONS + "/MoveToTravelTargetAction.cpp": {"LaunchMoveSpline": 1, "MovePoint": 1},
            ACTIONS + "/RpgCampAction.cpp": {"MovePoint": 1},
            ACTIONS + "/GenericActions.cpp": {"MoveFollow": 1},
            "forever/src/TbBotMgr.cpp": {"MovePoint": 5, "MoveChase": 2, "MoveFollow": 1, "Launch": 2},
            "forever/src/host/TbActionHelpers.h": {"MovePoint": 1, "MoveFollow": 1, "MoveChase": 2, "Launch": 1},
            "forever/src/host/TbGroundFollowWalk.h": {"Launch": 4},
            "forever/src/host/TbHostAhMarket.cpp": {"MovePoint": 3},
            "forever/src/host/TbHostCapitalErrands.cpp": {"MovePoint": 3},
            "forever/src/host/TbHostDowntime.cpp": {"MovePoint": 1},
            "forever/src/host/TbHostFishing.cpp": {"MovePoint": 1},
            "forever/src/host/TbHostGuildMail.cpp": {"MovePoint": 2},
            "forever/src/host/TbHostGuildOrderBankerLeg.cpp": {"MovePoint": 1},
            "forever/src/host/TbHostGuildOrderDisenchant.cpp": {"MovePoint": 2},
            "forever/src/host/TbHostGuildOrderEnchant.cpp": {"MovePoint": 2},
            "forever/src/host/TbHostGuildOrderQueues.cpp": {"MovePoint": 1},
            "forever/src/host/TbHostGuildOrders.cpp": {"MovePoint": 6},
            "forever/src/host/TbHostProfession.cpp": {"MovePoint": 4},
            "forever/src/host/TbHostRitualFill.cpp": {"MovePoint": 1},
            "forever/src/host/TbHostThievery.cpp": {"MovePoint": 3},
            "forever/src/host/TbHostTransport.cpp": {"MovePoint": 3},
            "forever/src/host/TbOnyxiaGround.cpp": {"Launch": 1},
            "forever/src/host/TbThrown.cpp": {"LaunchMoveSpline": 1},
            "forever/src/host/bg/TbBgObjective.cpp": {"Launch": 2},
            "forever/src/host/bg/TbBgQueue.cpp": {"MovePoint": 1},
            "forever/src/host/bg/TbBgWsg.cpp": {"MoveFollow": 1},
            "forever/src/host/pool/TbPoolDayRhythm.cpp": {"MovePoint": 3},
            "forever/src/host/run/TbRunOrders.cpp": {"Launch": 1},
        }
        sources = (p for tree in ("ai/playerbot", "forever/src") for p in (ROOT / tree).rglob("*")
                   if p.suffix in (".cpp", ".h"))
        found = {str(path.relative_to(ROOT)): hits for path in sources
                 if (hits := Counter(direct or compat for direct, compat in MOTION.findall(read(path.relative_to(ROOT)))))}
        self.assertEqual(found, checked)
        steps = read(MOVES)
        steps = steps[steps.index("ai::FollowGroundTrailWalk("):]
        self.assertLess(steps.index("!FollowRouteClear(ai, bot, points, nullptr, {}, true)"), steps.index("init.Launch()"))
        shore = function_body(read(FOLLOW), r"bool FollowAction::FollowOwnerShore\(")
        self.assertLess(shore.index("PlayerDungeonShutDoorOnWay("), shore.index("route.resize(openCount)"))
        self.assertLess(shore.index("route.resize(openCount)"), shore.index("init.Launch()"))
        basic = function_body(read("forever/src/TbBotMgr.cpp"), r"void BotMgr::CheckBasicFollowWalk\(")
        self.assertLess(basic.index("run::RunRoleOf(me) != ai::OwnerRunRole::BotLed"), basic.index("OwnerGapLanding("))
        self.assertLess(basic.index("OwnerGapLanding("), basic.index("init.Launch()"))
        brake = function_body(read("forever/src/host/TbGroundFollowWalk.h"), r"uint32 BrakeGroundFollow\(")
        self.assertRegex(brake, r"for \(int32 i = first; i < blocked; \+\+i\)\s*prefix\.push_back\(spline.getPoint\(i\)\);")
        self.assertLess(brake.index("init.MovebyPath(prefix)"), brake.index("init.Launch()"))

    def test_follow_replacement_checks_its_own_route_before_launch(self):
        moves = read(MOVES)
        detour = function_body(moves, r"FollowDetourReplacement\(")
        route = function_body(moves, r"static bool FollowRouteClear\([^)]*\)\s*\{")
        self.assertIn("!ai::PathCrossesExit(bot, line)", route)
        self.assertIn("!ai::PlayerDungeonFollowRouteBlocked(ai, bot, line, spot)", route)
        self.assertIn('!ai::RunWalkDoorVetoed(ai, bot, line, "follow", false)', route)
        detour_guard = function_body(detour, r"auto const routeClear = ")
        self.assertIn("FollowRouteClear(ai, bot, line, nullptr, {}, !checkFloor) && (!guard || (*guard)(line))",
                      detour_guard)
        for check in ("SideRoomRouteRefused(ai, bot, line)", "LedgeHoldRouteRefused(ai, bot, line)",
                      "HealSightWalkWakes(ai, bot, spot, &line, true)", "WalkCloudLandingRefused(ai, bot, end)"):
            self.assertIn(check, route)
        self.assertRegex(detour, r"if \(routeClear\(line\)\)\s*return line;")
        self.assertIn("return routeClear(line, checkFloor);", detour)
        swap = function_body(moves, r"bool SwapFollowDetour\(")
        call = "FollowDetourReplacement(ai, bot, followLeader, points, true, nullptr)"
        self.assertLess(swap.index(call), swap.index("init.MovebyPath(*replacement)"))
        land = function_body(moves, r"bool MovementAction::LaunchLandWalk\(")
        final_land = land[land.index("points = std::move(*replacement);"):land.index("init.MovebyPath(points)")]
        self.assertRegex(final_land, r"if \(launchGuard && !\(\*launchGuard\)\(points\)\)\s*return false;")
        self.assertIn("|| ai::PathCrossesExit(bot, points)", final_land)
        self.assertIn("LandWalkRouteRefused(botAi, bot, points, ledgeGate, checkCloud)", final_land)
        checked = function_body(moves, r"bool MovementAction::WalkChecked\(")
        self.assertIn("CloudWalkVerdict(clouds, end.x, end.y, end.z)", checked)
        self.assertIn("auto const route = botPos.fromPointsArray(points);", checked)
        self.assertIn("!ai::StandLeashRouteVetoed(ai, bot, leashSource, route)", checked)
        self.assertIn("getName().c_str(), &launchMs, guard,", checked)
        dispatch = function_body(moves, r"MovementAction::DispatchMovement\(")
        final_line = dispatch[dispatch.index("pointPath.swap(doorPrefix)"):dispatch.index("init.MovebyPath(pointPath)")]
        self.assertIn("if (launchGuard && !launchGuard(pointPath))", final_line)
        self.assertIn("if (ai::PathCrossesExit(bot, pointPath))", final_line)

    def test_recorded_follow_after_path_failure_checks_shut_doors(self):
        moves = read(MOVES)
        recorded = function_body(moves, r"MovementAction::RecoverPlayerFollow\(")
        checked_route = "FollowDetourReplacement(ai, bot, guide, {}, false, nullptr, trail)"
        self.assertLess(recorded.index(checked_route), recorded.index("LaunchFollowRecovery("))
        self.assertIn("FollowRouteClear(ai, bot, line, leader, {}, false, followIsland)", recorded)
        launch = function_body(moves, r"bool MovementAction::LaunchFollowRecovery\(")
        self.assertIn("savedGuard(launched)", launch)
        self.assertIn('"move_follow",\n        &route, true, true, leader, true)', launch)
        detour = function_body(moves, r"FollowDetourReplacement\(")
        self.assertIn("if (points.size() == 1)", detour)
        self.assertRegex(detour, r"if \(routeClear\(line\)\)\s*return line;")
        self.assertIn("!ai::PlayerDungeonFollowRouteBlocked(ai, bot, line, spot)",
                      function_body(moves, r"static bool FollowRouteClear\([^)]*\)\s*\{"))

    def test_clear_point_keeps_native_path_fallbacks(self):
        scoped, point = function_body(read(MOVES), r"bool ai::RunDoorPoint\(").split("if (RunWalkDoorGate(", 1)
        self.assertIn("if (!straightSwim && GroundWalkLeader(ai, bot))", scoped)
        self.assertRegex(scoped, r"if \(generatePath\)\s*return MovementAction::LaunchLandWalk\(")
        self.assertLess(scoped.index("PlayerGroundRouteBlocked("), scoped.index("init.Launch("))
        self.assertLess(scoped.index("RunWalkDoorVetoed("), scoped.index("init.Launch("))
        self.assertIn("BotRunNearGates(bot, true)", point)
        self.assertLess(point.index("BotRunNearGates("), point.index("CalculatePath("))
        self.assertRegex(point, r"if \(path.CalculatePath\(x, y, z\) && !\(path.GetPathType\(\) & PATHFIND_NOPATH\)\)")
        self.assertNotRegex(point, r"PATHFIND_(NORMAL|INCOMPLETE|SHORTCUT)")
        self.assertEqual(point.count("return false;"), 1)
        self.assertRegex(point, r"if \(RunWalkDoorVetoed\([^;]+\)\)\s*return false;")
        self.assertIn("points.assign(path.GetPath().begin(), path.GetPath().end());", point)
        self.assertRegex(point, r"mm\.MovePoint\(id, x, y, z, generatePath, \{\}, \{\}, mode\);\s*return true;")
        self.assertNotIn("init.Launch(", point)

    def test_clear_dispatched_point_keeps_core_relaunch(self):
        moves = read(MOVES)
        generator = function_body(moves, r"class DispatchedPathPointGenerator\s*:")
        self.assertNotRegex(generator, r"bool (Update|Reset)\(")
        self.assertNotIn("doorChecked", generator)
        self.assertIn("!HasFlag(MOVEMENTGENERATOR_FLAG_SPEED_UPDATE_PENDING)", generator)
        self.assertIn("return PointMovementGenerator::Initialize(owner);", generator)
        for name in ("LaunchLandWalk", "DispatchMovement"):
            self.assertNotIn("RunWalkDoorGate(",
                             function_body(moves, rf"bool MovementAction::{name}\("))

    def test_jump_queues_clear_point_runs(self):
        jump = function_body(read(MOVES), r"JumpAction::DoJump\(")
        self.assertRegex(jump, r"under != CHASE_MOTION_TYPE && under != FOLLOW_MOTION_TYPE &&\s*"
                               r"ai::RunDoorPoint\(ai, bot, 0, end.x, end.y, end.z, true, getName\(\).c_str\(\)\)")

    def test_point_and_spline_launches(self):
        for path, name, launch in (
            (MOVES, "ai::RunDoorPoint", "mm.MovePoint("),
            (MOVES, "bool MovementAction::LaunchLandWalk", "init.Launch("),
            (MOVES, "MovementAction::DispatchMovement", "init.Launch("),
            (MOVES, "MovementAction::SwimHandoff", "init.Launch("),
            (MOVES, "MovementAction::ChaseNearTarget", "init.Launch("),
            (MOVES, "MovementAction::StepDownOffLedge", "init.Launch("),
            (MOVES, "MovementAction::GuardedFollow", "->MoveFollow("),
            (MOVES, "MovementAction::GuardedChase", "MoveChaseCompat("),
            (MOVES, "JumpAction::DoJump", "->MoveJump("),
            (REACH, "FollowDoorLaunchRound", "init.Launch("),
            (ORDERS, "RunVerb", "init.Launch("),
            (BOSS_TACTICS, "bool Run", "move.Launch("),
        ):
            with self.subTest(name=name):
                body = function_body(read(path), name + r"\(")
                self.assertIn(launch, body)
                gate = "RunWalkDoorVetoed("
                if "Guarded" in name:
                    gate = "RunTargetWalkCrossesShutDoor("
                elif name.startswith("JumpAction::"):
                    gate = "OwnStepShutDoorVetoed("
                self.assertLess(body.index(gate), body.index(launch))
                if "init.Launch(" in launch:
                    self.assertEqual(body.count(gate), body.count(launch))
        self.assertIn("RunDoorPoint(", read(ORDERS))
        self.assertIn("RunDoorPoint(", read(BRAIN))
        self.assertIn("RunDoorPoint(", read(BOSS_PLAN))
        raid = read(RAID_TACTICS)
        self.assertLess(raid.index("RunWalkDoorVetoed("), raid.index("->MoveCharge("))

    def test_orders_use_the_checked_walk(self):
        for order, path, signature, call in (
            ("follow", FOLLOW, r"bool FollowAction::ExecuteFollow\(", "Follow("),
            ("reach leader", FOLLOW, r"bool ReachLeaderFightAction::Execute\(", "MoveTo2("),
            ("formation station", FOLLOW, r"bool FormationStationAction::Execute\(", "MoveTo("),
            ("reach spell", REACH_H, r"class ReachSpellAction :", "ReachTargetAction::ExecuteReach(event)"),
            ("reach melee", REACH_H, r"class ReachMeleeAction :", "ReachTargetAction::ExecuteReach(event)"),
            ("reach heal", REACH_H, r"class ReachPartyMemberToHealAction :", "ReachTargetAction::ExecuteReach(event)"),
            ("loot walk", MOVES, r"bool MoveToLootAction::Execute\(", "MoveTo("),
            ("catch-up", FOLLOW, r"bool FollowAction::RescueStalledOpenFollow\(", "RunDoorPoint("),
            ("rest walk", ORDERS, r"std::string RunVerb\(", "RunDoorPoint("),
        ):
            with self.subTest(order=order):
                self.assertIn(call, function_body(read(path), signature))
        self.assertIn("ChaseTo(", function_body(read(REACH_H), r"class ReachTargetAction :"))
        moves = read(MOVES)
        self.assertIn("ChaseNearTarget(", function_body(moves, r"bool MovementAction::ChaseTo\("))
        self.assertIn("GuardedChase(", function_body(moves, r"bool MovementAction::ChaseNearTarget\("))
        follow = function_body(read(MOVES), r"MovementAction::Follow\(Unit\* target, float distance, float angle\)")
        self.assertIn("GuardedFollow(", follow)

    def test_follow_door_policy_receives_the_shortened_path(self):
        moves = read(MOVES)
        move = function_body(moves, r"MovementAction::MoveTo2\(")
        self.assertTrue("RunFollowDoorWalk(" in move)
        self.assertLess(move.index("makeShortCut("), move.index("RunFollowDoorWalk("))
        self.assertIn("!leadTrackPath && !hazardRewrote",
                      function_body(moves, r"MovementAction::DispatchMovement\("))

    def test_failed_land_walk_keeps_its_refusal(self):
        walk = function_body(read(MOVES), r"bool MovementAction::LaunchLandWalk\(")
        self.assertRegex(walk, r"ai::LandWalkVerdict::Walk \|\| \(dropGoal && pathReaches\);\s*"
                              r"if \(!landPath\)\s*return false;")
        self.assertNotIn("RunFollowDoorWalk(", walk)

    def test_unseen_hop_checks_the_route_for_shut_doors(self):
        move = function_body(read(MOVES), r"MovementAction::MoveTo2\(")
        hop = move[move.index("if (totalDistance > sPlayerbotAIConfig.reactDistance && !detailedMove"):]
        hop = hop[:hop.index("bot->TeleportTo(")]
        self.assertNotIn("!ai::RunWalkDoorGate(", hop[:hop.index("WorldPosition teleportPosition")])
        self.assertIn("!ai::RunWalkDoorVetoed(ai, bot, startPos.toPointsArray(movePath.GetPointPath())", hop)
        self.assertIn("!ai::RunWalkDoorVetoed(ai, bot, {startPos.getVector3(), teleportPosition.getVector3()}", hop)

    def test_live_spline_and_bot_scope(self):
        reach = read(REACH)
        gate = function_body(reach, r"bool ai::RunWalkDoorGate\(")
        self.assertIn("!ai->IsRealPlayer()", gate)
        self.assertIn("PlayerbotAIStorage::Instance().GetAI(bot)", gate)
        self.assertIn("OwnerRunRole::BotLed", gate)
        live = function_body(reach, r"void ai::RunWalkDoorNet\(")
        self.assertIn("Running(true)", live)
        self.assertIn("RunRouteDoorVetoed(", live)
        self.assertIn("FollowDoorStop(", live)
        self.assertIn("RunWalkDoorNet(bot)", function_body(read(RUN), r"void Update\(uint32 diffMs\)"))
        refuse = function_body(reach, r"static bool RunRouteDoorVetoed\(")
        self.assertIn("FirstShutDoorOnRoute(", refuse)
        self.assertIn("return true;", refuse[refuse.index("NoteRunRouteDoorVeto("):])

    def test_refusal_event_has_distance_and_member_limit(self):
        run = function_body(read(RUN), r"void DrainDoorVetoNotes\(")
        self.assertIn("note.yd", run)
        self.assertIn("VetoEventDue(rec->doorVetoEvents, id, nowMs)", run)
        self.assertIn("kVetoEventMs = 5000", read("runtime/OwnStepDoorVetoPolicy.h"))


if __name__ == "__main__":
    unittest.main()
