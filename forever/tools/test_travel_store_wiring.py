import re
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
SOURCE = (ROOT / "ai/playerbot/TravelNode.cpp").read_text()
GRAPH = (ROOT / "ai/playerbot/policy/travel/TravelGraphPolicy.h").read_text()
STORE = (ROOT / "ai/playerbot/policy/travel/TravelNodeStorePolicy.h").read_text()


class TravelStoreWiring(unittest.TestCase):
    def test_only_start_area_repair_can_use_the_extra_time(self):
        repair = SOURCE.split("void TravelNodeMap::repairOutdoorWalkGroups(", 1)[1].split(
            "void TravelNodeMap::generatePaths(", 1
        )[0]
        passes = re.findall(r"^\s*runPass\(Pass::(\w+), (.*)\);$", repair, re.M)
        self.assertEqual(passes, [("Priority", "deadline"), ("All", "deadline"),
                                  ("StartExits", "Clock::now() + std::chrono::seconds(120)")])
        self.assertIn("if (timedOut && startsStuck)", repair)
        self.assertEqual(repair.count("outdoor walk repair will spend up to 120 more seconds"), 1)

    def test_a_saved_outdoor_repair_resumes_without_the_ship_upgrade(self):
        generate = SOURCE.split("void TravelNodeMap::generateAll()", 1)[1].split(
            "bool TravelNodeMap::acceptTravelMap", 1
        )[0]
        self.assertRegex(generate, r"upgradeStoredShipRoutes\s*\|\|\s*!pendingOutdoorWalkRepair\.empty\(\)")
        save = SOURCE.split("void TravelNodeMap::saveNodeStore()", 1)[1].split("void TravelNodeMap::loadNodeStore()", 1)[0]
        self.assertLess(save.index("INSERT INTO ai_playerbot_travelnode_repair"), save.index("tbhost::travel::DbCommit()"))
        load = SOURCE.split("void TravelNodeMap::loadNodeStore()", 1)[1]
        self.assertIn("pendingOutdoorWalkRepair[mapId].prune", load)
        self.assertIn("map->second.failed.emplace_back", load)

    def test_a_null_read_must_be_confirmed_empty_before_saving(self):
        load = SOURCE.split("void TravelNodeMap::loadNodeStore()", 1)[1].split("void TravelNodeMap::calcMapOffset()", 1)[0]
        for table in ("ai_playerbot_travelnode", "ai_playerbot_travelnode_link", "ai_playerbot_travelnode_path"):
            with self.subTest(table=table):
                self.assertRegex(load, rf'!confirmedEmpty\("SELECT COUNT\(\*\) FROM `{table}`"\)\)\s+'
                                       r'\{\s+emptyGraph\([^;]+;\s+return;')
        self.assertIn("return count && count->Fetch()[0].GetUInt64() == 0;", load)

    def test_load_keeps_each_saved_node_and_does_not_prune_for_costs(self):
        load = SOURCE.split("void TravelNodeMap::loadNodeStore()", 1)[1]
        self.assertRegex(load, r"addNode\(pos, .*?, true, false\)")
        self.assertEqual(len(re.findall(r"hasToGen = true;", load)), 1)
        self.assertIn("storedRows.links.emplace", load)
        self.assertIn("storedRows.points.emplace", load)

    def test_only_changed_rows_open_a_transaction(self):
        save = SOURCE.split("void TravelNodeMap::saveNodeStore(", 1)[1].split("void TravelNodeMap::loadNodeStore()", 1)[0]
        for table in ("nodes", "links", "points"):
            self.assertIn(f"VisitChangedTravelRows(storedRows.{table},", save)
        self.assertNotRegex(save, r'DELETE FROM ai_playerbot_travelnode(?:_link|_path)?"')
        self.assertLess(save.index("if (!writing)"), save.index("tbhost::travel::DbBegin()"))
        write = save.split("auto const execute =", 1)[1]
        self.assertLess(write.index("tbhost::travel::DbBegin()"), write.index("tbhost::travel::NodeExecute("))
        self.assertLess(save.index("CREATE TABLE IF NOT EXISTS ai_playerbot_travelnode_repair"),
                        save.index("tbhost::travel::DbBegin()"))

    def test_store_delta_uses_row_comparison_for_rebuilt_flights(self):
        delta = STORE.split("std::size_t VisitChangedTravelRows(", 1)[1]
        self.assertIn("TravelStoreRowsMatch(previous->second, row)", delta)

    def test_flight_cost_uses_endpoints_at_database_precision(self):
        taxi = SOURCE.split("void TravelNodeMap::generateTaxiPaths(", 1)[1].split(
            "void TravelNodeMap::removeLowNodes()", 1
        )[0]
        for endpoint in ("start", "end"):
            self.assertIn(f"ppath.push_back({endpoint}Point)", taxi)
            self.assertIn(f"atStorePrecision(*{endpoint}Node->getPosition())", taxi)
        self.assertIn('std::snprintf(text, sizeof(text), "%.6g", value)', STORE)

    def test_pruning_logs_elapsed_progress_and_indexes_discovery(self):
        prune = SOURCE.split("void TravelNodeMap::removeUselessPathMap(", 1)[1].split(
            "void TravelNodeMap::removeUselessPaths()", 1
        )[0]
        self.assertIn("TravelGenPruneProgressDue(now, lastLogMs)", prune)
        self.assertIn("%u/%u nodes done", prune)
        self.assertIn("cropUselessLinks(reportProgress)", prune)
        self.assertEqual(prune.count("getNodes(WorldPosition("), 1)
        self.assertIn("visited.insert(next).second", GRAPH)
        self.assertNotIn("std::find(openList.begin()", GRAPH)


if __name__ == "__main__":
    unittest.main()
