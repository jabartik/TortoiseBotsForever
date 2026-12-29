#!/usr/bin/env python3
"""Wiring checks for the farm-order death counter (w14 Myraniel).

Every logged death counts toward deaths_in_zone, whichever observer sees it.
The AI's OnDeath hook early-returns once the corpse is released (and at every
death after the first until the resurrect trigger runs), so the host's [W1]
death line feeds the counter too. The store de-duplicates the two reports of
the same death; a gain still resets the count.

Run:
  python3 -m unittest forever/tools/test_guild_order_death_wiring.py
  python3 forever/tools/test_guild_order_death_wiring.py --mutate   # must FAIL
"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
MUTATE = False

BOTMGR = "forever/src/TbBotMgr.cpp"
HOST = "forever/src/host/TbHostGuildOrders.cpp"
STORE = "runtime/GuildOrderStore.h"
AI = "ai/playerbot/PlayerbotAI.cpp"


def read(rel):
    with open(os.path.join(ROOT, rel), "r", encoding="utf-8") as f:
        return f.read()


def compiles_pure_test(rel):
    build = tempfile.mkdtemp(prefix="guild-order-death-")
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


class GuildOrderDeathWiring(unittest.TestCase):
    def test_pure_rules_build_and_pass(self):
        if shutil.which("g++") is None:
            self.skipTest("no g++")
        ran = compiles_pure_test("tools/test_guild_order_giveup_policy.cpp")
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)

    def test_both_w1_death_sites_count(self):
        botmgr = read(BOTMGR)
        if MUTATE:
            botmgr = botmgr.replace("TortoiseBots::GuildOrders::NoteDeath(me->GetGUID().GetCounter());", "")
        # One call when TrackLife sees the alive->dead transition, one when
        # GhostRescue finds a death between two turns.
        self.assertEqual(botmgr.count("TortoiseBots::GuildOrders::NoteDeath(me->GetGUID().GetCounter());"), 2)
        self.assertIn('#include "runtime/GuildOrderStore.h"', botmgr)
        track = botmgr.index("[W1] death")
        self.assertLess(botmgr.index("NoteDeath", track - 400), track)
        between = botmgr.index("// The death between two turns")
        self.assertIn("NoteDeath", botmgr[between:between + 400])

    def test_store_counts_one_death_once(self):
        host = read(HOST)
        if MUTATE:
            host = host.replace("if (!DeathCountsOnce(lastCountedMs, nowMs))", "if (false)")
        self.assertIn("std::unordered_map<uint32_t, uint32_t> deathCountedMs;", host)
        counter = host.split("void FarmStoreNoteDeath(uint32_t botGuidLow)", 1)[1].split("\n}", 1)[0]
        dedup = "if (!DeathCountsOnce(lastCountedMs, nowMs))\n        return;\n    lastCountedMs = nowMs;"
        self.assertIn("uint32_t& lastCountedMs = s.deathCountedMs[botGuidLow];", counter)
        self.assertIn(dedup, counter)
        self.assertLess(counter.index(dedup), counter.index("++place.count;"))
        self.assertLess(counter.index(dedup), counter.index("++record.deathsInZone;"))
        # The AI hook keeps reporting; the host line is the fallback.
        self.assertIn("NoteDeath", read(AI))
        self.assertIn("void NoteDeath(uint64_t guid);", read(STORE))
        self.assertIn("void NoteDeath(uint64_t guid)\n{\n"
                      "    if (auto const key = SavedKey(guid))\n"
                      "        tbhost::guild_orders::FarmStoreNoteDeath(*key);", host)


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        MUTATE = True
        sys.argv.remove("--mutate")
    unittest.main()
