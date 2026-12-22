#!/usr/bin/env python3
"""Wiring pins for the boot id check (#1075).

The formatter is pure and its exact strings are checked by
forever/tools/test_id_check_summary.cpp, which this file compiles and runs
against the same header the host uses. The pins then prove the call chain:

  * the boot block logs the check right after the unported-feature line;
  * the host side resolves the four tables through the core stores and logs
    one line on "server.loading";
  * MountValue::IsAllowedFor allows the Turtle spell only when the check
    recorded both the Turtle spell and item.

Every pin fails on the tree before this change: the host files do not exist and
MountValues.cpp allows 30174 unconditionally.

Run:
    python3 -m unittest forever/tools/test_id_check_wiring.py
    python3 forever/tools/test_id_check_wiring.py
"""
import pathlib
import re
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]

PURE = ROOT / "forever/src/host/TbIdCheckPure.h"
HOST_H = ROOT / "forever/src/host/TbIdCheck.h"
HOST_CPP = ROOT / "forever/src/host/TbIdCheck.cpp"
PURE_TEST = ROOT / "forever/tools/test_id_check_summary.cpp"
SCRIPTS = ROOT / "forever/src/TbScripts.cpp"
ENGINE_CPP = ROOT / "forever/src/host/TbEngineBrain.cpp"
MOUNT_VALUES = ROOT / "ai/playerbot/strategy/values/MountValues.cpp"

PORTALS = ROOT / "ai/playerbot/MagePortalPolicy.h"
MOUNTS = ROOT / "ai/playerbot/policy/travel/MountShopPolicy.h"
PET_RANKS = ROOT / "runtime/policy/pet/PetSpellRankPolicy.h"
AH_GROUPS = ROOT / "runtime/policy/ah/AhBotPricingPolicy.h"


