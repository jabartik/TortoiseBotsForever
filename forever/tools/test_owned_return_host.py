#!/usr/bin/env python3
"""TbOwnedReturn.cpp itself against a fake world: a bot that another of his characters took, or that was sent away, does not come
back to him after a second lost connection.

Run: python3 -m unittest forever/tools/test_owned_return_host.py
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
TOOLS = ROOT / "forever/tools"


class OwnedReturnHost(unittest.TestCase):
    def test_the_host_check_passes(self):
        gxx = shutil.which("g++")
        if not gxx:
            self.skipTest("no g++")
        with tempfile.TemporaryDirectory(prefix="owned-return-") as tmp:
            tmp = Path(tmp)
            # a copy, so that the fakes and not the host file's own folder answer its includes
            shutil.copyfile(ROOT / "forever/src/host/TbOwnedReturn.cpp", tmp / "TbOwnedReturn.cpp")
            exe = tmp / "check"
            build = subprocess.run([gxx, "-std=c++17", "-O1", "-Wall", "-Wextra", "-DTORTOISEBOTS_SLICE1=1",
                                    "-I", str(TOOLS / "owned_return_host_fakes"), "-I", str(ROOT / "forever/src"),
                                    str(TOOLS / "test_owned_return_host.cpp"), str(tmp / "TbOwnedReturn.cpp"), "-o", str(exe)],
                                   capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr[-4000:])
            out = subprocess.run([str(exe)], capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn("RESULT: PASS", out.stdout)


if __name__ == "__main__":
    unittest.main()
