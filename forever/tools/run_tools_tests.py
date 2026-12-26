#!/usr/bin/env python3
"""Run each Python test file in its own process, the way that file is meant to run.

The files under forever/tools come in two shapes:

  * unittest files: they define ``class ...(unittest.TestCase)``. They run as
    ``python3 -m unittest forever/tools/<file>.py`` from the repo root and report ``Ran N tests``.
  * script files: the checks sit at module level (or under ``if __name__ == "__main__":``)
    and the file is meant to run as ``python3 forever/tools/<file>.py``. It reports its result
    as a printed line ("PASS: ...", "OK: ...", "N checks, M failed") and exits non-zero on failure.

``python3 -m unittest`` on a script file finds no tests and exits 5 ("NO TESTS RAN"), which is a
run of zero checks, not a pass. This runner reads each file, picks the mode from the file itself,
runs it from the repo root, and counts what the file actually ran:

  * unittest mode: the ``Ran N tests`` line; N must be at least 1.
  * script mode: the reported check count or unittest summary, with success lines such as
    "PASS" or "OK: ..." accepted from scripts that do not print counts.

Skipped tests (skipped=N on unittest's last line) are no checks: the PASS line shows them, and a file whose tests
are all skipped is SKIPPED. A test with a passed subtest is a check also when another of its subtests skipped.
A script that passes and also prints a SKIP line shows "part skipped". A script that
ends with code 0 and reports failed checks (a line that begins with FAIL, "2 failed", "3 checks, 2 failed") is FAILED.

A successful file that ran no checks and prints SKIP with a reason, or skipped all its tests, is listed at the end.
Zero checks without a reason fail the run.

An unfiltered run with --dir tools loads the unittest discovery suite once to check its count against
the sum from the isolated files. Script checks are also run and reported.

A file that fails once is run once more (the fake-ssh census tests use flock and are timing sensitive on a
loaded box), alone after every first attempt, and only the second result counts; a retry that only skips does not
count as a pass. The first output of a file that passed on the retry is printed. A skipped file is not run again.
Duplicate test definitions in the same module or class fail with both line numbers.

A file in KNOWN_FAILING that ran checks is reported as KNOWN and does not fail the run: those are the
real bugs in dev that a test catches; each entry names its issue. Never put a file there to
get green without an issue number and a file:line in the issue.

Usage (from anywhere; the repo root is found from this file):
    python3 forever/tools/run_tools_tests.py              # run forever/tools with JOBS workers (default 4)
    python3 forever/tools/run_tools_tests.py --dir tools --jobs 8   # run engine tests and check the discovery count
    python3 forever/tools/run_tools_tests.py --list       # only print file and mode
    python3 forever/tools/run_tools_tests.py test_w1 test_wl0   # only files whose name contains one of the words
    python3 forever/tools/run_tools_tests.py --no-rerun   # a failure counts on the first run

Exit codes: 0 all passed, skipped or known-failing, 1 a file failed or ran zero checks without a reason,
2 no file matched the name filter.
"""
import argparse
import ast
from concurrent.futures import ThreadPoolExecutor
from functools import partial
import os
import re
import signal
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TESTS_GLOB_DIR = "forever/tools"

# Real bugs in dev that a test catches. Each one is run, reported KNOWN (so the workflow is green) and
# stays visible here; the issue says what the test proves and where the faulty code is. A stale test is
# updated, never listed here, and a line comes out only when its issue is fixed.
KNOWN_FAILING = {
    # Empty: #260 (`available mount vendors` unregistered and read as a type the stand-in lacked) is fixed and
    # forever/tools/test_pc_r5_fix.py passes. A real bug a test catches goes here with its issue number and a
    # file:line in the issue; never put a file here to get green.
}