class IdCheckWiring(unittest.TestCase):
    def test_summary_formatter(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = pathlib.Path(tmp) / "test_id_check_summary"
            subprocess.run(
                ["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", f"-I{ROOT}", f"-I{ROOT / 'forever/src'}",
                 str(PURE_TEST), "-o", str(exe)],
                check=True, capture_output=True, text=True)
            out = subprocess.run([str(exe)], check=True, capture_output=True, text=True).stdout
            self.assertIn("PASS test_id_check_summary", out)

    def test_boot_block_calls_the_check_after_the_unported_line(self):
        text = SCRIPTS.read_text(encoding="utf-8")
        unported = text.find('TC_LOG_INFO("server.loading", "TortoiseBots: {}", tbcompat::UnportedBootLine())')
        self.assertNotEqual(unported, -1, "the unported boot line is gone")
        check = text.find("TortoiseBots::idcheck::LogBootCheck()", unported)
        self.assertNotEqual(check, -1, "the boot block does not call the id check")
        between = text[unported:check]
        self.assertLess(between.count("\n"), 6, "the id check must run right after the unported line")

    def test_host_resolves_the_four_tables_through_the_stores(self):
        source = HOST_CPP.read_text(encoding="utf-8")
        for needle in ("sSpellMgr->GetSpellInfo", "sObjectMgr->GetItemTemplate",
                       "AllPortalSpellIds", "AllMountItemIds", "HunterPetRankSpellIds",
                       "DefaultVanillaAdvancedGroupItemIds", "IdCheckSummary",
                       '"server.loading"', "RidingTurtleExists"):
            self.assertIn(needle, source)
        for table in ("portals", "mounts", "petranks", "ahgroups"):
            self.assertIn(f'"{table}"', source)
        header = HOST_H.read_text(encoding="utf-8")
        self.assertIn("bool RidingTurtleExists()", header)
        self.assertIn("void LogBootCheck()", header)
        pure = PURE.read_text(encoding="utf-8")
        self.assertIn("struct TableResult", pure)
        self.assertIn("IdCheckSummary(std::vector<TableResult> const&", pure)

    def test_host_checks_isolated_start_zones_against_the_area_table(self):
        # #1250: every AiPlayerbot.IsolatedStartZones id must name an area table row, logged at boot.
        # The host file takes the set as a parameter (no playerbot include, so it builds in both cores); EnsureConfig reads the set.
        source = HOST_CPP.read_text(encoding="utf-8")
        self.assertNotIn("playerbot/PlayerbotAIConfig.h", source)
        self.assertIn("sAreaTableStore.LookupEntry", source)
        self.assertIn("IsolatedZonesMissing", source)
        self.assertIn('TC_LOG_ERROR("server.loading"', source)
        engine = ENGINE_CPP.read_text(encoding="utf-8")
        self.assertIn("sPlayerbotAIConfig.isolatedStartZones", engine)
        pure = PURE.read_text(encoding="utf-8")
        self.assertIn("IsolatedZonesMissing(std::vector<std::uint32_t> ids, Exists exists)", pure)
        self.assertIn("void LogIsolatedStartZones(std::vector<std::uint32_t> const& configured);",
                      HOST_H.read_text(encoding="utf-8"))

    def test_isolated_start_zones_are_checked_after_the_config_loads(self):
        # The set is filled only by PlayerbotAIConfig::Initialize (inside EnsureConfig), so the check must run after a
        # successful Initialize. It is not in the boot block (before LoadEngineConfig) nor in LogBootCheck, where the set is empty.
        boot = SCRIPTS.read_text(encoding="utf-8")
        self.assertNotIn("LogIsolatedStartZones", boot)
        log_boot = HOST_CPP.read_text(encoding="utf-8")
        log_boot_at = log_boot.find("void LogBootCheck()")
        self.assertNotEqual(log_boot_at, -1)
        log_boot_end = log_boot.find("\n}\n", log_boot_at)
        self.assertNotIn("LogIsolatedStartZones", log_boot[log_boot_at:log_boot_end])
        engine = ENGINE_CPP.read_text(encoding="utf-8")
        ensure_at = engine.find("std::string EnsureConfig()\n{")
        self.assertNotEqual(ensure_at, -1, "EnsureConfig is gone")
        ensure_end = engine.find("\nbool ConfigReady()", ensure_at)
        body = engine[ensure_at:ensure_end]
        initialize_at = body.find("sPlayerbotAIConfig.Initialize()")
        check_at = body.find("TortoiseBots::idcheck::LogIsolatedStartZones(configured);")
        self.assertNotEqual(initialize_at, -1, "EnsureConfig no longer calls Initialize")
        self.assertNotEqual(check_at, -1, "EnsureConfig does not run the isolated start zone check")
        self.assertGreater(check_at, initialize_at, "the check must run after Initialize has filled the set")
        self.assertLess(check_at, body.find("g_configReady = result.empty();"),
                        "the check must run only when the config load succeeded")

    def test_accessors_live_in_the_policy_headers(self):
        self.assertIn("AllPortalSpellIds", PORTALS.read_text(encoding="utf-8"))
        self.assertIn("AllMountItemIds", MOUNTS.read_text(encoding="utf-8"))
        self.assertIn("HunterPetRankSpellIds", PET_RANKS.read_text(encoding="utf-8"))
        self.assertIn("DefaultVanillaAdvancedGroupItemIds", AH_GROUPS.read_text(encoding="utf-8"))

    def test_turtle_mount_follows_the_recorded_answer(self):
        source = MOUNT_VALUES.read_text(encoding="utf-8")
        match = re.search(
            r"if \(spellId == MountShopPolicy::TurtleMountSpell\)\s*\n\s*return ([^;]+);",
            source)
        self.assertIsNotNone(match, "the Turtle spell branch is gone")
        self.assertIn("TortoiseBots::idcheck::RidingTurtleExists()", match.group(1))
        turtle_at = source.find("if (spellId == MountShopPolicy::TurtleMountSpell)")
        exempt_at = source.find("if (!IsRacialMountGated(bot)")
        self.assertNotEqual(exempt_at, -1, "the racial/shop-mount exemption is gone")
        self.assertLess(turtle_at, exempt_at,
                        "the Turtle answer must outrank the racial and shop-mount exemptions")


if __name__ == "__main__":
    unittest.main(verbosity=2)
