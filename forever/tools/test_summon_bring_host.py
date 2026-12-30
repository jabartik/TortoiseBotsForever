#!/usr/bin/env python3
"""Bring-dead `.bot summon` behaviour through the real PlayerConvenience decisions against a fake world
(forever/tools/test_summon_bring_host.cpp, forever/tools/summon_bring_fakes).

Run: python3 -m unittest forever/tools/test_summon_bring_host.py
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
TOOLS = ROOT / "forever/tools"


class SummonBringHost(unittest.TestCase):
    def test_bring_dead_destination_decisions(self):
        gxx = shutil.which("g++")
        if not gxx:
            self.skipTest("no g++")
        with tempfile.TemporaryDirectory(prefix="summon-bring-") as tmp:
            tmp = Path(tmp)
            # a copy, so that the fakes and not the host file's own folder answer its includes
            shutil.copyfile(ROOT / "forever/src/host/TbHostSummon.cpp", tmp / "TbHostSummon.cpp")
            exe = tmp / "check"
            build = subprocess.run(
                [gxx, "-std=c++17", "-O1", "-Wall", "-Wextra", "-DTORTOISEBOTS_SLICE1=1",
                 "-I", str(TOOLS / "summon_bring_fakes"), "-I", str(ROOT / "forever/src"), "-I", str(ROOT / "ai"),
                 "-I", str(ROOT),
                 str(TOOLS / "test_summon_bring_host.cpp"), str(tmp / "TbHostSummon.cpp"), "-o", str(exe)],
                capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr[-4000:])
            out = subprocess.run([str(exe)], capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn("RESULT: PASS", out.stdout)


if __name__ == "__main__":
    unittest.main()