# `python -m unittest`, plus one line: the tests that passed or had a subtest that passed. unittest counts a skipped
# subtest in skipped=N, so "Ran N" less the skipped ones can be zero for a file that did check something.
UNITTEST_MAIN = r"""
import os
import sys
import unittest


class Result(unittest.TextTestResult):
    passed = frozenset()

    def addSuccess(self, test):
        super().addSuccess(test)
        self.passed |= {test.id()}

    def addSubTest(self, test, subtest, err):
        super().addSubTest(test, subtest, err)
        if err is None:
            self.passed |= {test.id()}

    def stopTestRun(self):
        super().stopTestRun()
        self.stream.writeln("\nTests passed: %d" % len(self.passed))  # after the line of dots


sys.path[0] = os.getcwd()
unittest.TextTestRunner.resultclass = Result
unittest.main(module=None, argv=["python -m unittest"] + sys.argv[1:])
"""

PASSED_RE = re.compile(r"^Tests passed: (\d+)\r?$", re.MULTILINE)
TESTCASE_RE = re.compile(r"^\s*class\s+\w+\s*\(\s*unittest\.TestCase\s*\)\s*:", re.MULTILINE)
RAN_RE = re.compile(r"^Ran (\d+) tests? in ", re.MULTILINE)
CHECKS_RE = re.compile(r"\b(\d+) checks?\b")
SCRIPT_RESULT_RE = re.compile(r"^(?:RESULT:\s*)?(?:PASS|OK)\b|:\s*(?:PASS|OK|pins hold|all checks passed)\b", re.I)
SKIP_RE = re.compile(r"(?:[\w.-]+:\s*)?SKIP\s*(?:\(\s*\S.*\)|:\s*\S.*)")
SKIP_REASON_RE = re.compile(r"SKIP\s*(?:\((.*)\)|:\s*(.*))$")
UNITTEST_RESULT_RE = re.compile(r"^(?:OK|FAILED|NO TESTS RAN)(?: \(([^()]*)\))?\r?$", re.MULTILINE)
# How the test scripts here report failed checks. Each form must be the whole line (or the end of the "N checks" line),
# so that a sentence with the word "failed" in it is no hit. A count of 0 is no failure.
FAILED_LINE_RE = re.compile(
    r"FAIL(?:ED)?(?![\w-])(?!\s*[:=]?\s*0+$).*"
    r"|(?:[\w.-]+:\s*)?FAIL"
    r"|(?:[\w.-]+:\s*)?RESULT:\s*FAIL(?![\w-]).*"
    r"|(?:[\w.-]+:\s*)?[1-9]\d* (?:(?:checks? |check\(s\) ))?(?i:failed|failures?|failure\(s\))"
    r"|(?:.*\W)?\d+ checks?, [1-9]\d* (?i:failed)")


class TestFile:
    """One test file, with its final result and time across all attempts."""

    def __init__(self, path):
        self.path = path                                  # repo-relative, e.g. forever/tools/test_w1_wiring.py
        source = read_text(os.path.join(ROOT, path))
        self.kind = classify(source)
        self.duplicate_tests = find_duplicate_tests(source, path)
        self.checked = 0                                  # tests run less the skipped ones, or checks a script reports
        self.ran = 0                                      # unittest's "Ran N tests", skipped ones included
        self.skipped = 0                                  # unittest's skipped=N
        self.part_skip = ""                               # a script's SKIP reason beside its result
        self.failed_line = ""                             # a script's own report of failed checks
        self.ok = False
        self.skip = ""
        self.retried = False
        self.first_failure = ""                           # the output before the retry
        self.output = ""
        self.seconds = 0.0
        self.code = 0

    def __str__(self):
        return self.path


