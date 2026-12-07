#!/usr/bin/env python3
"""Wiring checks for a one-zone farm plan (w14 varcus).

A one-zone plan is not a rotation. Its own search-fail wrap re-arms the same
zone and keeps the worked-hour clock running; only that verdict on a plan that
still lists the zone ends the leg. A dropped zone leaves the plan's different
zone to run. The old exhaustion counted the wrap as "the plan is
exhausted" and gave up after three refused searches with noprogress.

Run:
  python3 -m unittest forever/tools/test_guild_order_one_zone_wiring.py
  python3 forever/tools/test_guild_order_one_zone_wiring.py --mutate   # must FAIL
"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
MUTATE = False

POLICY = "runtime/GuildOrderGiveUpPolicy.h"
FARM = "forever/src/host/TbHostGuildOrderFarm.cpp"


def read(rel):
    with open(os.path.join(ROOT, rel), "r", encoding="utf-8") as f:
        return f.read()


def compiles_pure_test(rel):
    build = tempfile.mkdtemp(prefix="guild-order-one-zone-")
    out = os.path.join(build, os.path.basename(rel) + ".bin")
    built = subprocess.run(
        ["g++", "-std=c++20", "-O1", "-Wall", "-Wextra",
         os.path.join(ROOT, rel), "-o", out],
        capture_output=True, text=True, timeout=180)
    if built.returncode != 0:
        raise AssertionError("compile failed for %s:\n%s" % (rel, built.stdout + built.stderr))
    ran = subprocess.run([out], capture_output=True, text=True, timeout=60)
    shutil.rmtree(build, ignore_errors=True)
    return ran


class GuildOrderOneZoneWiring(unittest.TestCase):
    def test_pure_rules_build_and_pass(self):
        if shutil.which("g++") is None:
            self.skipTest("no g++")
        for rel in ("tools/test_guild_order_giveup_policy.cpp",
                    "tools/test_guild_order_farm_zone.cpp"):
            ran = compiles_pure_test(rel)
            self.assertEqual(ran.returncode, 0, rel + ":\n" + ran.stdout + ran.stderr)

    def test_one_zone_plan_is_not_exhausted_by_its_own_wrap(self):
        policy = read(POLICY)
        if MUTATE:
            policy = policy.replace("if (planZones <= 1)\n        return false;", "")
        self.assertIn("if (planZones <= 1)\n        return false;", policy)
        self.assertIn("inline bool OneZonePlanWorkedOut(size_t planZones, ZoneMoveTrigger trigger)", policy)
        self.assertIn("return planZones <= 1 && trigger == ZoneMoveTrigger::NoProgress;", policy)

        farm = read(FARM)
        if MUTATE:
            farm = farm.replace("if (listed && OneZonePlanWorkedOut(plan.zones.size(), trigger))",
                                "if (false)")
        self.assertIn("if (listed && OneZonePlanWorkedOut(plan.zones.size(), trigger))", farm)
        # A dropped plan's one zone is a different zone: it must still run.
        self.assertIn("// different one to run, and that zone is a real move, not a wrap.", farm)
        give_up = farm.index("OneZonePlanWorkedOut(plan.zones.size(), trigger)")
        self.assertIn("GiveUpFarmLeg(bot, botGuidLow, itemId);", farm[give_up:give_up + 400])

    def test_search_fail_rearm_keeps_the_worked_clock(self):
        farm = read(FARM)
        if MUTATE:
            farm = farm.replace("if (!reArmsSameZone)\n            {\n                trip.zoneSinceMs = 0;",
                                "trip.zoneSinceMs = 0;")
        # The failed-search clear zeroes the row's zone, so the same zone comes
        # back as nextZone != zoneId: identify it by the in-memory trip zone.
        self.assertIn("bool const reArmsSameZone = nextZone != 0 && nextZone == trip.zoneId;", farm)
        self.assertIn("if (!reArmsSameZone)\n            {\n                trip.zoneSinceMs = 0;", farm)


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        MUTATE = True
        sys.argv.remove("--mutate")
    unittest.main()
