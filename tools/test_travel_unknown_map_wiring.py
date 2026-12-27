"""Source checks for unknown maps in the travel graph. A live startup tests the core calls."""

import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
AI = ROOT / "ai/playerbot"
POSITION_CPP = (AI / "WorldPosition.cpp").read_text()
POSITION_H = (AI / "WorldPosition.h").read_text()
NODES = (AI / "TravelNode.cpp").read_text()
TRAVEL = (AI / "TravelMgr.cpp").read_text()
RELOCATE = (ROOT / "forever/src/host/TbHostRelocate.cpp").read_text()


def body(source, signature):
    before, after = source.split(signature, 1)
    indent = before.rsplit("\n", 1)[-1]
    return after.split("{", 1)[1].split("\n" + indent + "}", 1)[0]


class TravelUnknownMapWiringTest(unittest.TestCase):
    def test_spawn_finders_check_the_loaded_map_before_keeping_a_spawn(self):
        for kind in ("Creature", "GameObject"):
            with self.subTest(kind=kind):
                code = body(POSITION_CPP, f"bool FindPoint{kind}Data::operator()")
                self.assertRegex(code, r"LookupEntry\(spawnLocation\.mapId\)[^\n]*\n\s*return false;")
                self.assertLess(code.index("sMapStore.LookupEntry(spawnLocation.mapId)"),
                                code.index("data.push_back"))

    def test_get_map_checks_the_entry_before_loading_tiles_or_using_it(self):
        code = body(POSITION_H, "Map* getMap(uint32 instanceId) const")
        self.assertRegex(code, r"if \(!entry\)\s+return nullptr;")
        self.assertLess(code.index("if (!entry)"), code.index("loadMapAndVMap"))
        self.assertLess(code.index("if (!entry)"), code.index("Instanceable()"))

    def test_is_dungeon_checks_the_entry(self):
        code = body(POSITION_H, "bool isDungeon()")
        self.assertIn("return entry && entry->IsDungeon();", code)

    def test_map_and_terrain_reads_accept_null(self):
        for helper, guard in (
            ("float WorldPosition::TerrainHeight(", "if (!map)"),
            ("float WorldPosition::TerrainWaterOrGroundLevel(", "if (!terrain)"),
            ("bool WorldPosition::MapLineOfSightHit(", "if (!map)"),
        ):
            with self.subTest(helper=helper):
                self.assertTrue(body(POSITION_CPP, helper).lstrip().startswith(guard))

    def test_portal_checks_precede_node_creation(self):
        code = body(NODES, "void TravelNodeMap::generatePortalNodes()")
        self.assertIn("getGameObjectsNear(0, 0, &skippedMaps)", code)
        static, spell = code.split("//Portal spell destinations.")
        for portal_kind in (static, spell):
            self.assertLess(portal_kind.index("if (!acceptTravelMap(outPos.GetMapId()))"),
                            portal_kind.index("addNode("))

    def test_saved_graph_drops_links_with_waypoints_on_unknown_maps(self):
        code = body(NODES, "void TravelNodeMap::loadNodeStore()")
        waypoints = code.split("FROM `ai_playerbot_travelnode_path`", 1)[1]
        self.assertIn("if (!acceptTravelMap(mapId))", code.split(">> Loaded", 1)[0])
        self.assertRegex(waypoints, r"if \(!acceptTravelMap\(mapId\)\)\s+\{\s+startNode->removeLinkTo\(endNode, true\);")

    def test_map_skips_have_one_summary(self):
        code = body(NODES, "void TravelNodeMap::reportSkippedMaps()")
        self.assertEqual(NODES.count("Maps missing from loaded client data"), 1)
        self.assertIn("std::to_string(mapId)", code)
        self.assertIn("total += count;", code)
        self.assertIn("skippedMaps.clear();", code)

    def test_startup_caches_guard_map_reads_and_out_of_map_destinations(self):
        taxi = body(TRAVEL, "void TravelMgr::LoadTaxiNodeZones()")
        self.assertLess(taxi.index("sMapStore.LookupEntry(node->ContinentID)"), taxi.index("GetZoneAndAreaId("))
        fish = body(TRAVEL, "void TravelMgr::LoadFishLocations()")
        self.assertLess(fish.index("sMapStore.LookupEntry(mapId)"), fish.index("fishPoints.emplace_back("))
        starts = body(RELOCATE, "void LoadStartZones()")
        self.assertLess(starts.index("sMapStore.LookupEntry(loc.GetMapId())"), starts.index("GetZoneAndAreaId("))


if __name__ == "__main__":
    unittest.main()