def read_text(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def classify(text):
    """'unittest' if the file defines a TestCase, else 'script'.

    Every file here is one of the two: script files keep their checks at module level or under a
    ``__main__`` guard, so ``python3 <file>`` runs them. A file that prints nothing is caught by
    the zero-check rule below, whether it has a guard or not.
    """
    return "unittest" if TESTCASE_RE.search(text) else "script"


def find_duplicate_tests(source, path):
    """Report repeated test definitions that can share a namespace."""
    try:
        tree = ast.parse(source, filename=path)
    except SyntaxError:
        return []  # The subprocess reports syntax errors through the usual failure path.
    errors = []

    def visit(node, scope, seen):
        if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)):
            if not node.name.startswith("test"):
                return
            for decorator in node.decorator_list:
                if isinstance(decorator, ast.Name) and decorator.id == "overload":
                    return
                if isinstance(decorator, ast.Attribute) and decorator.attr in {"overload", "setter"}:
                    return
            first = seen.setdefault(node.name, node.lineno)
            if first != node.lineno:
                errors.append(f"{path}: {scope}.{node.name} is defined on lines {first} and {node.lineno}")
        elif isinstance(node, ast.If):
            # Both branches can shadow earlier definitions, but cannot shadow each other.
            other = seen.copy()
            for statement in node.body:
                visit(statement, scope, seen)
            for statement in node.orelse:
                visit(statement, scope, other)
            for name, line in other.items():
                seen.setdefault(name, line)
        elif not isinstance(node, ast.ClassDef):
            for child in ast.iter_child_nodes(node):
                visit(child, scope, seen)

    visit(tree, "<module>", {})
    for node in ast.walk(tree):
        if isinstance(node, ast.ClassDef):
            seen = {}
            for statement in node.body:
                visit(statement, node.name, seen)
    return errors


def count_skipped(output):
    """skipped=N on unittest's last result line."""
    results = UNITTEST_RESULT_RE.findall(output)
    found = re.search(r"\bskipped=(\d+)", results[-1]) if results else None
    return int(found[1]) if found else 0


def count_checks(kind, stdout_lines, output):
    """How many checks the file ran, as the file reports it."""
    ran = RAN_RE.findall(output)
    if kind == "unittest" or ran:
        if not ran:
            return 0
        passed = PASSED_RE.findall(output)
        return max(0, int(ran[-1]) - count_skipped(output), int(passed[-1]) if passed else 0)
    if kind == "script":
        counts = CHECKS_RE.findall("\n".join(line for line in output.splitlines()
                                             if not SKIP_RE.fullmatch(line.strip())))
        if counts:
            return int(counts[-1])
        return sum(1 for line in map(str.strip, stdout_lines)
                   if not SKIP_RE.fullmatch(line) and SCRIPT_RESULT_RE.search(line))
    return 0


# Files that need more than the default per-file cap: test_plan_rows_forever.py rebuilds every plan and took 961 s
# on a loaded build VM on 2026-12-17 (it was cut at 600 s twice in a final gate).
SLOW_FILES = {"test_plan_rows_forever.py": 1800}

# Rough seconds used only to choose the order in which files start.
ESTIMATED_SECONDS = {
    "test_plan_rows_forever.py": 960,
    "test_route_guard.py": 220,
    "test_dungeon_plan_sql.py": 180,
    "test_docs_lists.py": 130,
    "test_route_update.py": 120,
    "test_forever_instances.py": 90,
    "test_plan_clearance.py": 80,
    "test_git_merge_regen.py": 70,
    "test_fight_back_rows.py": 40,
    "test_cpp_brackets.py": 30,
}

# Repo-relative paths that need exclusive access to a shared resource. Give the reason beside each entry.
ALONE = set()

DISCOVERY_COUNT = r"""
import sys
import unittest

loader = unittest.TestLoader()
tests = loader.discover(sys.argv[1], pattern='test_*.py')
if loader.errors:
    sys.exit('\n'.join(loader.errors))
print('Discovery count:', tests.countTestCases())
"""


def run_child(argv, timeout):
    """Capture output without waiting for descendants to close inherited pipes."""
    posix = os.name == "posix"
    with tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err:
        try:
            child = subprocess.Popen(argv, cwd=ROOT, stdout=out, stderr=err, start_new_session=posix)
        except OSError as error:
            return 1, "", str(error)
        timeout_message = ""
        with child:
            try:
                code = child.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                code = 124
                timeout_message = f"\ntimed out after {timeout} s"
            finally:
                # Compilers and other descendants must release the worker slot with their test file.
                if posix:
                    try:
                        os.killpg(child.pid, signal.SIGKILL)
                    except ProcessLookupError:
                        pass
                elif child.poll() is None:
                    child.kill()
        out.seek(0)
        err.seek(0)
        return code, out.read().decode("utf-8", "replace"), err.read().decode("utf-8", "replace") + timeout_message


