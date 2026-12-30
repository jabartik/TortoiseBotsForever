#!/usr/bin/env python3
"""Position returns check the vertices that will be walked."""
import unittest

if __package__:
    from .test_own_step_door_veto_wiring import MOVES, REACH, function_body, read
else:
    from test_own_step_door_veto_wiring import MOVES, REACH, function_body, read

POSITION = "ai/playerbot/strategy/actions/PositionAction.cpp"


class PositionReturnDoors(unittest.TestCase):
    def test_pause_keeps_run_owned_movement_on_the_near_side(self):
        run = read("forever/src/host/run/TbRun.cpp")
        observe = function_body(run, r"void Observe\(")
        self.assertIn("ResetBlockedRunPositions(rec, nowMs)", observe)
        watch = read("forever/src/host/run/TbRunDoorWatch.cpp")
        reset = function_body(watch, r"void ResetBlockedRunPositions\(")
        self.assertIn("GuardPausedRunDoors(rec)", reset)
        self.assertIn("DoorCrossedBySegment(", reset)
        self.assertIn("point.Set(from.x, from.y, from.z, from.map)", reset)
        self.assertIn("reset(rec.leader)", reset)
        self.assertIn("reset(member.first)", reset)
        self.assertIn("RunHoldActive()", reset)
        self.assertIn('resetPoint("return")', reset)
        reach = read(REACH)
        gate = function_body(reach, r"bool ai::RunWalkDoorGate\(PlayerbotAI\* ai, Player\* bot, char")
        self.assertIn("BotRunNearGates(bot, true)", gate)
        for step in ("return to stay position", "follow", "reach leader", "formation station"):
            self.assertIn(f'"{step}"', gate)
        for order in ("attack", "come", "summon"):
            self.assertNotIn(f'"{order}"', gate)
        net = function_body(reach, r"void ai::RunWalkDoorNet\(")
        self.assertIn("RunWalkDoorGate(ai, bot, memory.runDoorAction.c_str())", net)
        self.assertIn("CHASE_MOTION_TYPE", net)

    def test_paused_spell_walk_replaces_a_remembered_follow(self):
        reach = read(REACH)
        walk = function_body(reach, r"bool ai::RunWalkDoorVetoed\(")
        exempt = walk.split("std::vector<WorldPosition> route", 1)[0]
        self.assertIn("recover", exempt)
        self.assertIn("BotRunNearGates(bot, true)", exempt)
        self.assertIn("runDoorAction.clear()", exempt)
        point = function_body(read(MOVES), r"bool ai::RunDoorPoint\(")
        self.assertIn("RunWalkDoorGate(ai, bot, action)", point)
        self.assertLess(point.index("runDoorAction.clear()"), point.index("mm.MovePoint("))

    def test_crossings_are_counted_during_a_players_pause(self):
        watch = read("forever/src/host/run/TbRunDoorWatch.cpp")
        tick = function_body(watch, r"void DoorWatchTick\(")
        self.assertIn("GuardPausedRunDoors(rec)", tick)
        self.assertIn("DoorWatch::CrossedShutDoor(", tick)
        self.assertIn("++rec.run.doorWalkedThrough", tick)

    def test_fresh_stay_order_uses_the_shared_launch(self):
        position = read(POSITION)
        stay = function_body(position, r"bool ReturnToStayPositionAction::Execute\(")
        shared = function_body(position, r"bool MoveToPositionAction::Execute\(")
        self.assertIn("pointOk && MoveBackToStay(point, doorHeld)", stay)
        self.assertNotIn("doorHeld", shared)
        move = function_body(position, r"bool ReturnToStayPositionAction::MoveBackToStay\(")
        self.assertRegex(move, r"if \(!lastMove.stayWalk.reached [^;]+return MoveTo\(")
        policy = read("runtime/StayArrivalPolicy.h")
        if_reached = function_body(policy, r"bool StayWalkDue\(").split("if (reached)", 1)[1]
        self.assertIn("b.reached = true;", if_reached.split("}", 1)[0])
        self.assertIn("b = StayWalkBackoff();", function_body(policy, r"void StayWalkOrdered\("))
        orders = function_body(read("forever/src/host/TbOrders.cpp"), r"std::string RunVerb\(")
        come = orders[orders.index('if (o.verb == "come")'):orders.index('if (o.verb == "pull")')]
        self.assertIn("StayWalkOrdered(", come)
        self.assertIn("RunDoorPoint(", come)

    def test_fresh_order_cancels_a_deferred_stay_detour(self):
        reach = read(REACH)
        guard = function_body(reach, r"bool ai::FollowShutDoorHoldsPositionReturn\(")
        self.assertIn("wait.roundStayReturn = true;", guard)
        update = function_body(reach, r"void FollowDoorUpdateRound\(")
        cancel = update[update.index("if (door.roundStayReturn"):update.index("TrackRound(")]
        self.assertIn("!FollowDoorMemoryOf(ai)->stayWalk.doorRound", cancel)
        self.assertIn('FollowDoorCancelRound(bot, door, nowMs, waitMs, "stay changed")', cancel)

    def test_held_return_reports_failure_without_path_backoff(self):
        stay = function_body(read(POSITION), r"bool ReturnToStayPositionAction::Execute\(")
        self.assertLess(stay.index("positionMoveFailMs ="), stay.index("if (doorHeld)"))
        self.assertLess(stay.index("if (doorHeld)"), stay.index("StayWalkDispatched("))
        self.assertIn("MOVE_FAIL_HELD_SHUT_DOOR", stay)

    def test_refused_return_skips_pathfinding_until_the_next_check(self):
        move = function_body(read(POSITION), r"bool ReturnToStayPositionAction::MoveBackToStay\(")
        self.assertIn("OwnStepsShutDoorsOn()", move)
        self.assertIn("RunNearShutDoors(bot)", move)
        self.assertIn("waitSec <= 0", move)
        self.assertIn("instanceMap->IsRaid() ? !TortoiseBots::run::tuning::OwnStepsShutDoorsRaidOn()", move)
        run = function_body(read("forever/src/host/run/TbRun.cpp"), r"\bBotRunNearShutDoors\(")
        self.assertIn("rec->run.state != State::Running || IsPlayerLed(*rec)", run)
        self.assertLess(move.index("DoorVeto::RefusedBefore("), move.index("launchGuard ="))
        self.assertIn("DoorVeto::NoteRefused(", move)
        self.assertIn("ai::FollowShutDoorHoldsPositionReturn(ai, bot, vertices, getName()", move)
        self.assertLess(move.index("== lastMove.stayWalk.doorCheckedSplineId"), move.index("launchGuard ="))
        for name, launch in (("DispatchMovement", "init.MovebyPath(pointPath)"),
                             ("LaunchLandWalk", "init.MovebyPath(points)")):
            body = function_body(read(MOVES), rf"bool MovementAction::{name}\(")
            self.assertLess(body.index("if (launchGuard"), body.index(launch))

    def test_only_a_live_shut_door_on_a_walked_segment_blocks_the_return(self):
        reach = read(REACH)
        guard = function_body(reach, r"bool ai::FollowShutDoorHoldsPositionReturn\(")
        self.assertIn("RunWalkDoorVetoed(ai, bot, vertices, action.c_str())", guard)
        self.assertIn("wait.roundStayReturn = true;", guard)
        shared = function_body(reach, r"bool ai::RunWalkDoorVetoed\(")
        self.assertIn("WorldPosition(bot)", shared)
        self.assertIn("i = 1", shared)
        self.assertIn("RunRouteDoorVetoed(ai, bot, route, action, recover, approach, ObjectGuid(), openWalk)", shared)
        collision = function_body(reach, r"bool WalkCrossesShutDoor\(")
        with self.subTest("open door"):
            self.assertRegex(collision, r"if \(!FollowDoorShut\(door\) \|\| route.empty\(\)\)\s+return false;")
        with self.subTest("shut door across the route"):
            self.assertRegex(collision, r"if \(crosses\(route\[i - 1\], route\[i\]\)\)\s+return true;")
        self.assertNotIn("GetPathTo(", guard)


if __name__ == "__main__":
    unittest.main()
