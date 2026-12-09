#!/usr/bin/env python3
"""Wiring checks for the farm-order recovery gate (w14 Myraniel).

The core's corpse reclaim revives at exactly 50% health
(ResurrectPlayer(0.5f)); the food strategy's low band is [20,50), so at
exactly 50 nothing healed the bot and the farm leg sent it back into the camp
that killed it. Both the AI's free-will gate and the host's farm step now use
OrderNeedsRecovery (<= 50%, or resurrection sickness).

Run:
  python3 -m unittest forever/tools/test_guild_order_recovery_wiring.py
  python3 forever/tools/test_guild_order_recovery_wiring.py --mutate   # must FAIL
"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
MUTATE = False

SLICE = "forever/src/slice/SliceGuildOrderValues.cpp"
HOST = "forever/src/host/TbHostGuildOrders.cpp"
POLICY = "runtime/GuildOrderGiveUpPolicy.h"


def read(rel):
    with open(os.path.join(ROOT, rel), "r", encoding="utf-8") as f:
        return f.read()


def compiles_pure_test(rel):
    build = tempfile.mkdtemp(prefix="guild-order-recovery-")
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


class GuildOrderRecoveryWiring(unittest.TestCase):
    def test_pure_rules_build_and_pass(self):
        if shutil.which("g++") is None:
            self.skipTest("no g++")
        ran = compiles_pure_test("tools/test_guild_order_giveup_policy.cpp")
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)

    def test_exact_fifty_is_recovering_at_both_gates(self):
        policy = read(POLICY)
        if MUTATE:
            policy = policy.replace("return resurrectionSickness || healthPct <= 50.0f;",
                                    "return resurrectionSickness || healthPct < 50.0f;")
        self.assertIn("inline bool OrderNeedsRecovery(bool resurrectionSickness, float healthPct)", policy)
        self.assertIn("return resurrectionSickness || healthPct <= 50.0f;", policy)

        slice_src = read(SLICE)
        if MUTATE:
            slice_src = slice_src.replace("TortoiseBots::GuildOrders::OrderNeedsRecovery(",
                                          "false && TortoiseBots::GuildOrders::OrderNeedsRecovery(")
        self.assertIn("TortoiseBots::GuildOrders::OrderNeedsRecovery(", slice_src)
        self.assertNotIn("bot->GetHealthPct() < 50.0f", slice_src)

        host = read(HOST)
        if MUTATE:
            host = host.replace("OrderNeedsRecovery(resurrectionSickness, bot->GetHealthPct())",
                                "false && OrderNeedsRecovery(resurrectionSickness, bot->GetHealthPct())")
        self.assertIn("bool const resurrectionSickness = bot->HasAura(SPELL_ID_PASSIVE_RESURRECTION_SICKNESS);", host)
        self.assertIn("OrderNeedsRecovery(resurrectionSickness, bot->GetHealthPct())", host)
        self.assertNotIn("bot->GetHealthPct() < 50.0f", host)


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        MUTATE = True
        sys.argv.remove("--mutate")
    unittest.main()
