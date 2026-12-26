"""Check the transport policy is used by generation, storage and movement."""

from pathlib import Path
import re
import sqlite3
import unittest


ROOT = Path(__file__).resolve().parents[1]
NODES = (ROOT / "ai/playerbot/TravelNode.cpp").read_text()
POSITION = (ROOT / "ai/playerbot/WorldPosition.cpp").read_text()
TRAVEL_CORE = (ROOT / "forever/src/host/travel/TbTravelCore.cpp").read_text()
TILE_CORE = (ROOT / "forever/src/host/travel/TbTravelNodeCore.h").read_text()
CONFIG = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text()
DIST = (ROOT / "forever/conf/aiplayerbot.conf.dist").read_text()
RELEASE_NOTES = (ROOT / "docs/server/release-notes-1.0.md").read_text()
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
RIDE = (ROOT / "forever/src/host/TbHostTransport.cpp").read_text()
SCHEMA = (ROOT / "forever/sql/world/2026_11_23_00_tortoisebots_travelnodes.sql").read_text()


def body(source, name):
    return source.split(name, 1)[1].split("\n}", 1)[0]


class TransportGraphWiring(unittest.TestCase):
    def test_generation_requires_a_stop_flag_wait_and_dock(self):
        generation = body(NODES, "void TravelNodeMap::generateTransportNodes(")
        self.assertIn("point->Flags", generation)
        self.assertIn("point->Delay", generation)
        self.assertLess(generation.index("ai::TransportStopDelay("), generation.index("ClosestCorrectPoint("))
        self.assertLess(generation.index("ClosestCorrectPoint("), generation.index("addNode("))

    def test_dock_search_queries_the_mesh_after_loading_nearby_tiles(self):
        generation = body(NODES, "void TravelNodeMap::generateTransportNodes(")
        load = "dock.loadMapAndVMaps(dock, 0);"
        query = "tbhost::travel::NavMeshQueryScope dockMesh(dock.GetMapId(), 0);"
        snap = "dock.ClosestCorrectPoint(20.0f, 1.0f, *dockMesh.Query())"
        for step in (load, query, snap):
            self.assertIn(step, generation)
        self.assertLess(generation.index(load), generation.index(query))
        self.assertLess(generation.index(query), generation.index(snap))
        self.assertIn("if (!dockMesh.Ready() ||", generation)
        correct = body(POSITION, "bool WorldPosition::ClosestCorrectPoint(float maxRange, float maxHeight, dtNavMeshQuery")
        self.assertIn("query.findNearestPoly(", correct)

    def test_saved_graph_upgrade_tracks_tiles_from_scope_construction(self):
        startup = body(TRAVEL_CORE, "void LoadGraph()")
        self.assertLess(startup.index("GenTileScope tileScope;"), startup.index("sTravelNodeMap.loadNodeStore();"))
        self.assertIn("GenTileScope() { Active() = this; }", TILE_CORE)
        opened = body(TILE_CORE, "inline void GenTileOpened(")
        self.assertRegex(opened, r"if \(!GenTileScope::Active\(\)\)\s+return;\s+"
                                  r"if \(std::optional<std::uint64_t> evicted = GenTileCache\(\)\.Insert\(")
        tile_load = body(POSITION, "bool NavMeshLoadTile(")
        self.assertRegex(tile_load, r"if \(result == MMAP::LoadResult::Success\)\s+"
                                    r"tbhost::travel::GenTileOpened\(mapId, x, y\);\s+"
                                    r"else\s+tbhost::travel::GenTileTouched\(mapId, x, y\);")

    def test_generation_links_one_lap_with_ride_cost(self):
        generation = body(NODES, "void TravelNodeMap::generateTransportNodes(")
        self.assertIn("ai::ForEachTransportRide(", generation)
        self.assertIn("ride.seconds", generation)
        self.assertIn("travelPath.setComplete(true);", generation)

    def test_custom_refresh_keeps_a_ride_at_the_same_stored_cost(self):
        generation = body(NODES, "void TravelNodeMap::generateTransportNodes(")
        self.assertIn("savedCost <= cost || ai::TravelStoreFloatsMatch(savedCost, cost)", generation)

    def test_graph_walk_ends_at_the_boarding_point(self):
        route = body(NODES, "TravelPath TravelNodeRoute::buildPath(")
        self.assertIn("travelPath.addPoint(*prevNode->getPosition(), PathNodeType::NODE_NODE);", route)
        special = body(NODES, "bool TravelPath::UpcommingSpecialMovement(")
        self.assertIn("startPos.distance(startP->point) < INTERACTION_DISTANCE", special)
        self.assertIn("nextP->type == PathNodeType::NODE_TRANSPORT", special)
        self.assertIn("destinationDock", MOVE)
        self.assertIn("rs.destinationDock", RIDE)

    def test_minimal_move_keeps_the_boarding_point_and_destination(self):
        minimal = body(MOVE, "bool MovementAction::MinimalMove(")
        self.assertIn("StartGraphRide(ai, *nextStep, *exitStep, lastMove)", minimal)
        self.assertIn("it->type == PathNodeType::NODE_TRANSPORT && nextStep != walkStart", minimal)

    def test_dev_ship_hops_become_one_ride_to_the_far_stop(self):
        route = body(NODES, "TravelPath TravelNodeRoute::buildPath(")
        legacy = route.split("if (nodePath->isLegacyTransport())", 1)[1]
        self.assertIn("ai::FindLegacyRideEnd(", legacy)
        self.assertIn("nodes[ride.stop - 1]->GetPathTo(nodes[ride.stop])", legacy)
        self.assertIn("points.empty() ? *nodes[ride.stop]->getPosition() : points.back()", legacy)
        self.assertIn("travelPath.addPoint(stop, PathNodeType::NODE_TRANSPORT, entry);", legacy)
        self.assertIn("index = ride.last;", legacy)
        self.assertNotIn("upgradeStoredShipRoutes", route)
        load = body(NODES, "void TravelNodeMap::loadNodeStore(")
        self.assertIn("path.setLegacyTransport(legacyRide);", load)

    def test_a_stored_graph_upgrades_only_when_enabled_and_after_loading_all_path_points(self):
        load = body(NODES, "void TravelNodeMap::loadNodeStore(")
        self.assertRegex(
            load,
            r"if \(sPlayerbotAIConfig\.upgradeStoredShipRoutes && sPlayerbotAIConfig\.generateTravelNodes &&\s+"
            r"!saveNodes\.empty\(\) && \(hasLegacyRides \|\| !hasDockRides\)\)\s+"
            r"transportUpgradeFailed = !upgradeStoredTransportLinks\(\);",
        )
        self.assertLess(load.index("path->appendPathPoint("), load.index("upgradeStoredTransportLinks("))
        self.assertIn('GetBoolDefault("AiPlayerbot.UpgradeStoredShipRoutes", false)', CONFIG)
        self.assertIn("AiPlayerbot.UpgradeStoredShipRoutes = 0", DIST)

    def test_startup_reads_the_ship_upgrade_setting_before_loading_travel_data(self):
        initialize = body(CONFIG, "bool PlayerbotAIConfig::Initialize(")
        setting = 'upgradeStoredShipRoutes = config.GetBoolDefault("AiPlayerbot.UpgradeStoredShipRoutes", false);'
        self.assertLess(
            initialize.index(setting),
            initialize.index("sTravelMgr.LoadQuestTravelTable();"),
        )

    def test_release_notes_tell_admins_to_enable_the_opt_in_upgrade(self):
        note = next((item for item in RELEASE_NOTES.split("\n- ") if "AiPlayerbot.UpgradeStoredShipRoutes" in item), "")
        self.assertRegex(note, r"`AiPlayerbot\.UpgradeStoredShipRoutes` ships as `0`\.\s+Set it to `1`")

    def test_startup_keeps_terrain_until_direct_navmesh_tiles_are_released(self):
        startup = body(TRAVEL_CORE, "void LoadGraph()")
        tile_load = body(POSITION, "bool NavMeshLoadTile(")
        scope = TILE_CORE.split("class GenTileScope", 1)[1].split("\n};", 1)[0]

        self.assertLess(startup.index("GenTileScope tileScope;"), startup.index("sTravelNodeMap.loadNodeStore();"))
        self.assertIn("scope->HoldTerrain(mapId)", tile_load)
        self.assertLess(tile_load.index("scope->HoldTerrain(mapId)"), tile_load.index("->loadMap("))
        self.assertIn("_terrains.try_emplace(mapId)", scope)
        self.assertIn("TerrainMgr::Instance().LoadTerrain(mapId)", scope)
        self.assertIn("std::unordered_map<uint32, std::shared_ptr<TerrainInfo>> _terrains;", scope)
        self.assertIn("GenTileUnload(key);", scope.split("~GenTileScope()", 1)[1].split("\n    }", 1)[0])

    def test_the_upgrade_stages_rides_and_only_replaces_them_after_commit(self):
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        self.assertIn("staged.generateTransportNodes(false, &incompleteShips);", upgrade)
        self.assertLess(upgrade.index("if (rides.empty())"), upgrade.index("tbhost::travel::DbBegin();"))
        self.assertLess(upgrade.index("tbhost::travel::DbCommit();"), upgrade.index("removeLinkTo("))
        self.assertIn("keep the old ship links", NODES)

    def test_the_upgrade_keeps_old_routes_when_a_stop_cannot_be_built(self):
        generation = body(NODES, "void TravelNodeMap::generateTransportNodes(")
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        self.assertRegex(generation,
                         r"if \(incompleteShips && dockCount != stopCount\)\s+incompleteShips->insert\(entry\);")
        self.assertLess(upgrade.index("incompleteShips.count(path->getPathObject())"),
                        upgrade.index("tbhost::travel::DbBegin();"))

    def test_a_new_dock_walk_avoids_both_directions_of_a_ship_link(self):
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        self.assertIn("rideKeys.emplace(", upgrade)
        start = upgrade.index("rideKeys.emplace(")
        end = upgrade.index("LinkTravelNodesDetour(")
        anchor = upgrade[start:end]
        self.assertIn("rideKeys.count({dockId, candidateId, 0})", anchor)
        self.assertIn("rideKeys.count({candidateId, dockId, 0})", anchor)

    def test_the_upgrade_updates_the_incremental_save_baseline(self):
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        save = body(NODES, "void TravelNodeMap::saveNodeStore(")
        checked = upgrade.index("stored->Fetch()[0].GetUInt8() != kStoredDockRide")
        for table in ("nodes", "links", "points"):
            self.assertLess(checked, upgrade.index(f"storedRows.{table}.merge(upgradedRows.{table})"))
        self.assertLess(checked, upgrade.index("storedNodeIds = std::move(ids)"))
        self.assertIn("filteredSavedMaps || transportWriteUnconfirmed", save)
        self.assertIn("TravelNodeLinkRow(*path)", save)
        self.assertIn("TravelNodeLinkRow(path)", body(NODES, "void SaveTravelNodeLink("))

    def test_graph_rides_have_no_unused_movement_state(self):
        self.assertNotIn("WaitForTransport", MOVE)
        self.assertNotIn("lastTransportEntry", MOVE)