def run_one(test_file, timeout=600):
    """Run one attempt in a subprocess, keeping this worker until the child exits."""
    if test_file.duplicate_tests:
        test_file.code = 1
        test_file.output = "\n".join(test_file.duplicate_tests)
        return test_file

    directory, name = os.path.split(test_file.path)
    argv = [sys.executable, test_file.path]
    if test_file.kind == "unittest":
        argv = [sys.executable, "-c", UNITTEST_MAIN, test_file.path]
        if directory != TESTS_GLOB_DIR:
            argv = [sys.executable, "-c", UNITTEST_MAIN, "discover", "-s", directory, "-p", name]
    timeout = max(timeout, SLOW_FILES.get(os.path.basename(test_file.path), 0))
    start = time.monotonic()
    test_file.code, stdout, stderr = run_child(argv, timeout)
    test_file.seconds += time.monotonic() - start
    test_file.output = (stdout + "\n" + stderr).strip()
    test_file.checked = count_checks(test_file.kind, stdout.splitlines(), test_file.output)
    ran = RAN_RE.findall(test_file.output)
    test_file.ran = int(ran[-1]) if ran else 0
    test_file.skipped = count_skipped(test_file.output) if ran else 0
    lines = [line.strip() for line in test_file.output.splitlines()]
    skip_line = next((line for line in lines if SKIP_RE.fullmatch(line)), "")
    test_file.failed_line = ""
    if test_file.kind == "script" and test_file.code == 0:
        test_file.failed_line = next((line for line in lines if FAILED_LINE_RE.fullmatch(line)), "")
    passed = test_file.code == 0 and not test_file.failed_line
    test_file.ok = passed and test_file.checked > 0
    test_file.skip = ""
    if passed and test_file.checked == 0:
        test_file.skip = skip_line or ("%d tests skipped" % test_file.skipped if test_file.skipped else "")
    test_file.part_skip = ""
    if test_file.kind == "script" and test_file.ok and skip_line:
        reason = SKIP_REASON_RE.search(skip_line)
        test_file.part_skip = (reason[1] or reason[2]).strip()
    return test_file


def print_output(title, output):
    print(title)
    for line in output.splitlines()[-40:]:
        print("         | " + line)


def find_tests(words=None, test_dir=TESTS_GLOB_DIR):
    directory = os.path.join(ROOT, test_dir)
    if not os.path.isdir(directory):
        return []
    files = sorted(
        os.path.join(test_dir, name).replace(os.sep, "/")
        for name in os.listdir(directory)
        if name.startswith("test_") and name.endswith(".py")
    )
    if words:
        files = [f for f in files if any(word in os.path.basename(f) for word in words)]
    return files


def positive_int(value):
    jobs = int(value)
    if jobs < 1:
        raise argparse.ArgumentTypeError("must be at least 1")
    return jobs


