"""Standalone check of the stall guards and their wiring in the run leader.

Compiles and runs forever/tools/test_karrz_stall_guards.cpp, the same source a developer runs by hand, so the
policy rules and the WalkTo wiring are checked by the tools suite instead of only on demand.

Run: python3 -m unittest forever/tools/test_karrz_stall_guards.py
"""
import pathlib
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.cxx_test_build import build_cpp  # noqa: E402


class KarrzStallGuards(unittest.TestCase):
    def test_rules_and_wiring(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = pathlib.Path(tmp) / "test_karrz_stall_guards"
            build_cpp(
                "g++", ["-std=c++17", "-O0", "-Wall", "-Wextra", f"-I{ROOT}"],
                ROOT / "forever/tools/test_karrz_stall_guards.cpp", exe,
                cwd=ROOT, header="runtime/DungeonRunPolicy.h",
                check=True, capture_output=True, text=True)
            done = subprocess.run([str(exe)], check=True, capture_output=True, text=True)
            self.assertIn("0 failed", done.stdout)