class TransportStoreSql(unittest.TestCase):
    def setUp(self):
        self.db = sqlite3.connect(":memory:")
        self.addCleanup(self.db.close)
        self.db.executescript(re.sub(r" ENGINE=InnoDB DEFAULT CHARSET=utf8mb3", "", SCHEMA.replace("`world`.", "")))
        self.upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        self.save_link = body(NODES, "void SaveTravelNodeLink(")
        self.insert_node = self.statement(self.upgrade, "INSERT INTO ai_playerbot_travelnode ")
        self.insert_link = self.statement(self.save_link, "INSERT INTO ai_playerbot_travelnode_link ")
        self.insert_point = self.statement(self.save_link, "INSERT INTO ai_playerbot_travelnode_path ")

        with self.db:
            for node_id in (10, 20, 30, 40, 50):
                self.db.execute(self.insert_node % (node_id, "stored node", 0, node_id, 0, 0, 1))
            self.store_link(10, 20, 1)
            self.store_link(30, 40, 1)
            self.store_link(10, 40, 4)
            self.store_link(20, 50, 3)
            self.store_link(50, 30, 3)
            self.store_link(30, 20, 3)

    @staticmethod
    def statement(source, prefix):
        match = re.search(r'("' + re.escape(prefix) + r'[^"]*"(?:\s*"[^"]*")*)', source)
        return "".join(re.findall(r'"([^"]*)"', match[1])).replace("%llu", "%u")

    def store_link(self, start, end, kind):
        self.db.execute(self.insert_link % (start, end, kind, 176310 if kind in (3, 7) else 0, 12, 0, 8, 1, 0, 0, 0))
        for index, x in enumerate((start, end)):
            self.db.execute(self.insert_point % (start, end, index, 0, x, 0, 0))

    def snapshot(self):
        return [self.db.execute("SELECT * FROM ai_playerbot_travelnode" + suffix + " ORDER BY 1,2").fetchall()
                for suffix in ("", "_link", "_path")]

    def refresh(self, conflict=False):
        types = {row[0] for row in self.db.execute("SELECT type FROM ai_playerbot_travelnode_link")}
        if 3 not in types and 7 in types:
            return False
        with self.db:
            for table in ("path", "link"):
                delete = self.statement(self.upgrade, "DELETE FROM ai_playerbot_travelnode_" + table + " ")
                self.db.execute(delete % (3, 7))
            self.store_link(10 if conflict else 20, 20 if conflict else 30, 7)
            self.store_link(30, 20, 7)
        return True

    def test_replaces_only_ship_rows_once(self):
        nodes, links, points = self.snapshot()
        old_pairs = {(row[0], row[1]) for row in links if row[2] == 3}
        self.assertTrue(self.refresh())
        new_nodes, new_links, new_points = self.snapshot()
        self.assertEqual(new_nodes, nodes)
        self.assertEqual([row for row in new_links if row[2] != 7], [row for row in links if row[2] != 3])
        self.assertEqual({(row[0], row[1]) for row in new_links if row[2] == 7}, {(20, 30), (30, 20)})
        self.assertEqual([row for row in new_points if row[:2] not in {(20, 30), (30, 20)}],
                         [row for row in points if row[:2] not in old_pairs])
        upgraded = self.snapshot()
        self.assertFalse(self.refresh())
        self.assertEqual(self.snapshot(), upgraded)

    def test_a_failed_write_keeps_the_old_rows(self):
        old = self.snapshot()
        with self.assertRaises(sqlite3.IntegrityError):
            self.refresh(conflict=True)
        self.assertEqual(self.snapshot(), old)


if __name__ == "__main__":
    unittest.main()
