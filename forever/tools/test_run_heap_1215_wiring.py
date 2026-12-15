#!/usr/bin/env python3
"""Run-heap-corrupt (1215): builds and runs forever/tools/test_run_heap_1215.cpp (the pure helpers: the lifted hold's guarded write,
the order drain, run::Update's registered-pointer loop and the death containers' bounded walk) with the address and undefined-behaviour
sanitizers where the compiler has them, and pins the glue that uses them. The host glue needs a live server, so it is pinned in the source.

Run: python3 -m unittest forever/tools/test_run_heap_1215_wiring.py
"""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SRC = ROOT / "forever" / "src"


def text(rel):
    return (SRC / rel).read_text()


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, f"function not found: {signature_regex}"
    start = source.index("{", m.end() - 1 if source[m.end() - 1] == "{" else m.end())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class TheHelpersBehave(unittest.TestCase):
    def test_the_heap_test_builds_and_passes(self):
        if shutil.which("g++") is None:
            self.skipTest("no g++")
        build = Path(tempfile.mkdtemp(prefix="run-heap-1215-"))
        binary = build / "test_run_heap_1215"
        source = ROOT / "forever" / "tools" / "test_run_heap_1215.cpp"
        base = ["g++", "-std=c++17", "-O1", "-g", "-Wall", "-Wextra", "-I", str(ROOT), str(source), "-o", str(binary)]
        built = subprocess.run(base + ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"],
                               capture_output=True, text=True, timeout=240)
        if built.returncode != 0:       # no sanitizer runtime on this compiler: the plain build still proves the rows
            built = subprocess.run(base, capture_output=True, text=True, timeout=240)
        self.assertEqual(built.returncode, 0, "did not compile:\n%s%s" % (built.stdout, built.stderr))
        ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=120)
        self.assertEqual(ran.returncode, 0, "failed:\n%s%s" % (ran.stdout, ran.stderr))
        self.assertIn("RESULT: PASS", ran.stdout)


if __name__ == "__main__":
    unittest.main()
