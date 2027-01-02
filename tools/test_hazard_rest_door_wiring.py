#!/usr/bin/env python3
"""The run's hazard exits use the live door model during the budgeted walk read."""
import unittest

if __package__:
    from .test_own_step_door_veto_wiring import DOOR, REACH, function_body, read
else:
    from test_own_step_door_veto_wiring import DOOR, REACH, function_body, read


class HazardRestDoors(unittest.TestCase):
    def test_raid_members_contribute_gates_when_hazard_escape_uses_them(self):
        refresh = function_body(read(DOOR), r"void RefreshNearDoors\(")
        collect = function_body(refresh, r"auto const collectGates = \[&\]")
        self.assertIn("raidVeto || bot->GetMap()->IsDungeon() ||", collect)
        self.assertIn("(DungeonRun::Tuning().hazardRest && bot->GetMap()->IsRaid())", collect)
        self.assertRegex(collect, r"maps\.insert\(bot->GetMap\(\)\)\.second\)\s+"
                         r"CollectMapGates\(bot->GetMap\(\), state.nearGates\);")

    def test_every_pick_uses_the_budgeted_door_read(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        walk = function_body(facts, r"void ReadHazardWalk\(")
        self.assertEqual(walk.count("getPathTo("), 1)
        self.assertIn("c.pathOk = to.isPathTo(route);", walk)
        self.assertIn("c.doorBlocked = c.pathOk && ai::RouteCrossesShutDoor(bot, route, to);", walk)
        self.assertIn("c.pathOk = c.pathOk && !c.doorBlocked;", walk)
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

    def test_door_ring_extends_the_budgeted_scan(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        member = function_body(facts, r"void ReadMemberHazard\(")
        append = function_body(member, r"auto const addDoorEdge = \[&\]")
        self.assertIn("if (scan.doorEdgeAdded)", append)
        self.assertIn("addRing(closest->radius + 1.0f, true);", append)
        self.assertNotIn("scan =", append)
        self.assertNotIn("scan.builtMs", append)
        self.assertRegex(member, r"HazardRestScanTick\([^;]+readWalk, recheck,[^;]+addDoorEdge, preferClearWalk\);")
        self.assertIn("now - scan.builtMs > 8000", member)

        scan = function_body(read("runtime/DungeonRunPolicy.h"), r"int HazardRestScanTick\(")
        self.assertLess(scan.index("if (!allRead)"), scan.index("addDoorEdge();"))
        self.assertIn("return c.doorBlocked;", scan)
        self.assertIn("readMs.resize(points.size());", scan)
        self.assertNotIn("readMs.assign(", scan)

    def test_door_edge_search_preserves_the_normal_exit_and_its_last_check(self):
        scan = function_body(read("runtime/DungeonRunPolicy.h"), r"int HazardRestScanTick\(")
        self.assertIn("(allRead || insideMs < kHazardRestFallbackWaitMs)", scan)
        edge = scan[scan.index("addDoorEdge();"):]
        self.assertRegex(edge, r"if \(pending\)\s+return -1;\s+if \(edgePick >= 0\)\s+pick = edgePick;")
        self.assertLess(edge.index("pick = edgePick;"), edge.index("if (!read(at))"))

    def test_walk_uses_the_shared_collision_test_and_current_door_state(self):
        reach = read(REACH)
        walk = function_body(reach, r"bool ai::RouteCrossesShutDoor\(")
        self.assertIn("RunNearGates(bot)", walk)
        self.assertIn("return FirstShutDoorOnRoute(bot, gates, route, &to) != nullptr;", walk)
        signature = (r"DoorWatch::NearDoor const\* FirstShutDoorOnRoute\(Player\* bot, "
                     r"std::vector<DoorWatch::NearDoor> const\* gates,\s+[^\n]+ObjectGuid except = ObjectGuid\(\),"
                     r"\s+bool openWalk = false\)")
        first = function_body(reach, signature)
        self.assertIn("for (DoorWatch::NearDoor const& spot : *gates)", first)
        self.assertIn("GameObject* const door = FollowDoorObject(bot, spot);", first)
        self.assertRegex(first, r"if \(door && \(except.IsEmpty\(\) \|\| door->GetGUID\(\) != except\) &&\s+"
                         r"WalkCrossesShutDoor\(door, bot->GetPhaseShift\(\), route, to\)"
                         r" && !ai::IgnoreBrdFakeDoor\(bot, door\)\)\s+return &spot;")
        crossing = function_body(read(REACH), r"bool WalkCrossesShutDoor\(")
        self.assertIn("FollowDoorShut(door)", crossing)
        self.assertIn("crosses(route[i - 1], route[i])", crossing)
        self.assertIn("OwnStepDoorCrossed(door, phase, a, b)", crossing)
        self.assertIn("crosses(route.back(), *to)", crossing)
        for part in (walk, first):
            self.assertNotIn("GetPathTo(", part)
            self.assertNotIn("VetoHolds(", part)

        refresh = function_body(read(DOOR), r"void RefreshNearDoors\(")
        self.assertIn("tuning::FollowShutDoorWaitSec() > 0 || DungeonRun::Tuning().hazardRest", refresh)


if __name__ == "__main__":
    unittest.main()
