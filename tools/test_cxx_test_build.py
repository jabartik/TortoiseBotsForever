"""Exercise the cache with a compiler stand-in.

On a build machine, run TB_TEST_REAL_CXX=1 python3 -m unittest tools/test_cxx_test_build.py.
"""

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools import cxx_test_build


COMPILER = r'''
from pathlib import Path
import sys
import time

args = sys.argv[1:]
here = Path(__file__).parent
if args == ["-v"]:
    print((here / "version").read_text(), file=sys.stderr)
elif "-M" in args:
    print("pch: policy.h \\" + "\n dependency\\ name.h")
elif "c++-header" in args:
    with (here / "builds").open("a") as log:
        log.write("pch\n")
    time.sleep(0.15)
    if (here / "refuse-pch").exists():
        sys.exit(1)
    Path(args[args.index("-o") + 1]).write_text((here / "dependency name.h").read_text())
else:
    result = "ordinary"
    if "-include" in args:
        prefix = Path(args[args.index("-include") + 1])
        result = prefix.with_suffix(".h.gch").read_text()
    Path(args[args.index("-o") + 1]).write_text(result)
    if (here / "refuse-source").exists():
        sys.exit(7)
'''

REQUEST = """
from pathlib import Path
import sys
from tools.cxx_test_build import build_cpp

work = Path(sys.argv[1])
build_cpp(work / "compiler", ["-O0"], "probe.cpp", work / sys.argv[2],
          header=work / "policy.h", cwd=work, check=True)
"""

class CxxTestBuild(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.work = Path(tmp.name)
        self.compiler = self.work / "compiler"
        self.compiler.write_text(f"#!{sys.executable}\n" + COMPILER)
        self.compiler.chmod(0o700)
        (self.work / "version").write_text("compiler 1")
        self.header = self.work / "policy.h"
        self.header.write_text('#include "dependency name.h"\n')
        self.dependency = self.work / "dependency name.h"
        self.dependency.write_text("first")
        self.env = {"TMPDIR": tmp.name, "PYTHONDONTWRITEBYTECODE": "1"}
        env = patch.dict(os.environ, self.env)
        env.start()
        self.addCleanup(env.stop)
        tempdir = patch.object(tempfile, "tempdir", tmp.name)
        tempdir.start()
        self.addCleanup(tempdir.stop)

    def build(self, *flags):
        output = self.work / "probe"
        cxx_test_build.build_cpp(self.compiler, flags or ("-O0",), "probe.cpp", output,
                                 header=self.header, cwd=self.work, check=True)
        return output.read_text()

    def builds(self):
        return (self.work / "builds").read_text().splitlines()

    def cached_headers(self):
        return sorted(self.work.glob("*/*/*.gch"))

    def test_two_processes_build_one_header(self):
        processes = [subprocess.Popen([sys.executable, "-c", REQUEST, str(self.work), output], cwd=ROOT)
                     for output in ("one", "two")]
        results = [process.wait(timeout=15) for process in processes]
        self.assertEqual(results, [0, 0])
        self.assertEqual(self.builds(), ["pch"])
        self.assertEqual([(self.work / name).read_text() for name in ("one", "two")], ["first", "first"])

    def test_changed_dependency_gets_a_new_header(self):
        self.assertEqual(self.build(), "first")
        original = self.dependency.stat()
        self.dependency.write_text("other")
        os.utime(self.dependency, ns=(original.st_atime_ns, original.st_mtime_ns))
        self.assertEqual(self.build(), "other")
        self.assertEqual(self.builds(), ["pch", "pch"])
        self.assertEqual(len(self.cached_headers()), 2)

    def test_corrupt_header_is_rebuilt(self):
        self.assertEqual(self.build(), "first")
        cached, = self.cached_headers()
        cached.write_text("wrong")
        self.assertEqual(self.build(), "first")
        self.assertEqual(self.builds(), ["pch", "pch"])

    def test_flags_and_compiler_version_get_separate_headers(self):
        self.build()
        self.build("-O0", "-Wall")
        (self.work / "version").write_text("compiler 2")
        self.build()
        self.assertEqual(self.builds(), ["pch", "pch", "pch"])
        self.assertEqual(len(self.cached_headers()), 3)

    def test_failed_header_build_leaves_the_source_build_in_charge(self):
        (self.work / "refuse-pch").touch()
        self.assertEqual(self.build(), "ordinary")
        (self.work / "refuse-source").touch()
        with self.assertRaises(subprocess.CalledProcessError) as raised:
            self.build()
        self.assertEqual(raised.exception.returncode, 7)
        self.assertFalse(self.cached_headers())

    def test_expiry_and_size_limit_only_remove_cache_entries(self):
        self.build()
        cached, = self.cached_headers()
        old = time.time() - 25 * 3600
        os.utime(cached.parent, (old, old))
        os.utime(self.header, (old, old))
        self.build("-O0", "-Wall")
        self.assertFalse(cached.exists())
        self.assertTrue(self.header.exists())
        with patch.object(cxx_test_build, "CACHE_LIMIT", 1):
            self.assertEqual(self.build("-O0", "-Wextra"), "ordinary")
        self.assertFalse(self.cached_headers())


@unittest.skipUnless(os.environ.get("TB_TEST_REAL_CXX") == "1", "requires the build machine")
class GccPrecompiledHeader(unittest.TestCase):
    def test_gcc_loads_the_shared_header(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(tempfile, "tempdir", tmp):
            root = Path(tmp)
            header = root / "policy.h"
            header.write_text("#pragma once\ninline int value() { return 3; }\n")
            source = root / "probe.cpp"
            source.write_text('#include "policy.h"\nint main() { return value() != 3; }\n')
            binary = root / "probe"
            run = subprocess.run

            def trace_compile(args, **options):
                if source in args:
                    args = [*args, "-H"]
                return run(args, **options)

            with patch.object(cxx_test_build.subprocess, "run", side_effect=trace_compile):
                for _ in range(2):
                    built = cxx_test_build.build_cpp("g++", ["-std=c++17", "-O0"], source, binary,
                                                     header=header, cwd=root, capture_output=True, text=True, check=True)
                    self.assertRegex(built.stderr, r"(?m)^! .*prefix\.h\.gch$")
                    subprocess.run([binary], check=True)

    def test_wrong_cpp_expectation_turns_the_python_test_red(self):
        mutation = """
import unittest
from forever.tools import test_blackmaw_fight as test

before = "assert(rec.eats == 0);"
assert test.DRIVER.count(before) == 1
test.DRIVER = test.DRIVER.replace(before, "assert(rec.eats == 99);")
unittest.main(module=test, argv=["test", "BlackmawFight.test_combat_observer"])
"""
        run = subprocess.run([sys.executable, "-c", mutation], cwd=ROOT, capture_output=True, text=True,
                             env={**os.environ, "LC_ALL": "C"})
        self.assertEqual(run.returncode, 1, run.stderr)
        self.assertIn("Assertion `rec.eats == 99' failed", run.stderr)
        self.assertIn("case='eat'", run.stderr)


if __name__ == "__main__":
    unittest.main()
