#!/usr/bin/env python3
"""The run's hazard exits use the live door model during the budgeted walk read."""
import unittest

from test_own_step_door_veto_wiring import DOOR, REACH, function_body, read


class HazardRestDoors(unittest.TestCase):
    def test_every_pick_uses_the_budgeted_door_read(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        walk = function_body(facts, r"void ReadHazardWalk\(")
        self.assertEqual(walk.count("getPathTo("), 1)
        self.assertIn("c.pathOk = to.isPathTo(route) && !ai::RouteCrossesShutDoor(bot, route, to);", walk)
        member = function_body(facts, r"void ReadMemberHazard\(")
        self.assertEqual(member.count("ReadHazardWalk("), 1)
        self.assertLess(member.index("sHazardReads.Take("), member.index("ReadHazardWalk("))
        self.assertRegex(member, r"HazardRestScanTick\([^;]+readWalk, recheck,")

        policy = read("runtime/DungeonRunPolicy.h")
        for pick in ("HazardRestPickPoint", "HazardRestShortestOut", "HazardRestFarthestPoint"):
            with self.subTest(pick=pick):
                self.assertIn("!c.pathOk", function_body(policy, rf"int {pick}\("))
        scan = function_body(policy, r"int HazardRestScanTick\(")
        self.assertIn("if (!read(next))", scan)
        self.assertIn("readMs[static_cast<std::size_t>(pick)] == nowMs", scan)
        self.assertIn("if (!read(at))", scan)
        edge = function_body(policy, r"int HazardRestNearEdge\(")
        self.assertIn("if (!read(static_cast<std::size_t>(next)))", edge)

    def test_walk_uses_the_shared_collision_test_and_current_door_state(self):
        walk = function_body(read(REACH), r"bool ai::RouteCrossesShutDoor\(")
        self.assertIn("RunNearGates(bot)", walk)
        self.assertIn("WalkCrossesShutDoor(door, phase, route, &to)", walk)
        crossing = function_body(read(REACH), r"bool WalkCrossesShutDoor\(")
        self.assertIn("FollowDoorShut(door)", crossing)
        self.assertIn("OwnStepDoorCrossed(door, phase, route[i - 1], route[i])", crossing)
        self.assertIn("OwnStepDoorCrossed(door, phase, route.back(), *to)", crossing)
        self.assertNotIn("GetPathTo(", walk)
        self.assertNotIn("VetoHolds(", walk)

        refresh = function_body(read(DOOR), r"void RefreshNearDoors\(")
        self.assertIn("tuning::FollowShutDoorWaitSec() > 0 || DungeonRun::Tuning().hazardRest", refresh)


if __name__ == "__main__":
    unittest.main()
