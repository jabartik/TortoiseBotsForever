#!/usr/bin/env python3
"""Position returns check the vertices that will be walked."""
import unittest

from test_own_step_door_veto_wiring import MOVES, REACH, function_body, read

POSITION = "ai/playerbot/strategy/actions/PositionAction.cpp"


class PositionReturnDoors(unittest.TestCase):
    def test_lead_and_member_orders_walk_freely_until_arrival(self):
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
        self.assertIn("MovePointCompat(", come)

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
        self.assertIn("RunNearShutDoors(bot)", guard)
        self.assertIn("WorldPosition(bot)", guard)
        self.assertIn("i = 1", guard)
        self.assertIn("WalkCrossesShutDoor(door, phase, route)", guard)
        self.assertIn("FollowDoorWait::WalkRoundAt(", guard)
        self.assertIn("FollowDoorWalkRound(", guard)
        self.assertIn("FollowDoorFightAllowsRound(", guard)
        self.assertIn("FollowDoorWait::VetoHolds(", guard)
        self.assertRegex(guard, r"if \(!held\)\s+continue;")
        self.assertLess(guard.index("if (!held)"), guard.index("NoteOwnStepDoorVeto(bot, memory, spot.entry"))
        self.assertLess(guard.index("FollowDoorWait::VetoHolds("), guard.index("FollowDoorWait::Eligible("))
        net = function_body(reach, r"void ai::FollowShutDoorWaitNet\(")
        self.assertIn("OwnStepDoorGate(steps, bot->GetMap()->IsRaid())", net)
        self.assertIn("StandDown(door, bot->GetName(), bot->IsAlive(), keep", net)
        collision = function_body(reach, r"bool WalkCrossesShutDoor\(")
        with self.subTest("no door"):
            self.assertRegex(guard, r"if \(!gates \|\| vertices.size\(\) < 2\)\s+return false;")
        with self.subTest("open door"):
            self.assertRegex(collision, r"if \(!FollowDoorShut\(door\)\)\s+return false;")
        with self.subTest("shut door across the route"):
            self.assertRegex(collision, r"OwnStepDoorCrossed\(door, phase, route\[i - 1\], route\[i\]\)\)\s+return true;")
            self.assertRegex(guard, r"return true;\s+}\s+return false;")
        with self.subTest("saved place on the same side"):
            self.assertRegex(guard, r"if \(!WalkCrossesShutDoor\(door, phase, route\)\)\s+continue;")
        self.assertNotIn("GetPathTo(", guard)


if __name__ == "__main__":
    unittest.main()
