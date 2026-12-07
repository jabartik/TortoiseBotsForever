#!/usr/bin/env python3
"""Wiring and behaviour checks for choosing a farm zone by its live nodes.

The plan counts the item's live node spawns in each zone once, from the map's
pool and respawn data (no grid loads), ranks a zone with live nodes before one
whose nodes are all spent at a similar journey, and the farm leg leaves a zone
with none as soon as it stands there. The pure ordering and pick rules are
compiled and run here.

Run:
  python3 -m unittest forever/tools/test_guild_order_live_zone_wiring.py
  python3 forever/tools/test_guild_order_live_zone_wiring.py --mutate   # must FAIL
"""
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
MUTATE = False

FARM = ROOT / "forever/src/host/TbHostGuildOrderFarm.cpp"
CONTRACT = ROOT / "runtime/GuildOrderContract.h"
SOURCES_POLICY = ROOT / "runtime/GuildOrderSourcesPolicy.h"
GIVEUP_POLICY = ROOT / "runtime/GuildOrderGiveUpPolicy.h"
DOCS = ROOT / "docs/play/guild-orders.md"
SOURCES_TEST = ROOT / "tools/test_guild_order_sources_policy.cpp"
FARM_ZONE_TEST = ROOT / "tools/test_guild_order_farm_zone.cpp"


def read(path):
    return path.read_text(encoding="utf-8")


def compile_and_run(source, name):
    if shutil.which("g++") is None:
        raise unittest.SkipTest("no g++")
    build = pathlib.Path(tempfile.mkdtemp(prefix="guild-order-live-zone-"))
    command = ["g++", "-std=c++20", "-O1", "-Wall", "-Wextra", "-I", str(ROOT)]
    command += [str(source), "-o", str(build / name)]
    built = subprocess.run(command, capture_output=True, text=True, timeout=180)
    if built.returncode != 0:
        raise AssertionError("compile failed:\n" + built.stdout + built.stderr)
    ran = subprocess.run([str(build / name)], capture_output=True, text=True, timeout=120)
    if ran.returncode != 0:
        raise AssertionError("the pure test failed:\n" + ran.stdout + ran.stderr)


class TestGuildOrderLiveZone(unittest.TestCase):
    def test_pure_rules_build_and_pass(self):
        compile_and_run(SOURCES_TEST, "test_guild_order_sources_policy")
        compile_and_run(FARM_ZONE_TEST, "test_guild_order_farm_zone")

    def test_zone_carries_the_live_node_count(self):
        contract = read(CONTRACT)
        if MUTATE:
            contract = contract.replace("int32_t liveNodes = -1;", "")
        self.assertIn("int32_t liveNodes = -1;", contract)
        self.assertIn("ZoneNoNodes", contract)
        self.assertIn('case OrderReason::ZoneNoNodes: return "no-nodes";', contract)

    def test_same_journey_bucket_ranks_live_nodes_first(self):
        policy = read(SOURCES_POLICY)
        if MUTATE:
            policy = policy.replace("if (a.liveNodes >= 0 && b.liveNodes >= 0 && a.liveNodes != b.liveNodes)",
                                    "if (false)")
        self.assertIn("kFarmLiveJourneyBucketSeconds", policy)
        self.assertIn("return a.liveNodes > b.liveNodes;", policy)
        self.assertIn("FarmLiveJourneyBucket(a.travelSeconds)", policy)
        self.assertIn("FarmLiveJourneyBucket(b.travelSeconds)", policy)

    def test_plan_counts_nodes_with_the_pick_rule_and_map_pools(self):
        farm = read(FARM)
        if MUTATE:
            farm = farm.replace("if (NodePointLive(map, point))", "if (false)")
        # The count reads the same pool and respawn facts the point pick does,
        # from the map, and only for node points.
        self.assertIn("int32_t CountLiveZoneNodes(", farm)
        self.assertIn("point.spawnId == 0", farm)
        self.assertIn("if (NodePointLive(map, point))", farm)
        self.assertIn("map->GetPoolData().IsSpawnedObject<GameObject>(point.spawnId)", farm)
        self.assertIn("sPoolMgr->IsPartOfAPool<GameObject>(point.spawnId)", farm)
        self.assertIn("map->GetGORespawnTime(point.spawnId)", farm)
        # Counted once while the plan's zones are built, not per point pick.
        self.assertIn("zone.liveNodes = CountLiveZoneNodes(index, itemId, zoneId, botPos.GetMapId(), bot->GetMap());",
                      farm)

    def test_a_dead_zone_moves_on_at_once(self):
        farm = read(FARM)
        if MUTATE:
            farm = farm.replace("if (trigger == ZoneMoveTrigger::None && inZone && listed && plan.zones[listedIndex].liveNodes == 0)",
                                "if (false)")
        self.assertIn("plan.zones[listedIndex].liveNodes == 0", farm)
        self.assertIn("trigger = ZoneMoveTrigger::NoNodes;", farm)
        self.assertIn("NextLiveZonePick(plan.zones,", farm)
        self.assertIn('"[W9] zone-no-nodes bot={} item={} zone={} next={} live=0', farm)
        policy = read(GIVEUP_POLICY)
        self.assertIn("inline size_t NextLiveZonePick(", policy)
        self.assertIn("if (zones[i].liveNodes > 0)", policy)
        self.assertIn("if (trigger == ZoneMoveTrigger::NoNodes)", policy)

    def test_docs_name_the_live_zone_rule_and_reason(self):
        docs = read(DOCS)
        self.assertIn("no-nodes", docs)
        self.assertIn("moves to the next zone with a live node instead of walking dead points", docs)


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        MUTATE = True
        sys.argv.remove("--mutate")
    unittest.main()
