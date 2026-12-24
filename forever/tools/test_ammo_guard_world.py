#!/usr/bin/env python3
"""The run ammo guard and the shared stack guard against the real host files in the run_give_fakes world: the scenarios
call g++, so run this on a build machine only (vm-test)."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_give_world  # noqa: E402


class AmmoGuardWorld(unittest.TestCase):
    def test_scenarios(self):
        code, output = run_give_world.run_scenarios(
            "run_ammo_guard_scenarios.cpp",
            ["TbRunGiveItems.cpp", "../TbPartyAmmo.cpp", "../TbFreeAmmo.cpp", "TbRunAmmo.cpp"])
        self.assertEqual(code, 0, output)


if __name__ == "__main__":
    unittest.main()