def main(argv=None):
    parser = argparse.ArgumentParser(description="Run Python test files in separate processes.")
    parser.add_argument("words", nargs="*", help="only files whose name contains one of these words")
    parser.add_argument("--list", action="store_true", help="print file and mode, run nothing")
    parser.add_argument("--no-rerun", action="store_true", help="a first failure counts")
    parser.add_argument("--timeout", type=int, default=600, help="seconds per file (default 600)")
    parser.add_argument("--dir", default=TESTS_GLOB_DIR, help="test directory relative to the repo root")
    parser.add_argument("--jobs", type=positive_int, default=os.environ.get("JOBS") or "4",
                        help="maximum files running at once (default JOBS or 4)")
    args = parser.parse_args(argv)

    start = time.monotonic()
    directory = os.path.relpath(os.path.join(ROOT, args.dir), ROOT).replace(os.sep, "/")
    tests = [TestFile(path) for path in find_tests(args.words, directory)]
    if not tests:
        print(f"no {directory}/test_*.py files matched")
        return 2

    if args.list:
        for test_file in tests:
            print("%-8s %s" % (test_file.kind, test_file.path))
        return 0

    print(f"run_tools_tests: {len(tests)} files under {directory}/ with up to {args.jobs} jobs", flush=True)
    expected = None
    discovery_ok = True
    if directory != TESTS_GLOB_DIR and not args.words:
        code, stdout, stderr = run_child([sys.executable, "-c", DISCOVERY_COUNT, directory], args.timeout)
        count = re.search(r"^Discovery count: (\d+)$", stdout, re.MULTILINE)
        if code == 0 and count:
            expected = int(count[1])
        else:
            discovery_ok = False
            print(f"FAILED unittest discovery for {directory}/ (exit {code})\n{stdout}{stderr}")

    run = partial(run_one, timeout=args.timeout)
    parallel = sorted((test for test in tests if test.path not in ALONE),
                      key=lambda test: -ESTIMATED_SECONDS.get(os.path.basename(test.path), 0))
    if parallel:
        with ThreadPoolExecutor(max_workers=args.jobs) as workers:
            list(workers.map(run, parallel))
    for test_file in tests:
        if test_file.path in ALONE:
            run(test_file)
    if not args.no_rerun:
        for test_file in tests:
            if not test_file.ok and not test_file.skip:
                test_file.retried = True
                test_file.first_failure = test_file.output or "(no output, exit %d)" % test_file.code
                run(test_file)

    failed, known, passed, skipped = [], [], [], []
    for test_file in tests:
        line = f"{test_file.kind:8} {test_file.checked:<4} {test_file.seconds:6.1f}s  {test_file.path}"
        if test_file.ok:
            passed.append(test_file)
            notes = "  (passed on the retry)" if test_file.retried else ""
            if test_file.skipped:
                notes += f"  ({test_file.skipped} skipped)"
            if test_file.part_skip:
                notes += f"  (part skipped: {test_file.part_skip})"
            print(f"PASS     {line}{notes}")
        elif test_file.skip and not test_file.retried:
            skipped.append(test_file)
        elif test_file.checked > 0 and test_file.path in KNOWN_FAILING:
            known.append(test_file)
            print(f"KNOWN    {line}  ({KNOWN_FAILING[test_file.path]})")
        else:
            failed.append(test_file)
            status = f"signal {-test_file.code}" if test_file.code < 0 else f"exit {test_file.code}"
            why = ", ran zero checks" if test_file.checked == 0 else ""
            if test_file.failed_line:
                why = f", says checks failed: {test_file.failed_line}"
            elif test_file.skip:
                why = ", failed first and the retry skipped"
            print(f"FAILED   {line}  ({status}{why})")

    for test_file in failed:
        if test_file.skip:
            print_output(f"First failure of {test_file.path} (the retry skipped):", test_file.first_failure)
        if test_file.output:
            print_output(f"Output from {test_file.path}:", test_file.output)
    for test_file in passed:
        if test_file.retried:
            print_output(f"First failure of {test_file.path} (passed on the retry):", test_file.first_failure)

    if expected is not None:
        ran = sum(test_file.ran for test_file in tests if test_file.kind == "unittest")
        discovery_ok = ran == expected
        status = "" if discovery_ok else "FAILED discovery count: "
        print(f"{status}{ran} unittest tests ran and {expected} were found by discovery")

    retries = sum(test_file.retried for test_file in passed)
    print("%d files: %d passed, %d skipped, %d known-failing (issue listed), %d failed"
          % (len(tests), len(passed), len(skipped), len(known), len(failed))
          + (", %d passed on the retry" % retries if retries else ""))
    for test_file in skipped:
        print("SKIPPED  %s  |  %s  (not run)" % (test_file.path, test_file.skip))
    print("Slowest files (up to 10):")
    for test_file in sorted(tests, key=lambda test: -test.seconds)[:10]:
        print(f"  {test_file.seconds:6.1f}s  {test_file.path}")
    print(f"Total time: {time.monotonic() - start:.1f}s")
    return 1 if failed or not discovery_ok else 0


if __name__ == "__main__":
    sys.exit(main())
