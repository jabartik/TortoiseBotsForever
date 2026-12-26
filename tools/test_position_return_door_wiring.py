#!/usr/bin/env python3
"""Position returns check the vertices that will be walked."""
import unittest

from test_own_step_door_veto_wiring import MOVES, REACH, function_body, read

POSITION = "ai/playerbot/strategy/actions/PositionAction.cpp"


class PositionReturnDoors(unittest.TestCase):
    def test_stay_and_shared_return_dispatch_through_the_guard(self):
        position = read(POSITION)
        stay = function_body(position, r"bool ReturnToStayPositionAction::Execute\(")
        shared = function_body(position, r"bool MoveToPositionAction::Execute\(")
        self.assertIn("pointOk && MoveToAnchor(point, doorHeld)", stay)
        self.assertLess(stay.index("if (doorHeld)"), stay.index("StayWalkDispatched("))
        self.assertIn("MoveToAnchor(pos, doorHeld)", shared)

    def test_refused_return_skips_pathfinding_until_the_next_check(self):
        move = function_body(read(POSITION), r"bool MoveToPositionAction::MoveToAnchor\(")
        self.assertIn("OwnStepsShutDoorsOn()", move)
        self.assertIn("RunNearShutDoors(bot)", move)
        self.assertNotIn("IsRaid()", move)
        run = function_body(read("forever/src/host/run/TbRun.cpp"), r"\bBotRunNearShutDoors\(")
        self.assertIn("rec->run.state != State::Running || IsPlayerLed(*rec)", run)
        self.assertLess(move.index("DoorVeto::RefusedBefore("), move.index("launchGuard ="))
        self.assertIn("DoorVeto::NoteRefused(", move)
        self.assertIn("!ai::FollowShutDoorHoldsPositionReturn(ai, bot, vertices)", move)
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
