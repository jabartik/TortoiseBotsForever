#!/usr/bin/env python3
"""The pure half of the commander binding lifecycle, compiled and run: forever/tools/cmd_binding_life_check.cpp."""
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


class BindingLifeCheck(unittest.TestCase):
    def test_the_standalone_check_passes(self):
        with tempfile.TemporaryDirectory(prefix="cmdlife-") as tmp:
            exe = Path(tmp) / "check"
            build = subprocess.run(["g++", "-std=c++17", "-O0", "-I", str(ROOT),
                                    str(ROOT / "forever" / "tools" / "cmd_binding_life_check.cpp"), "-o", str(exe)],
                                   capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr[:2000])
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout[:2000])


if __name__ == "__main__":
    unittest.main()
