#!/usr/bin/env python3
"""Wiring pins for the post-revive rescue's destination choice (#1075).

The rule itself is pure: ai/playerbot/policy/death/RelocationPolicy.h (checked by
tools/test_relocation_policy.cpp). This file pins where the host applies it: both sub-10 destinations are
filtered, a live farm order's map bounds both of them too, and a refused rescue leaves the bot's party whole.

Run: python3 -m unittest forever/tools/test_relocate_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
HOST_PATH = ROOT / "forever/src/host/TbHostRelocate.cpp"
POLICY_PATH = ROOT / "ai/playerbot/policy/death/RelocationPolicy.h"


def read(path):
    if not path.exists():
        raise AssertionError("missing " + str(path))
    return path.read_text()


HOST = read(HOST_PATH)
POLICY = read(POLICY_PATH)


def region(text, start, end):
    begin = text.index(start)
    return text[begin:text.index(end, begin)]


class RescueDestinations(unittest.TestCase):
    def test_both_destinations_are_filtered(self):
        body = region(HOST, "bool MoveToStart(", "// A bot working a farm order")
        self.assertIn("CachedStartZoneArea(bot->GetRace(), bot->GetClass(), startZone, startArea)", body)
        self.assertIn("IsolatedRescuePoint(info->createPosition.Loc, startZone, startArea)", body)
        self.assertIn("IsolatedRescuePoint(bot->m_homebind, homeBindZone, bot->m_homebindAreaId)", body)
        self.assertIn("homeBindZone = StoredZoneOf(bot->m_homebindAreaId)", body)
        self.assertIn("ChooseRescueDestination", body)

    def test_start_zones_are_cached_at_startup(self):
        header = read(ROOT / "forever/src/host/TbHostRelocate.h")
        self.assertIn("void LoadStartZones();", header)
        body = region(HOST, "void LoadStartZones()", "bool PostRevive(")
        self.assertIn("sPlayerbotAIConfig.isolatedStartZones.empty()", body)
        self.assertIn("sObjectMgr->GetPlayerInfo(race->ID, playerClass)", body)
        self.assertIn("sTerrainMgr.GetZoneAndAreaId(phaseShift, zoneId, areaId", body)
        self.assertIn("cache[StartZoneKey(uint8(race->ID), uint8(playerClass))]", body)
        self.assertIn('TC_LOG_INFO("tortoisebots", "TortoiseBots: cached {} race/class start zones for the isolated-zone rescue", cached)', body)
        self.assertNotIn("%u", body)
        scripts = read(ROOT / "forever/src/TbScripts.cpp")
        self.assertIn("TortoiseBots::relocate::LoadStartZones();", scripts)
        lookup = region(HOST, "bool CachedStartZoneArea(", "// The terrain answer for a point")
        self.assertIn("StartZoneAreaCache().find(StartZoneKey(race, playerClass))", lookup)

    def test_start_zones_are_cached_again_on_a_config_reload(self):
        scripts = read(ROOT / "forever/src/TbScripts.cpp")
        hook = region(scripts, "void OnConfigLoad(bool reload) override", "// `reload all` is the operator's")
        engine_reload = hook.index("LoadEngineConfig();")
        self.assertIn("TortoiseBots::relocate::LoadStartZones();", hook[engine_reload:])

    def test_a_destination_is_judged_on_stored_answers_and_a_loaded_grid(self):
        # A validated spot carries its row zone and landed area, the bind its stored area, and the terrain is read
        # only where its grid is already loaded, so a rescue never puts a tile load on the world thread and a cold
        # grid cannot pass as an allowed destination.
        helper = region(HOST, "bool IsolatedRescuePoint(", "// The validated rescue point filter")
        self.assertNotIn("GetArea()", helper)
        self.assertIn("LoadedTerrainAt(loc, liveZoneId, liveAreaId)", helper)
        self.assertIn("JudgeRescuePoint(storedZoneId, storedAreaId, liveZoneId, liveAreaId", helper)
        self.assertIn("RescuePointVerdict::Unplaceable", helper)
        self.assertIn("return true;", helper)
        terrain = region(HOST, "bool LoadedTerrainAt(", "// True when the point must be skipped")
        self.assertIn("sMapMgr->FindMap", terrain)
        self.assertIn("IsGridLoaded", terrain)
        self.assertIn("GetZoneAndAreaId", terrain)
        alt = read(ROOT / "forever/src/host/TbHostAltLevelZone.cpp")
        self.assertIn("spot.area = loaded.area;", alt)

    def test_an_empty_list_costs_no_terrain_read(self):
        # The shipped default has no listed zone: the filter passes the point before reading any terrain.
        helper = region(HOST, "bool IsolatedRescuePoint(", "// The validated rescue point filter")
        short_circuit = "if (sPlayerbotAIConfig.isolatedStartZones.empty())"
        self.assertIn(short_circuit, helper)
        self.assertLess(helper.index(short_circuit), helper.index("LoadedTerrainAt"))
        self.assertLess(helper.index(short_circuit), helper.index("JudgeRescuePoint"))

    def test_farm_order_bounds_both_destinations(self):
        body = region(HOST, "bool MoveToStart(", "// A bot working a farm order")
        self.assertIn("sameMapOnly", body)
        self.assertIn("startOnOrderMap", body)
        self.assertIn("homeBindOnOrderMap", body)
        hopeless = region(HOST, "bool Hopeless(", "// A sub-10 bot woken")
        self.assertIn("MoveToStart(bot, orderHolds)", hopeless)
        # The selector sees both destinations: the old start-only early return would hide a same-map bind.
        self.assertNotIn("its start is on map", hopeless)

    def test_level_ten_rescue_points_are_filtered(self):
        hopeless = region(HOST, "bool Hopeless(", "// A sub-10 bot woken")
        self.assertIn("&RescuePointAllowed", hopeless)
        self.assertIn("allowIsolatedCustomStartingZones ? nullptr", hopeless)
        alt = read(ROOT / "forever/src/host/TbHostAltLevelZone.cpp")
        body = region(alt, "bool TryRelocate(", "} // namespace altlevelzone")
        self.assertIn("PointAllowed pointAllowed", body)
        self.assertIn("remove_if", body)
        self.assertIn("spot.zone, spot.area, spot.map, spot.x, spot.y, spot.z", body)

    def test_lowbie_home_stays_on_the_farm_map(self):
        home = region(HOST, "bool LowbieHome(", "} // namespace")
        self.assertIn("LiveFarmOrder(bot)", home)
        self.assertIn("bot->m_homebind.GetMapId() != bot->GetMapId()", home)

    def test_party_survives_a_refused_rescue(self):
        hopeless = region(HOST, "bool Hopeless(", "// A sub-10 bot woken")
        self.assertLess(hopeless.index("if (!moved)"), hopeless.index("LeaveBotOnlyGroup(bot)"))
        home = region(HOST, "bool LowbieHome(", "} // namespace")
        self.assertLess(home.index("if (!bot->TeleportTo(bot->m_homebind))"),
                        home.index("LeaveBotOnlyGroup(bot)"))
        self.assertIn("IsolatedRescuePoint(bot->m_homebind, StoredZoneOf(bot->m_homebindAreaId), bot->m_homebindAreaId)", home)

    def test_policy_keeps_the_destination_order(self):
        self.assertIn("startOnOrderMap", POLICY)
        self.assertIn("homeBindOnOrderMap", POLICY)
        body = region(POLICY, "ChooseRescueDestination(", "}\n")
        self.assertLess(body.index("RescueDestination::Start"), body.index("RescueDestination::HomeBind"))


if __name__ == "__main__":
    unittest.main()
