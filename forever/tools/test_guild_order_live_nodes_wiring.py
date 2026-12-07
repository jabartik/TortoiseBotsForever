"""Wiring pins for walking only to live herb/ore node spots: the spawn id kept
on each node point, the map pool/respawn check at the next-spot pick, the
fallback when no node in the zone is live, and the pure decision it calls."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
FARM = (ROOT / "forever/src/host/TbHostGuildOrderFarm.cpp").read_text()
PURE = (ROOT / "forever/src/host/TbHostGuildOrderFarmPure.h").read_text()
DOCS = (ROOT / "docs/play/guild-orders.md").read_text()


class LiveNodeWiring(unittest.TestCase):
    def test_pure_rule_has_no_core_headers(self):
        self.assertIn("bool FarmNodeLive(", PURE)
        self.assertIn("spawnId == 0", PURE)
        self.assertIn("pooled && !pooledSpawned", PURE)
        self.assertIn("respawnTime <= now", PURE)
        for core in ("Player.h", "ObjectMgr.h", "Map.h", "PoolMgr.h"):
            self.assertNotIn('#include "%s"' % core, PURE)
        self.assertTrue((ROOT / "forever/tools/test_guild_order_live_nodes_pure.cpp").exists())

    def test_node_points_keep_their_gameobject_spawn_id(self):
        self.assertIn('#include "host/TbHostGuildOrderFarmPure.h"', FARM)
        self.assertIn("uint64_t spawnId = 0;", FARM)
        self.assertIn("uint64_t spawnId) -> bool", FARM)
        self.assertIn("farmPoint.spawnId = spawnId;", FARM)
        # The gameobject pass supplies its own spawn row; creature points pass 0.
        self.assertIn("LookupEntry(areaId) : nullptr, spawnId);", FARM)
        self.assertIn("LookupEntry(areaId) : nullptr, 0))", FARM)

    def test_pick_checks_the_bots_own_map_pool_and_respawn(self):
        self.assertIn("FarmNodeLive(point.spawnId, pooled, pooledSpawned,", FARM)
        self.assertIn("map->GetPoolData().IsSpawnedObject<GameObject>(point.spawnId)", FARM)
        self.assertIn("sPoolMgr->IsPartOfAPool<GameObject>(point.spawnId)", FARM)
        self.assertIn("map->GetGORespawnTime(point.spawnId)", FARM)
        self.assertIn("map->GetId() != point.mapId", FARM)
        self.assertIn("Map* const map = bot->GetMap();", FARM)

    def test_pick_skips_dead_nodes_and_falls_back(self):
        self.assertIn("bool const onlyLive = nodeCount > 0 && liveCount > 0;", FARM)
        self.assertIn('"[W9] live-nodes bot={} item={} zone={} live={} total={}"', FARM)
        self.assertIn("if ((onlyLive && !live[i]) || trip.tried.count(i))", FARM)
        self.assertEqual(FARM.count("onlyLive && !live[i]"), 3)

    def test_docs_say_only_live_nodes_are_walked(self):
        self.assertIn("a node that belongs to a pool and is not that pool's current spawn", DOCS)
        self.assertIn("waiting to respawn, is skipped", DOCS)


if __name__ == "__main__":
    unittest.main()
