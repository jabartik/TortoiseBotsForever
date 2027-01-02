#!/usr/bin/env python3
"""The wiring of TortoiseBots.Run.RaidCloudWalk: a raid walks several members out of a ground effect a tick.

The rule is DungeonRun::RaidCloudWalkTick (tools/test_dungeon_run_policy.cpp).
"""
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from test_own_step_door_veto_wiring import function_body, read

ROOT = pathlib.Path(__file__).resolve().parents[1]


class RaidCloudWalkWiring(unittest.TestCase):
    def test_key_ships_off_and_round_trips(self):
        self.assertIn("\nTortoiseBots.Run.RaidCloudWalk = 0\n", read("forever/conf/tortoisebots.conf.dist"))
        tuning = read("runtime/DungeonRunTuning.h")
        self.assertIn("bool raidCloudWalk = false;", tuning)
        self.assertIn("a.raidCloudWalk == b.raidCloudWalk", tuning)
        self.assertIn('GetBoolDefault("TortoiseBots.Run.RaidCloudWalk", false, true)',
                      read("forever/src/host/run/TbRunTuning.cpp"))
        self.assertIn('tuning.raidCloudWalk ? "true" : "false"', read("runtime/DecisionCaptureCodec.h"))
        self.assertIn('TuneBool(tune, "raidCloudWalk", tuning.raidCloudWalk)', read("tools/DecisionReplay.h"))

    def test_a_raid_reads_the_healers_ways_first_and_the_tanks_last(self):
        party = function_body(read("forever/src/host/run/TbRunFacts.cpp"), r"void ReadParty\(")
        self.assertIn("bool const ranked = raidRun && DungeonRun::Tuning().raidCloudWalk && !IsPlayerLed(*c.rec);", party)
        self.assertIn("e.tank ? 2 : e.healer ? 0 : 1", party)
        later = party.index("for (CloudRead const& later : cloudReads)")
        self.assertLess(party.index("std::stable_sort(cloudReads.begin(), cloudReads.end()"), later)
        # after every member is in the list, and before the list is copied into the facts
        self.assertLess(party.rindex("party.push_back(e);"), later)
        self.assertLess(later, party.index("fx::RollUpParty(f, party);"))

    def test_the_host_reads_the_next_spot_after_a_refused_one(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        member = function_body(facts, r"void ReadMemberHazard\(")
        dropped = member.index("DungeonRun::RaidCloudSpotRefused(*cloud, scan.points[i].x, scan.points[i].y)")
        self.assertLess(dropped, member.index("int pick = search();"))
        party = function_body(facts, r"void ReadParty\(")
        self.assertIn("c.rec->run.raidCloud.find(e.name)", party)

    def test_the_host_issues_each_further_walk_as_its_own_order(self):
        run = read("forever/src/host/run/TbRun.cpp")
        start = run.index("if (!run.raidCloudOrders.empty() && run.state == DungeonRun::State::Running)")
        block = run[start:run.index("if (run.step != rec.seenStep ||", start)]
        for part in ("run.hazardWalkOrder = walk.moveNow ? walk.order : std::string();",
                     "run.hazardWalkFirm = walk.firm;", "Issue(rec, walk.order, nowMs)",
                     "DungeonRun::OrderRefused(run, walk.order, answer.text, &facts);", "BaselineOrders(rec);",
                     "run.raidCloudOrders.clear();"):
            self.assertIn(part, block)


if __name__ == "__main__":
    unittest.main()
