"""Builds and runs forever/tools/test_added_alt.cpp: when an own alt that was taken out of the group leaves with its owner.

Run: python3 -m unittest forever/tools/test_added_alt_rule.py
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class AddedAltRule(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_sequences(self):
        with tempfile.TemporaryDirectory(prefix="added-alt-") as folder:
            exe = pathlib.Path(folder) / "test_added_alt"
            build = subprocess.run(
                ["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", str(ROOT / "forever/src"),
                 str(ROOT / "forever/tools/test_added_alt.cpp"), "-o", str(exe)],
                capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)


if __name__ == "__main__":
    unittest.main()
