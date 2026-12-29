"""Check the transport policy is used by generation, storage and movement."""

from pathlib import Path
import re
import sqlite3
import subprocess
import tempfile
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

    def test_dock_probe_uses_a_query_created_after_loading_the_tiles(self):
        generation = body(NODES, "void TravelNodeMap::generateTransportNodes(")
        load = generation.index("dock.loadMapAndVMaps(dock, 0)")
        query = generation.index("NavMeshQueryScope dockMesh")
        snap = generation.index("dock.ClosestCorrectPoint(20.0f, 1.0f, *dockMesh.Query())")
        self.assertLess(load, query)
        self.assertLess(query, snap)

    def test_loading_a_dock_neighbour_refreshes_only_a_tile_the_build_owns(self):
        load = body(POSITION, "bool WorldPosition::loadMapAndVMap(")
        self.assertIn("GenTileTouched(mapId, x, y);", load.split("if (hasMmap)", 1)[1].split("return true;", 1)[0])
        touch = body(TILE_CORE, "inline void GenTileTouched(")
        self.assertIn("GenTileCache().Touch(", touch)
        self.assertNotIn("GenTileCache().Insert(", touch)

    def test_cleanup_keeps_both_docks_and_does_not_crop_the_reverse_ship_link(self):
        prune = body(NODES, "void TravelNodeMap::removeLowNodes(")
        self.assertIn("dockNodes.insert(node)", prune)
        self.assertIn("dockNodes.insert(target)", prune)
        self.assertIn("dockNodes.count(member)", prune)
        crop = body(NODES, "bool TravelNode::cropUselessLinks(")
        self.assertLess(crop.index("hasTransportLinkTo(farNode) || farNode->hasTransportLinkTo(this)"),
                        crop.index("removeLinkTo("))

    def test_other_special_routes_do_not_replace_a_ship_link(self):
        for name in ("generatePortalNodes", "generateTaxiPaths"):
            with self.subTest(name=name):
                generation = body(NODES, f"void TravelNodeMap::{name}(")
                self.assertIn("hasTransportLinkTo(", generation)

    def test_only_full_ship_scans_report_the_final_route_count(self):
        generation = body(NODES, "void TravelNodeMap::generateTransportNodes(")
        self.assertIn("if (!allowedCustomOnly)\n        shipRouteDocks = dockStats;", generation)
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        self.assertIn("shipRouteDocks = staged.shipRouteDocks;", upgrade)
        generate = body(NODES, "void TravelNodeMap::generateAll(")
        self.assertLess(generate.rindex("generateTaxiPaths();"), generate.index("reportShipRoutes();"))

    def test_failed_upgrade_counts_kept_ship_links_and_warns_only_if_there_are_none(self):
        load = body(NODES, "void TravelNodeMap::loadNodeStore(")
        self.assertIn("path.setLegacyTransport(legacyRide);", load)
        report = body(NODES, "void TravelNodeMap::reportShipRoutes(")
        self.assertRegex(
            report,
            r"path && path->getPathType\(\) == TravelNodePathType::transport\)\s*\{\s*"
            r"\+\+links;\s*legacyLinks \+= path->isLegacyTransport\(\);",
        )
        self.assertIn('SIZEFMTD " old links kept)"', report)
        self.assertIn('" links, " SIZEFMTD " of " SIZEFMTD " docks"', report)
        self.assertRegex(
            report,
            r'if \(!links && shipRouteDocks->hasPaths\)\s+sLog.outError\("TortoiseBots: bots will not use boats',
        )
        self.assertIn("transportUpgradeFailed ?", report)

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
        # Changed rule: one saved dock ride used to end the upgrade for good. The plan now decides each ride.
        self.assertRegex(
            load,
            r"if \(sPlayerbotAIConfig\.upgradeStoredShipRoutes && sPlayerbotAIConfig\.generateTravelNodes && "
            r"!saveNodes\.empty\(\)\)\s+transportUpgradeFailed = !upgradeStoredTransportLinks\(\);",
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
        self.assertIn("staged.generateTransportNodes(false, &ships);", upgrade)
        self.assertLess(upgrade.index("if (rides.empty())"), upgrade.index("tbhost::travel::DbBegin();"))
        self.assertLess(upgrade.index("tbhost::travel::DbCommit();"), upgrade.index("removeLinkTo("))
        self.assertIn("The travel map will keep any existing ship links.", upgrade)

    def test_a_stop_without_a_dock_no_longer_refuses_the_whole_upgrade(self):
        # Changed rule: one stop without a dock used to stop the upgrade of every ship. Each link is decided now.
        generation = body(NODES, "void TravelNodeMap::generateTransportNodes(")
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        self.assertLess(generation.index("ship->stops.push_back("), generation.index("if (dockCount < 2)"))
        self.assertIn("docks[i].has_value()", generation)
        for refusal in ("without a walkable dock", "no replacement route", "could not be joined", "would replace"):
            self.assertNotIn(refusal, upgrade)
        self.assertIn("ai::FindShipStop(", upgrade)
        self.assertLess(upgrade.index("ai::PlanShipUpgrade(saved, newRides)"), upgrade.index("tbhost::travel::DbBegin();"))
        self.assertLess(upgrade.index("if (writes.empty() && !plan.rideSaved)"), upgrade.index("tbhost::travel::DbBegin();"))
        self.assertRegex(upgrade, r"if \(plan\.replace\[i\]\)\s+oldLinks\[i\]\.first->removeLinkTo\(")

    def test_a_rerun_returns_before_the_first_write(self):
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        unchanged = upgrade.index("if (writes.empty() && removed.empty())")
        self.assertLess(unchanged, upgrade.index("tbhost::travel::DbBegin();"))
        self.assertLess(upgrade.index("carriesDockRide(node, entry)"), upgrade.index("hasWalkLink(node)"))
        self.assertNotIn("DELETE FROM ai_playerbot_travelnode_link WHERE type", upgrade)

    def test_a_saved_ride_counts_only_with_its_route_and_a_walk_at_both_docks(self):
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        route = upgrade.split("auto const hasRoute = ", 1)[1].split("};", 1)[0]
        policy = (ROOT / "ai/playerbot/policy/travel/TransportGraphPolicy.h").read_text()
        self.assertIn("return route.size() > 1 && IsShipAtArrival(shipStop, at(route[1]));", policy)
        self.assertIn("points.empty()", route)
        self.assertRegex(route, r"points\.front\(\)\.distance\(\*from->getPosition\(\)\) > kSavedDockReach\)\s+return false;")
        # The point the rider leaves by is checked against the ship's stop, not the last point against the dock.
        self.assertIn("ai::RideReachesShipStop(points, mapPoint(ride.path.getPathView().back()), mapPoint)", route)
        self.assertNotIn("kShipStopReach", route)
        self.assertNotIn("points.back()", route)
        self.assertIn("!path->isLegacyTransport(), hasRoute(node, to, entry, *path)});", upgrade)
        self.assertIn("ai::WalkReachesLand(walksTo, node, isDock), ai::WalkReachesLand(walksFrom, node, isDock)",
                      upgrade)
        self.assertIn("walksFrom[node].push_back(target);", upgrade)
        self.assertIn("walksTo[target].push_back(node);", upgrade)
        self.assertIn("ai::CanRide(ways.at(dock), ways.at(target))", upgrade)

    def test_the_rider_and_the_saved_ride_check_share_one_arrival_limit(self):
        self.assertIn("atDestinationDock = ai::IsShipAtArrival(", RIDE)
        self.assertNotRegex(RIDE, r"dock\.GetExactDist\(")

    def test_a_zero_cost_saved_ride_is_rebuilt_only_with_a_usable_replacement(self):
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        route = upgrade.split("auto const hasRoute = ", 1)[1].split("};", 1)[0]
        self.assertIn("!(path.getCost() > 0)", route)
        self.assertIn("path->getCost() > 0 && ai::CanRide(", upgrade)

    def test_a_zero_cost_saved_walk_cannot_connect_a_dock_to_land(self):
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        self.assertRegex(upgrade, r"return path\.getPathType\(\) == TravelNodePathType::walk && path\.getCost\(\) > 0;")
        self.assertRegex(upgrade, r"if \(usableWalk\(\*path\)\)\s+\{\s+walksFrom\[node\]")

    def test_a_new_dock_walk_never_ends_at_another_dock(self):
        # Both ends of every ride are dock nodes, so no anchor can share a node pair with a ship link.
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        start = upgrade.index("docks.insert(")
        end = upgrade.index("LinkTravelNodesDetour(")
        self.assertIn("if (!hasWalkLink(candidate) || !walksTo.count(candidate) || docks.count(candidate))",
                      upgrade[start:end])

    def test_the_upgrade_updates_the_incremental_save_baseline(self):
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        save = body(NODES, "void TravelNodeMap::saveNodeStore(")
        checked = upgrade.index("row->second != kStoredDockRide")
        for table in ("nodes", "links", "points"):
            self.assertLess(checked, upgrade.index(f"storedRows.{table}.merge(upgradedRows.{table})"))
        self.assertLess(checked, upgrade.index("storedNodeIds = std::move(ids)"))
        self.assertIn("filteredSavedMaps || transportWriteUnconfirmed", save)
        self.assertIn("TravelNodeLinkRow(*path)", save)
        self.assertIn("TravelNodeLinkRow(path)", body(NODES, "void SaveTravelNodeLink("))

    def test_the_upgrade_ends_with_one_summary_line(self):
        summary = body(NODES, "void LogShipUpgrade(")
        self.assertIn('TortoiseBots: stored ship routes: " SIZEFMTD " new links, " SIZEFMTD " old links kept.', summary)
        self.assertIn("sLog.outString(", summary)
        self.assertNotIn("sLog.outError(", summary)
        self.assertIn("++count > 10", summary)

    def test_graph_rides_have_no_unused_movement_state(self):
        self.assertNotIn("WaitForTransport", MOVE)
        self.assertNotIn("lastTransportEntry", MOVE)


class TransportUpgradePlay(unittest.TestCase):
    def test_zero_cost_links_cannot_replace_the_old_direction(self):
        upgrade = body(NODES, "bool TravelNodeMap::upgradeStoredTransportLinks(")
        walk = upgrade.split("auto const usableWalk", 1)[1].split("\n    };", 1)[0]
        ride = upgrade.split("auto const hasRoute", 1)[1].split("\n    };", 1)[0]
        code = r"""
#include "ai/playerbot/policy/travel/TransportGraphPolicy.h"
#include <cassert>
#include <cmath>
using uint64 = std::uint64_t;
enum class TravelNodePathType { walk, transport };
struct WorldPosition {
    std::uint32_t map;
    float x;
    std::uint32_t GetMapId() const { return map; }
    float distance(WorldPosition const& other) const { return std::abs(x - other.x); }
};
struct TravelNode {
    WorldPosition pos;
    std::uint32_t GetMapId() const { return pos.map; }
    WorldPosition const* getPosition() const { return &pos; }
};
struct TravelNodePath {
    TravelNodePathType type;
    float cost;
    std::vector<WorldPosition> points;
    uint64 getPathObject() const { return 41; }
    TravelNodePathType getPathType() const { return type; }
    float getCost() const { return cost; }
    auto const& getPathView() const { return points; }
};
struct Link { TravelNode* from; TravelNode* to; TravelNodePath path; };

int main()
{
    constexpr float kSavedDockReach = 20.0f;
    auto const mapPoint = [](WorldPosition const& point) { return ai::MapPoint{point.map, point.x, 0, 0}; };
    TravelNode first{{0, 10}}, second{{1, 20}};
    TravelNodePath forward{TravelNodePathType::transport, 30, {first.pos, second.pos}};
    TravelNodePath back{TravelNodePathType::transport, 30, {second.pos, first.pos}};
    std::vector<Link> rides{{&first, &second, forward}, {&second, &first, back}};
"""
        code += "\nauto const usableWalk" + walk + "\n};\nauto const hasRoute" + ride + "\n};"
        code += r"""
    std::vector<ai::SavedShipLink> saved{
        {10, 11, 41, 0, 1}, {11, 10, 41, 1, 0}, {10, 20, 41, 0, 0},
        {20, 10, 41, 0, 0}, {11, 21, 41, 1, 1}, {21, 11, 41, 1, 1}};
    forward.cost = 0;
    saved.push_back({20, 21, 41, 0, 1, true, hasRoute(&first, &second, 41, forward)});
    saved.push_back({21, 20, 41, 1, 0, true, hasRoute(&second, &first, 41, back)});
    std::vector<ai::NewShipRide> rebuilt{{20, 21, 41, 0, 1}, {21, 20, 41, 1, 0}};
    auto const repaired = ai::PlanShipUpgrade(saved, rebuilt);
    assert(repaired.write[0] && !repaired.write[1] && repaired.rideSaved);
    assert(std::count(repaired.replace.begin(), repaired.replace.end(), true) == 7);
    assert(repaired.replace[6] && !repaired.replace[7]);

    TravelNodePath dockWalk{TravelNodePathType::walk, 0, {}};
    ai::WalkMap<int> walksTo;
    if (usableWalk(dockWalk))
        walksTo[20].push_back(30);
    ai::DockWays const firstDock{ai::WalkReachesLand(walksTo, 20, [](int node) { return node < 30; }), true};
    rebuilt[0].usable = ai::CanRide(firstDock, {true, true});
    auto const waiting = ai::PlanShipUpgrade(saved, rebuilt);
    assert(!waiting.write[0] && !waiting.replace[0] && !waiting.replace[6]);

    rebuilt[0].usable = true;
    auto healthy = saved[6];
    healthy.whole = hasRoute(&first, &second, 41, rides[0].path);
    auto const unchanged = ai::PlanShipUpgrade({healthy, saved[7]}, rebuilt);
    assert(unchanged.rideSaved && !unchanged.write[0] && !unchanged.write[1]);
    assert(!unchanged.replace[0] && !unchanged.replace[1]);
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "play"
            built = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), "-x", "c++", "-", "-o", str(exe)],
                                   input=code, capture_output=True, text=True, timeout=60)
            self.assertEqual(built.returncode, 0, built.stderr)
            ran = subprocess.run([str(exe)], capture_output=True, text=True, timeout=15)
            self.assertEqual(ran.returncode, 0, ran.stderr)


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

    def refresh(self, replaced, rides):
        with self.db:
            for pair in replaced:
                for table in ("path", "link"):
                    delete = self.statement(self.upgrade, "DELETE FROM ai_playerbot_travelnode_" + table + " ")
                    self.db.execute(delete % pair)
            for start, end in rides:
                self.store_link(start, end, 7)

    def test_removes_only_the_replaced_rows_and_keeps_an_old_link_as_it_was(self):
        nodes, links, points = self.snapshot()
        replaced = {(20, 50), (30, 20)}
        self.refresh(replaced, [(20, 30), (30, 20)])
        new_nodes, new_links, new_points = self.snapshot()
        self.assertEqual(new_nodes, nodes)
        self.assertEqual([row for row in new_links if row[2] != 7], [row for row in links if row[:2] not in replaced])
        self.assertIn((50, 30), {row[:2] for row in new_links if row[2] == 3})
        self.assertEqual({row[:2] for row in new_links if row[2] == 7}, {(20, 30), (30, 20)})
        written = {(20, 30), (30, 20)}
        self.assertEqual([row for row in new_points if row[:2] not in written],
                         [row for row in points if row[:2] not in replaced])
        upgraded = self.snapshot()
        self.refresh([], [])
        self.assertEqual(self.snapshot(), upgraded)

    def test_a_failed_write_keeps_the_old_rows(self):
        old = self.snapshot()
        with self.assertRaises(sqlite3.IntegrityError):
            self.refresh({(20, 50)}, [(20, 30), (20, 30)])
        self.assertEqual(self.snapshot(), old)

    def test_first_save_stores_ship_arrivals_as_dock_rides(self):
        save = body(NODES, "void TravelNodeMap::saveNodeStore(")
        insert_node = self.statement(save, "REPLACE INTO ai_playerbot_travelnode ")
        insert_link = self.statement(save, "REPLACE INTO ai_playerbot_travelnode_link ")
        insert_point = self.statement(save, "REPLACE INTO ai_playerbot_travelnode_path ")
        dock_ride = int(re.search(r"kStoredDockRide = (\d+);", NODES)[1])
        fresh = sqlite3.connect(":memory:")
        self.addCleanup(fresh.close)
        fresh.executescript(re.sub(r" ENGINE=InnoDB DEFAULT CHARSET=utf8mb3", "", SCHEMA.replace("`world`.", "")))
        with fresh:
            fresh.execute(insert_node % (1, "first dock", 0, 0, 0, 0, 1))
            fresh.execute(insert_node % (2, "second dock", 1, 100, 0, 0, 1))
            fresh.execute(insert_link % (1, 2, dock_ride, 176310, 12, 0, 8, 1, 0, 0, 0))
            fresh.execute(insert_point % (1, 2, 0, 0, 0, 0, 0))
            fresh.execute(insert_point % (1, 2, 1, 1, 112, 0, 0))
        types = fresh.execute("SELECT type, COUNT(*) FROM ai_playerbot_travelnode_link GROUP BY type").fetchall()
        points = fresh.execute("SELECT nr,map_id,x FROM ai_playerbot_travelnode_path ORDER BY nr").fetchall()
        self.assertEqual(types, [(7, 1)])
        self.assertEqual(points, [(0, 0, 0), (1, 1, 112)])


if __name__ == "__main__":
    unittest.main()
