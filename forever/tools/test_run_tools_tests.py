#!/usr/bin/env python3
"""Unit tests for forever/tools/run_tools_tests.py.

Each test builds a throwaway repo root (forever/tools/ with fake test files), points the runner at
it, and checks discovery, scheduling, retries, the mode it picks per file, the zero-check rule, the
skip and known-failing lists, the exit code and the results reported for each file. No real test file is run.
"""
import contextlib
import io
import os
import re
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run_tools_tests as runner


def write_file(root, name, body, directory="forever/tools"):
    directory = os.path.join(root, directory)
    os.makedirs(directory, exist_ok=True)
    path = os.path.join(directory, name)
    with open(path, "w", encoding="utf-8") as f:
        f.write(body)
    return path


class RunnerTest(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.root = self._tmp.name
        self._old_root = runner.ROOT
        self._old_known = runner.KNOWN_FAILING
        runner.ROOT = self.root
        runner.KNOWN_FAILING = {}

    def tearDown(self):
        runner.ROOT = self._old_root
        runner.KNOWN_FAILING = self._old_known
        self._tmp.cleanup()

    def run_main(self, argv=()):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = runner.main(list(argv))
        return code, out.getvalue()

    def test_classify_reads_the_file_shape(self):
        self.assertEqual(runner.classify("import unittest\n\nclass T(unittest.TestCase):\n    pass\n"), "unittest")
        self.assertEqual(runner.classify('if __name__ == "__main__":\n    main()\n'), "script")
        self.assertEqual(runner.classify("failures = []\nprint('OK: pins')\n"), "script")

    def test_count_checks_unittest_reads_the_ran_line(self):
        self.assertEqual(runner.count_checks("unittest", [], "Ran 0 tests in 0.000s\n\nNO TESTS RAN"), 0)
        self.assertEqual(runner.count_checks("unittest", [], "....\nRan 12 tests in 0.007s\n\nOK"), 12)

    def test_count_checks_script_reads_reported_lines(self):
        self.assertEqual(runner.count_checks("script", ["", "  ", "PASS: x"], ""), 1)
        self.assertEqual(runner.count_checks("script", ["", "  "], ""), 0)

    def test_modes_are_chosen_per_file_and_all_pass(self):
        write_file(self.root, "test_unit.py",
                   "import unittest\n\nclass T(unittest.TestCase):\n    def test_ok(self):\n        self.assertTrue(True)\n")
        write_file(self.root, "test_script_main.py",
                   'def main():\n    print("OK: main guard")\n\nif __name__ == "__main__":\n    main()\n')
        write_file(self.root, "test_script_flat.py", "print('PASS: module level')\n")
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertIn("PASS     unittest", out)
        self.assertIn("PASS     script   ", out)
        self.assertIn("3 files: 3 passed, 0 skipped, 0 known-failing (issue listed), 0 failed", out)

    def test_a_script_file_that_prints_nothing_runs_zero_checks_and_fails(self):
        write_file(self.root, "test_silent.py", "checks = []\n")
        code, out = self.run_main()
        self.assertEqual(code, 1, out)
        self.assertIn("ran zero checks", out)
        self.assertIn("0 passed, 0 skipped, 0 known-failing (issue listed), 1 failed", out)

    def test_duplicate_test_method_fails_with_both_lines(self):
        write_file(self.root, "test_duplicate.py",
                   "import unittest\nclass T(unittest.TestCase):\n"
                   "    def test_twice(self):\n        pass\n"
                   "    def test_twice(self):\n        pass\n")
        code, out = self.run_main()
        self.assertEqual(code, 1, out)
        self.assertIn("forever/tools/test_duplicate.py: T.test_twice is defined on lines 3 and 5", out)

    def test_duplicate_module_test_fails_with_both_lines(self):
        write_file(self.root, "test_duplicate.py",
                   "def test_twice():\n    pass\n"
                   "async def test_twice():\n    pass\n"
                   "print('PASS')\n")
        code, out = self.run_main()
        self.assertEqual(code, 1, out)
        self.assertIn("forever/tools/test_duplicate.py: <module>.test_twice is defined on lines 1 and 3", out)

    def test_the_same_test_name_in_two_classes_passes(self):
        write_file(self.root, "test_distinct_classes.py",
                   "import unittest\n"
                   "class T(unittest.TestCase):\n    def test_ok(self):\n        pass\n"
                   "class U(unittest.TestCase):\n    def test_ok(self):\n        pass\n")
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertRegex(out, r"PASS +unittest +2 ")

    def test_duplicate_helpers_pass(self):
        write_file(self.root, "test_helpers.py",
                   "def helper():\n    pass\n"
                   "def helper():\n    print('PASS')\n"
                   "helper()\n")
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertRegex(out, r"PASS +script +1 ")

    def test_mutually_exclusive_test_definitions_pass(self):
        write_file(self.root, "test_branches.py",
                   "import unittest\nclass T(unittest.TestCase):\n"
                   "    if True:\n        def test_ok(self):\n            pass\n"
                   "    else:\n        def test_ok(self):\n            self.fail()\n")
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertRegex(out, r"PASS +unittest +1 ")

    def test_property_setters_and_overloads_pass(self):
        write_file(self.root, "test_decorators.py",
                   "from typing import overload\n"
                   "class T:\n"
                   "    @property\n"
                   "    def test_value(self):\n        return self.value\n"
                   "    @test_value.setter\n"
                   "    def test_value(self, value):\n        self.value = value\n"
                   "@overload\n"
                   "def test_convert(value: int) -> int: ...\n"
                   "@overload\n"
                   "def test_convert(value: str) -> int: ...\n"
                   "def test_convert(value):\n    return int(value)\n"
                   "obj = T()\nobj.test_value = test_convert('1')\n"
                   "assert obj.test_value == 1\nprint('PASS')\n")
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertRegex(out, r"PASS +script +1 ")

    def test_explicit_skips_are_listed_at_the_end_without_a_retry(self):
        marker = os.path.join(self.root, "first-run-done")
        write_file(self.root, "test_missing_node.py",
                   "with open(%r, 'x'):\n    pass\n"
                   "print('test_missing_node: SKIP (node is not installed)')\n" % marker)
        write_file(self.root, "test_missing_compiler.py", "print('SKIP: compiler is missing (2 checks need it)')\n")
        write_file(self.root, "test_pass.py", "print('PASS: one check')\n")
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertIn("3 files: 1 passed, 2 skipped, 0 known-failing (issue listed), 0 failed", out)
        tail = out.split("3 files:", 1)[1].split("Slowest files", 1)[0]
        self.assertIn("SKIPPED  forever/tools/test_missing_node.py  |  "
                      "test_missing_node: SKIP (node is not installed)", tail)
        self.assertIn("SKIPPED  forever/tools/test_missing_compiler.py  |  "
                      "SKIP: compiler is missing (2 checks need it)", tail)

    def test_zero_checks_fail_in_either_mode_even_for_known_failures(self):
        cases = (
            ("script", "print('starting checks')\n"),
            ("script", "print('PASS: 0 checks, 0 failed')\n"),
            ("script", "print('test_empty: SKIP')\n"),
            ("script", "print('SKIP ()')\n"),
            ("script", "print('SKIP: missing dependency')\nraise SystemExit(1)\n"),
            ("script", "from unittest import main\nprint('starting checks')\nmain(exit=False)\n"),
            ("unittest", "import unittest\nclass T(unittest.TestCase):\n    pass\n"),
        )
        for index, (kind, body) in enumerate(cases):
            name = "test_empty_%d.py" % index
            with self.subTest(kind=kind, body=body):
                write_file(self.root, name, body)
                runner.KNOWN_FAILING["forever/tools/" + name] = "issue #1: dev bug"
                code, out = self.run_main(["--no-rerun", name])
                self.assertEqual(code, 1, out)
                self.assertIn("FAILED   " + kind, out)
                self.assertIn("ran zero checks", out)

    def test_a_failure_is_retried_once(self):
        marker = os.path.join(self.root, "first-run-done")
        write_file(self.root, "test_flaky.py",
                   "import os, sys\n\nmarker = %r\n"
                   "if not os.path.exists(marker):\n"
                   "    open(marker, 'w').close()\n"
                   "    print('transient failure')\n"
                   "    sys.exit(1)\n"
                   "print('OK: second run')\n" % marker)
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertIn("(passed on the retry)", out)

    def test_two_one_second_files_finish_in_under_two_seconds(self):
        for name in ("test_a.py", "test_b.py"):
            write_file(self.root, name, "import time\ntime.sleep(1)\nprint('PASS')\n")
        start = time.monotonic()
        code, out = self.run_main(["--jobs", "2"])
        self.assertEqual(code, 0, out)
        self.assertLess(time.monotonic() - start, 2, out)

    def test_retry_waits_for_the_other_file_to_finish(self):
        write_file(self.root, "test_a.py",
                   "from pathlib import Path\nimport time\n"
                   "attempted = Path('attempted')\n"
                   "if not attempted.exists():\n"
                   "    deadline = time.monotonic() + 2\n"
                   "    while not Path('active').exists() and time.monotonic() < deadline:\n"
                   "        time.sleep(0.01)\n"
                   "    assert Path('active').exists()\n"
                   "    attempted.touch()\n"
                   "    raise SystemExit(1)\n"
                   "assert Path('done').exists()\n"
                   "print('PASS')\n")
        write_file(self.root, "test_b.py",
                   "from pathlib import Path\nimport time\n"
                   "Path('active').touch()\n"
                   "deadline = time.monotonic() + 2\n"
                   "while not Path('attempted').exists() and time.monotonic() < deadline:\n"
                   "    time.sleep(0.01)\n"
                   "assert Path('attempted').exists()\n"
                   "time.sleep(0.25)\n"
                   "Path('done').touch()\n"
                   "print('PASS')\n")
        with patch.dict(os.environ, {"JOBS": "2"}):
            code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertIn("test_a.py  (passed on the retry)", out)

    def test_status_lines_keep_file_order(self):
        write_file(self.root, "test_a.py", "import time\ntime.sleep(0.3)\nprint('PASS')\n")
        write_file(self.root, "test_b.py", "print('PASS')\n")
        code, out = self.run_main(["--jobs", "2"])
        self.assertEqual(code, 0, out)
        lines = [line.split()[-1] for line in out.splitlines() if line.startswith("PASS ")]
        self.assertEqual(lines, ["forever/tools/test_a.py", "forever/tools/test_b.py"])

    def test_exclusive_files_run_after_parallel_files(self):
        write_file(self.root, "test_a_alone.py",
                   "from pathlib import Path\nassert Path('finished').exists()\nprint('PASS')\n")
        write_file(self.root, "test_b_parallel.py",
                   "from pathlib import Path\nimport time\ntime.sleep(0.25)\nPath('finished').touch()\nprint('PASS')\n")
        with patch.object(runner, "ALONE", {"forever/tools/test_a_alone.py"}):
            code, out = self.run_main(["--jobs", "2", "--no-rerun"])
        self.assertEqual(code, 0, out)

    @unittest.skipUnless(os.name == "posix", "requires process signals")
    def test_crash_reports_the_file_and_signal(self):
        write_file(self.root, "test_crash.py", "import os, signal\nos.kill(os.getpid(), signal.SIGTERM)\n")
        code, out = self.run_main(["--no-rerun"])
        self.assertEqual(code, 1, out)
        self.assertRegex(out, r"(?m)^FAILED .*test_crash\.py.*signal 15")

    def test_tools_fails_when_a_file_loads_no_tests(self):
        write_file(self.root, "test_empty.py", "import unittest\nclass Empty(unittest.TestCase):\n    pass\n", "tools")
        code, out = self.run_main(["--dir", "tools", "--no-rerun"])
        self.assertEqual(code, 1, out)
        self.assertIn("ran zero checks", out)

    def test_tools_compares_loaded_discovery_count(self):
        check = "import unittest\nclass Check(unittest.TestCase):\n    def test_ok(self):\n        pass\n"
        write_file(self.root, "helper.py", "VALUE = 42\n", "tools")
        write_file(self.root, "test_a.py", "from helper import VALUE\n" + check.replace("pass", "assert VALUE == 42"),
                   "tools")
        write_file(self.root, "test_b.py", check, "tools")
        code, out = self.run_main(["--dir", "tools"])
        self.assertEqual(code, 0, out)
        self.assertIn("2 unittest tests ran and 2 were found by discovery", out)

        order_dependent = "\nimport sys\nif 'test_a' in sys.modules:\n" + "\n".join(
            "    " + line for line in check.replace("Check", "Extra").splitlines())
        write_file(self.root, "test_b.py", check + order_dependent, "tools")
        code, out = self.run_main(["--dir", "tools"])
        self.assertEqual(code, 1, out)
        self.assertIn("2 unittest tests ran and 3 were found by discovery", out)

    def test_no_rerun_counts_the_first_failure(self):
        write_file(self.root, "test_bad.py", "print('FAIL: one')\nraise SystemExit(1)\n")
        code, out = self.run_main(["--no-rerun"])
        self.assertEqual(code, 1, out)
        self.assertIn("1 failed", out)

    def test_known_failing_is_reported_and_skipped(self):
        write_file(self.root, "test_known.py", "print('1 checks, 1 failed')\nraise SystemExit(1)\n")
        runner.KNOWN_FAILING = {"forever/tools/test_known.py": "issue #1: dev bug"}
        code, out = self.run_main(["--no-rerun"])
        self.assertEqual(code, 0, out)
        self.assertIn("KNOWN", out)
        self.assertIn("issue #1", out)
        self.assertIn("1 known-failing (issue listed)", out)

    def test_a_passed_subtest_beside_a_skipped_one_is_a_pass(self):
        head = "import unittest\n\nclass T(unittest.TestCase):\n"
        skip = '        with self.subTest(i=%d):\n            self.skipTest("no g++")\n'
        ok = "        with self.subTest(i=9):\n            pass\n"
        write_file(self.root, "test_one_of_two.py", head + "    def test_a(self):\n" + skip % 1 + ok)
        write_file(self.root, "test_more_skips.py", head + "    def test_a(self):\n" + skip % 1 + skip % 2 + skip % 3 +
                   "    def test_b(self):\n        pass\n")
        write_file(self.root, "test_only_skips.py", head + "    def test_a(self):\n" + skip % 1 + skip % 2)
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertRegex(out, r"(?m)^PASS +unittest +1 .*test_one_of_two\.py  \(1 skipped\)$")
        self.assertRegex(out, r"(?m)^PASS +unittest +1 .*test_more_skips\.py  \(3 skipped\)$")
        self.assertIn("3 files: 2 passed, 1 skipped, 0 known-failing (issue listed), 0 failed", out)
        self.assertIn("SKIPPED  forever/tools/test_only_skips.py  |  2 tests skipped  (not run)", out)

    def test_a_file_whose_tests_are_all_skipped_is_not_a_pass(self):
        write_file(self.root, "test_no_core.py",
                   "import unittest\n@unittest.skip('no core checkout')\nclass T(unittest.TestCase):\n"
                   "    def test_a(self):\n        pass\n    def test_b(self):\n        pass\n")
        write_file(self.root, "test_no_compiler.py",
                   "import unittest\nprint('SKIP: no compiler')\nclass T(unittest.TestCase):\n"
                   "    def setUp(self):\n        self.skipTest('no compiler')\n"
                   "    def test_a(self):\n        pass\n")
        write_file(self.root, "test_no_setup.py",
                   "import unittest\nclass T(unittest.TestCase):\n"
                   "    @classmethod\n    def setUpClass(cls):\n        raise unittest.SkipTest('no checkout')\n"
                   "    def test_a(self):\n        pass\n")
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertIn("3 files: 0 passed, 3 skipped, 0 known-failing (issue listed), 0 failed\n", out)
        self.assertIn("SKIPPED  forever/tools/test_no_core.py  |  2 tests skipped  (not run)", out)
        self.assertIn("SKIPPED  forever/tools/test_no_compiler.py  |  SKIP: no compiler  (not run)", out)
        self.assertIn("SKIPPED  forever/tools/test_no_setup.py  |  1 tests skipped  (not run)", out)

    def test_skipped_tests_are_not_counted_as_checks_but_still_ran(self):
        body = ("import unittest\nclass T(unittest.TestCase):\n"
                + "".join("    def test_%d(self):\n        pass\n" % n for n in range(3))
                + "".join("    @unittest.skip('later')\n    def test_skip_%d(self):\n        pass\n" % n for n in range(2)))
        write_file(self.root, "test_part.py", body)
        write_file(self.root, "test_part.py", body, "tools")
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertRegex(out, r"(?m)^PASS +unittest +3 .*test_part\.py  \(2 skipped\)$")
        code, out = self.run_main(["--dir", "tools"])
        self.assertEqual(code, 0, out)
        self.assertIn("5 unittest tests ran and 5 were found by discovery", out)

    def test_a_script_that_skips_a_part_says_so_on_its_pass_line(self):
        write_file(self.root, "test_part.py",
                   "print('SKIP: no g++, the pure test did not run')\nprint('OK: the pins hold')\n")
        write_file(self.root, "test_name.py",
                   "print('test_name: SKIP (node is not installed)')\nprint('3 checks, 0 failed')\n")
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertRegex(out, r"(?m)test_part\.py  \(part skipped: no g\+\+, the pure test did not run\)$")
        self.assertRegex(out, r"(?m)test_name\.py  \(part skipped: node is not installed\)$")

    def test_a_script_that_reports_failed_checks_with_code_0_fails(self):
        reports = ("3 checks, 2 failed", "test_x: 3 checks, 1 FAILED", "FAIL something", "FAIL: one", "    FAIL: indented",
                   "FAILED: 2", "FAILED (failures=1)", "2 failed", "test_x: 1 check(s) failed", "3 failure(s)",
                   "test_x: FAIL", "x_check: RESULT: FAIL", "RESULT: FAIL (1 of 3 checks)")
        for report in reports:
            with self.subTest(report=report):
                write_file(self.root, "test_red.py", "print(%r)\nprint('PASS: the rest')\n" % report)
                code, out = self.run_main()
                self.assertEqual(code, 1, out)
                self.assertIn("(exit 0, says checks failed: %s)" % report.strip(), out)
                self.assertIn("1 files: 0 passed, 0 skipped, 0 known-failing (issue listed), 1 failed", out)

    def test_a_reported_failure_wins_over_a_skip_line(self):
        write_file(self.root, "test_red.py", "print('SKIP: no g++')\nprint('FAIL: one')\n")
        code, out = self.run_main(["--no-rerun"])
        self.assertEqual(code, 1, out)
        self.assertIn("says checks failed: FAIL: one", out)

    def test_a_passed_line_with_the_word_failed_stays_a_pass(self):
        # Guard: these lines are no report of a failed check.
        lines = ("a failed write keeps the rows ... ok", "3 checks, 0 failed", "0 failed", "FAILED: 0", "0 failures",
                 "FAIL-closed path ... ok", "Failed logins are counted: OK", "OK: mutation failed as expected",
                 "MUTATION FAILED AS EXPECTED: x", "after 2 failed tries the move ends ... ok")
        write_file(self.root, "test_green.py", "".join("print(%r)\n" % line for line in lines) + "print('PASS')\n")
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertIn("1 files: 1 passed, 0 skipped, 0 known-failing (issue listed), 0 failed", out)

    def test_the_first_failure_is_shown_after_a_good_retry(self):
        write_file(self.root, "test_flaky.py",
                   "import os, sys\n\n"
                   "if not os.path.exists('first-run-done'):\n"
                   "    open('first-run-done', 'w').close()\n"
                   "    for n in range(50):\n        print('line %d' % n)\n"
                   "    print('the lock was still held')\n"
                   "    sys.exit(1)\n"
                   "print('OK: second run')\n")
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertIn("First failure of forever/tools/test_flaky.py (passed on the retry):", out)
        self.assertIn("| the lock was still held", out)
        self.assertIn("| line 11\n", out)
        self.assertNotIn("| line 10\n", out)     # the last 40 lines only
        self.assertIn("0 known-failing (issue listed), 0 failed, 1 passed on the retry\n", out)

    def test_a_failure_that_skips_on_the_retry_stays_failed(self):
        write_file(self.root, "test_gone.py",
                   "import os, sys\n\n"
                   "if not os.path.exists('first-run-done'):\n"
                   "    open('first-run-done', 'w').close()\n"
                   "    print('the first run broke')\n"
                   "    sys.exit(1)\n"
                   "print('SKIP: the server is gone')\n")
        code, out = self.run_main()
        self.assertEqual(code, 1, out)
        self.assertIn("failed first and the retry skipped", out)
        self.assertIn("| the first run broke", out)
        self.assertIn("1 files: 0 passed, 0 skipped, 0 known-failing (issue listed), 1 failed", out)

    def test_a_red_exit_stays_red_beside_skips_and_pass_lines(self):
        # Guard: whatever a file prints, an exit code other than 0 is never PASS or SKIPPED.
        write_file(self.root, "test_script.py", "print('SKIP: no g++')\nprint('PASS: the rest')\nraise SystemExit(1)\n")
        write_file(self.root, "test_unit.py",
                   "import unittest\nclass T(unittest.TestCase):\n"
                   "    def test_bad(self):\n        self.fail()\n"
                   "    @unittest.skip('later')\n    def test_later(self):\n        pass\n")
        write_file(self.root, "test_teardown.py",
                   "import unittest\ndef tearDownModule():\n    raise RuntimeError('teardown')\n"
                   "class T(unittest.TestCase):\n    @unittest.skip('later')\n    def test_later(self):\n        pass\n")
        code, out = self.run_main()
        self.assertEqual(code, 1, out)
        self.assertIn("3 files: 0 passed, 0 skipped, 0 known-failing (issue listed), 3 failed", out)

    def test_a_normal_pass_prints_the_same_lines_as_before(self):
        # Guard: no note on the pass line and nothing added to the summary.
        write_file(self.root, "test_green.py", "print('OK: all')\n")
        code, out = self.run_main()
        self.assertEqual(code, 0, out)
        self.assertRegex(out, r"(?m)^PASS     script   1    +\d+\.\ds  forever/tools/test_green\.py$")
        self.assertRegex(out, r"(?m)^1 files: 1 passed, 0 skipped, 0 known-failing \(issue listed\), 0 failed$")

    def test_an_unknown_sql_separator_is_named_in_a_value_error(self):
        import test_plan_rows_forever as plans
        with self.assertRaisesRegex(ValueError, re.escape(r"\s+XOR\s+")):
            plans._split_outside("a XOR b", r"\s+XOR\s+")

    def test_words_filter_files(self):
        write_file(self.root, "test_alpha.py", "print('OK: alpha')\n")
        write_file(self.root, "test_beta.py", "print('OK: beta')\n")
        tests = runner.find_tests(["alpha"])
        self.assertEqual(tests, ["forever/tools/test_alpha.py"])

    def test_no_file_matched_exits_two(self):
        code, out = self.run_main(["nothing-matches"])
        self.assertEqual(code, 2, out)


if __name__ == "__main__":
    unittest.main()
