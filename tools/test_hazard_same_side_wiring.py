#!/usr/bin/env python3
"""The host only prefers the tank's side when it builds a fresh dungeon scan."""
import unittest

if __package__:
    from .test_own_step_door_veto_wiring import function_body, read
else:
    from test_own_step_door_veto_wiring import function_body, read


class HazardSameSideWiring(unittest.TestCase):
    def test_switch_defaults_to_off(self):
        self.assertIn("bool hazardSameSide = false;", read("runtime/DungeonRunTuning.h"))
        self.assertIn("\nTortoiseBots.Run.HazardSameSide = 0\n", read("forever/conf/tortoisebots.conf.dist"))
        self.assertIn('GetBoolDefault("TortoiseBots.Run.HazardSameSide", defaults.hazardSameSide, true)',
                      read("forever/src/host/run/TbRunTuning.cpp"))

    def test_only_a_bot_led_dungeon_can_supply_the_tank_position(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        party = function_body(facts, r"void ReadParty\(")
        self.assertRegex(party, r"if \(DungeonRun::Tuning\(\)\.hazardSameSide && !IsPlayerLed\(\*c.rec\) && !c.rec->raid &&"
                         r"\s*c.map->IsDungeon\(\) && !c.map->IsRaid\(\) && lead->IsAlive\(\)\)")
        self.assertIn("hazardLead = ai::AoePoint{lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ()};",
                      party)
        self.assertRegex(party, r"ReadMemberHazard\([^;]+hazardLead\);")

    def test_preference_only_runs_after_the_base_sort_in_a_fresh_scan(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        member = function_body(facts, r"void ReadMemberHazard\(")
        fresh = function_body(member, r"if \(fresh\)\s*(?=\{)")
        self.assertRegex(fresh, r"if \(hazardLead\)\s+scan\.preferClearWalk = PreferHazardSameSide\(")
        self.assertLess(fresh.index("HazardRestLikelierFirst("), fresh.index("PreferHazardSameSide("))
        self.assertEqual(member.count("PreferHazardSameSide("), 1)
        self.assertNotIn("hazardLead", member.split("bool const fresh =", 1)[1].split(";", 1)[0])

    def test_same_side_uses_the_budgeted_mesh_walk_even_without_firm_escape(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        walk = function_body(facts, r"void ReadHazardWalk\(")
        self.assertEqual(walk.count("getPathTo("), 1)
        self.assertIn("bool const readClouds = firm || preferClearWalk;", walk)
        self.assertIn("c.pathCrossesCloud = ai::AoeWalkCrosses(circles, route[k - 1]", walk)
        self.assertIn("c.crossesCloud = firm && c.pathCrossesCloud;", walk)
        member = function_body(facts, r"void ReadMemberHazard\(")
        self.assertIn("hazardLead && scan.preferClearWalk", member)
        self.assertIn("preferClearWalk && !inside && walkRead", member)
        self.assertRegex(member, r"HazardRestScanTick\([^;]+addDoorEdge, preferClearWalk\);")

    def test_a_scan_in_the_tanks_order_goes_on_where_it_was_after_8_seconds(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        member = function_body(facts, r"void ReadMemberHazard\(")
        self.assertRegex(member, r"goesOn = expired && hazardLead && scan\.preferClearWalk && !inside &&"
                                 r"\s+scan\.next < scan\.points\.size\(\)")
        self.assertIn("(expired && !goesOn)", member)
        self.assertIn("scan.atX - bot->GetPositionX()", member)
        self.assertRegex(member, r"if \(goesOn && !fresh\)[^}]+scan\.builtMs = now;[^}]+recheck\(i\);")


if __name__ == "__main__":
    unittest.main()
