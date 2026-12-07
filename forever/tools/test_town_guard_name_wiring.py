#!/usr/bin/env python3
"""Wiring checks for the hostile-town guard-name matcher (w14 Myraniel).

The furbolg camps name their own camp guard "... Den Watcher". Indexing those
as hostile-town guards made the order farm leg refuse the camp's ground and
the leg report "route-blocked Felwood (hostile town guards)". The name match
now lives in a pure policy that excludes Den Watchers; the other guard titles
keep their old match.

Run:
  python3 -m unittest forever/tools/test_town_guard_name_wiring.py
  python3 forever/tools/test_town_guard_name_wiring.py --mutate   # must FAIL
"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
MUTATE = False

WORLD = "ai/playerbot/WorldPosition.cpp"
POLICY = "ai/playerbot/policy/travel/TownGuardNamePolicy.h"
PURE = "tools/test_town_guard_name_policy.cpp"


def read(rel):
    with open(os.path.join(ROOT, rel), "r", encoding="utf-8") as f:
        return f.read()


def compiles_pure_test(rel):
    build = tempfile.mkdtemp(prefix="town-guard-name-")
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


class TownGuardNameWiring(unittest.TestCase):
    def test_pure_rules_build_and_pass(self):
        if shutil.which("g++") is None:
            self.skipTest("no g++")
        ran = compiles_pure_test(PURE)
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)

    def test_camp_den_watchers_are_not_town_guards(self):
        policy = read(POLICY)
        if MUTATE:
            policy = policy.replace('if (std::strstr(name, "Den Watcher") != nullptr)\n            return false;', "")
        self.assertIn('std::strstr(name, "Den Watcher")', policy)
        self.assertIn('std::strstr(name, "Watcher")', policy)

        world = read(WORLD)
        if MUTATE:
            world = world.replace("isGuard = ai::TownGuardNameIsGuardTitle(info->Name.c_str());",
                                  'isGuard = strstr(info->Name.c_str(), "Watcher") != nullptr;')
        self.assertIn('#include "playerbot/policy/travel/TownGuardNamePolicy.h"', world)
        self.assertIn("isGuard = ai::TownGuardNameIsGuardTitle(info->Name.c_str());", world)
        # The inline title list moved out; only the policy header keeps it.
        self.assertNotIn('strstr(n, "Watcher")', world)


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        MUTATE = True
        sys.argv.remove("--mutate")
    unittest.main()
