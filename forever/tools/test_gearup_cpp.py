#!/usr/bin/env python3
"""Build and run the two standalone `.tb gearup` C++ tests.

`forever/tools/test_gearup_pure.cpp` pins the rules the command decides with (role weights, the class/level gate, `Replaces` and the
`replace`-mode attempt filter); `tools/test_gearup_sets.cpp` walks every class, role and level band 10-60 against the checked-in
classic gear fixture and fails when a band would leave a slot empty. Both are header-only builds: g++ is the whole dependency.

`tools/verify_all.sh` discovers the `tools/` test on its own; running both here as well keeps the gearup binaries in one place and
covers the pure rule, which has no other runner.

Run: python3 -m unittest forever/tools/test_gearup_cpp.py
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]

# Each source and the last line it must print: a test that builds but runs zero checks prints neither.
TESTS = (
    (ROOT / "forever/tools/test_gearup_pure.cpp", "checks passed"),
    (ROOT / "tools/test_gearup_sets.cpp", "every band covered"),
)


class GearupStandalone(unittest.TestCase):
    def test_pure_rules_and_set_coverage(self):
        if shutil.which("g++") is None:
            self.skipTest("g++ is not installed")
        with tempfile.TemporaryDirectory() as tmp:
            for source, last_line in TESTS:
                with self.subTest(source=source.name):
                    exe = pathlib.Path(tmp) / source.stem
                    built = subprocess.run(
                        ["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", f"-I{ROOT}", str(source), "-o", str(exe)],
                        cwd=ROOT, capture_output=True, text=True)
                    self.assertEqual(built.returncode, 0, f"{source.name} does not compile:\n{built.stderr}")
                    ran = subprocess.run([str(exe)], cwd=ROOT, capture_output=True, text=True)
                    self.assertEqual(ran.returncode, 0, f"{source.name} failed:\n{ran.stdout}{ran.stderr}")
                    self.assertIn(last_line, ran.stdout, f"{source.name} ran no checks")


if __name__ == "__main__":
    unittest.main()
