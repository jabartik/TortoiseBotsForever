"""The exit-portal check reads no landing for a bot that cannot use a portal, and each landing once.

Reading whether a landing is a capital reads the destination map's terrain. For a map with no live instance the core
builds that terrain from disk and drops it again on every call, and UseExitPortalAction::isUseful runs on the world
thread, so the whole server stood still. The pure rules are tested in tools/test_isolated_map_portal_policy.cpp; this
test pins the call sites.

Run:
  python3 tools/test_portal_landing_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ACTION = (ROOT / "ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp").read_text()
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text()
HOST_PATH = ROOT / "forever/src/host/TbHostPortalLandings.cpp"
HEADER_PATH = ROOT / "forever/src/host/TbHostPortalLandings.h"


def block(text, name):
    """The body of the first definition of `name`, matched by braces."""
    start = text.index(name)
    open_at = text.index("{", start)
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_at:i + 1]
    raise AssertionError("unbalanced body of " + name)


class PortalLandingWiringTest(unittest.TestCase):
    def test_the_action_reads_no_ground_itself(self):
        collect = block(ACTION, "CollectExitPortals(Player* bot")
        for read in ("HasAreaFlag(", "getHighestHostileLevelNear(", "getHostileSpawnCountNear("):
            self.assertNotIn(read, collect)
        self.assertIn("LandingMatters(", collect)
        self.assertIn("LandingOf(", collect)

    def test_the_landings_are_collected_only_behind_the_gates(self):
        pick = block(ACTION, "int PickExitPortal(")
        self.assertIn("PickExit(", pick)
        self.assertEqual(pick.count("CollectExitPortals("), 1)
        self.assertLess(pick.index("PickExit("), pick.index("CollectExitPortals("))
        self.assertIn("[&]", pick[:pick.index("CollectExitPortals(")])

    def test_the_server_reads_the_landings_at_start(self):
        self.assertIn("tbhost::portals::ReadLandingsAtBoot();", SCRIPTS)

    def test_the_boot_read_holds_each_destination_terrain(self):
        boot = block(HOST_PATH.read_text(), "void ReadLandingsAtBoot()")
        held = boot.index("std::shared_ptr<TerrainInfo> const terrain = TerrainMgr::Instance().LoadTerrain(")
        self.assertLess(held, boot.index("LandingOf("))

    def test_the_header_resolves_without_the_engine_build(self):
        # TbScripts.cpp includes it in both builds; only the engine build has ai/ itself on the include path.
        own = [line.split('"')[1] for line in HEADER_PATH.read_text().splitlines()
               if line.startswith('#include "') and "playerbot/" in line]
        self.assertTrue(own)
        for path in own:
            self.assertTrue(path.startswith("ai/playerbot/"), path)

    def test_a_landing_counts_the_hostile_spawns(self):
        # The spawn index stores level 0 for every spawn, so a highest-level read told an enemy capital from the bot's
        # own never: both answered 0 and the nearer portal won.
        read = block(HOST_PATH.read_text(), "ai::isolated_portal::Landing LandingOf(")
        self.assertIn("getHostileSpawnCountNear(", read)
        self.assertNotIn("getHighestHostileLevelNear(", read)

    def test_a_landing_is_read_with_its_tile_loaded(self):
        # The core asks for a building's area before it loads a tile: a first read without the tile answers with the
        # open ground's area, and that answer would be kept.
        read = block(HOST_PATH.read_text(), "ai::isolated_portal::Landing LandingOf(")
        load = read.index("->LoadMapAndVMap(")
        ask = read.index("HasAreaFlag(")
        self.assertLess(load, ask)
        self.assertLess(ask, read.index("->UnloadMap("))


if __name__ == "__main__":
    unittest.main()
