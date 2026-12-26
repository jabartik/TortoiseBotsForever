"""Check the dungeon policy splitter on small sources."""

import fcntl
import io
import json
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import mock_open, patch

from tools import build_dungeon_run_policy as builder
from tools.build_dungeon_run_policy import SplitError, SplitSource, choose_parts, compile_cpp
from tools.run_dungeon_run_policy import run_shards


FIXTURE = r'''#include <charconv>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string_view>
#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

int fixtureState = -1;
namespace {
using Number = int;
constexpr Number expected = 2;
static void First()
{
    CHECK(fixtureState++ == 0);
    auto const text = u8R"note( } ) "  // RUN_CASE(Unlisted)
#endif
    )note";
    CHECK(text[1] == '}'); /* } { [ ] ( ) */
}
}
int Between() { return 2; }
namespace {
static void Second()
{
    First();
    CHECK(Between() == expected);
}
}
namespace {
#if __cplusplus >= 201703L
static void Third(bool works = true)
{
#if defined(TRY_ANOTHER_CHECK)
    CHECK(false);
#else
    CHECK(works);
#endif
}
#endif
}
static void Fourth() { Third(); }
static void Fifth() { CHECK(fixtureState == 0); CHECK(true); }

struct TestCase { const char* name; void (*run)(); };
#define RUN_CASE(name) {#name, name},
#define RUN_CALL(call) {#call, [] { call; }},
#define RUN_REPEAT(name) {#name " (repeat)", name},
static constexpr TestCase kCases[] =
{
    RUN_CASE(First)
    RUN_CASE(Second)
    RUN_CALL(Third(true))
    RUN_CASE(Fourth)
    RUN_REPEAT(First)
    RUN_CASE(Fifth)
};

int main(int argc, char** argv)
{
    bool list = false;
    bool times = false;
    unsigned part = 1, parts = 1;
    for (int i = 1; i < argc; ++i)
    {
        if (std::string_view(argv[i]) == "--list")
            list = true;
        else if (std::string_view(argv[i]) == "--times")
            times = true;
        else if (std::string_view(argv[i]) == "--shard")
        {
            std::string_view const shard(argv[++i]);
            auto const slash = shard.find('/');
            std::from_chars(shard.data(), shard.data() + slash, part);
            std::from_chars(shard.data() + slash + 1, shard.data() + shard.size(), parts);
        }
    }
    using Clock = std::chrono::steady_clock;
    unsigned index = 0, ran = 0;
    for (auto const& test : kCases)
    {
        if (index++ % parts != part - 1)
            continue;
        if (list)
        {
            std::cout << test.name << '\n';
            continue;
        }
        fixtureState = 0;
        auto const start = times ? Clock::now() : Clock::time_point{};
        test.run();
        if (times)
            std::cerr << test.name << '\t' << (Clock::now() - start).count() << '\n';
        ++ran;
    }
    if (!list)
        std::cout << "test_dungeon_run_policy: ok (" << ran << " cases)\n";
}
'''
NAMES = ["First", "Second", "Third(true)", "Fourth", "First (repeat)", "Fifth"]


class DungeonRunPolicyBuildTest(unittest.TestCase):
    def split(self, source=FIXTURE):
        return SplitSource(Path("fixture.cpp"), source)

    def test_keeps_helpers_and_groups_test_calls_in_anonymous_namespaces(self):
        split = self.split()
        parts = split.generate(3)
        self.assertEqual(split.names, NAMES)
        self.assertEqual(len(parts), 3)
        self.assertTrue(all("int Between() { return 2; }" in part for part in parts))
        self.assertTrue(all("namespace {" in part and "#define CHECK(x)" in part for part in parts))
        self.assertEqual(sum("CHECK(Between() == expected);" in part for part in parts), 1)
        self.assertEqual(sum("CHECK(text[1] == '}');" in part for part in parts), 1)
        caller = next(part for part in parts if "CHECK(Between() == expected);" in part)
        self.assertIn('u8R"note(', caller)
        self.assertIn("RUN_REPEAT(First)", caller)
        conditional = next(part for part in parts if "CHECK(works);" in part)
        self.assertIn("#if defined(TRY_ANOTHER_CHECK)", conditional)
        self.assertIn("static void Fourth() { Third(); }", conditional)

    def test_keeps_conditional_includes_in_the_shared_header(self):
        source = FIXTURE.replace("#include <iostream>", "#if __cplusplus >= 201703L\n#include <iostream>\n#endif")
        split = self.split(source)
        self.assertIn("#if __cplusplus >= 201703L\n#include <iostream>\n#endif", source[:split.includes_end])
        self.assertTrue(all("#include <iostream>" not in part for part in split.generate(3)))

    def test_rejects_missing_generated_row(self):
        split = self.split()
        parts = [part.replace("RUN_CASE(Fifth)", "") for part in split.generate(3)]
        with self.assertRaisesRegex(SplitError, r"fixture.cpp:\d+:.*Fifth"):
            split.verify_parts(parts)

    def test_rejects_missing_case_from_linked_list(self):
        command = subprocess.CompletedProcess([], 0, "\n".join(NAMES[:-1]), "")
        with patch("tools.run_dungeon_run_policy.subprocess.run", return_value=command):
            with self.assertRaisesRegex(RuntimeError, "case 6: expected 'Fifth', got None"):
                run_shards(Path("test_dungeon_run_policy"), NAMES)

    def test_preserves_the_original_line_in_part_three(self):
        split = self.split()
        part = split.generate(3)[2]
        line = 1
        for text in part.splitlines():
            directive = re.fullmatch(r'#line (\d+) "fixture.cpp"', text)
            if directive:
                line = int(directive[1])
                continue
            if "CHECK(true);" in text:
                self.assertEqual(line, FIXTURE[:FIXTURE.index("CHECK(true);")].count("\n") + 1)
                break
            line += 1
        else:
            self.fail("Fifth's assertion is missing from part three")

    def test_rejects_duplicate_case_name(self):
        source = FIXTURE.replace("RUN_CASE(Fifth)", "RUN_CASE(First)")
        with self.assertRaisesRegex(SplitError, r"fixture.cpp:\d+:.*duplicate.*First"):
            self.split(source)

    def test_rejects_unknown_case_row(self):
        source = FIXTURE.replace("RUN_CASE(Fifth)", "SOME_OTHER_MACRO(Fifth)")
        line = source[:source.index("SOME_OTHER_MACRO")].count("\n") + 1
        with self.assertRaisesRegex(SplitError, rf"fixture.cpp:{line}:.*kCases"):
            self.split(source)

    def test_rejects_unbalanced_preprocessor_branch(self):
        source = FIXTURE.replace("    CHECK(false);", "    { CHECK(false);")
        line = source[:source.index("#else")].count("\n") + 1
        with self.assertRaisesRegex(SplitError, rf"fixture.cpp:{line}:.*#else"):
            self.split(source)

    def test_part_count_respects_available_memory_and_cores(self):
        gib = 1024 ** 3
        self.assertEqual(choose_parts(32, 6 * gib - 1), 1)
        self.assertEqual(choose_parts(32, 6 * gib), 2)
        self.assertEqual(choose_parts(1, 30 * gib), 1)
        self.assertEqual(choose_parts(32, 30 * gib), 2)

    def test_compile_job_override_still_respects_available_memory_and_cores(self):
        gib = 1024 ** 3
        self.assertEqual(choose_parts(32, 30 * gib, 8), 8)
        self.assertEqual(choose_parts(32, 8 * gib, 8), 2)
        self.assertEqual(choose_parts(3, 30 * gib, 8), 3)

    def test_rejects_invalid_compile_job_override(self):
        for value in ("0", "9", "many"):
            with self.subTest(value=value), patch.dict("os.environ", {"TB_DUNGEON_RUN_MAX_COMPILE_JOBS": value}):
                with patch.object(sys, "argv", ["build", "output"]), patch.object(builder, "compile_cpp") as compile_test:
                    with patch("sys.stderr", new_callable=io.StringIO) as err, self.assertRaises(SystemExit) as error:
                        builder.main()
                compile_test.assert_not_called()
                self.assertEqual(error.exception.code, 2)
                self.assertIn("TB_DUNGEON_RUN_MAX_COMPILE_JOBS", err.getvalue())

    def test_checks_memory_under_the_build_lock(self):
        def available_memory():
            lock.assert_called_once()
            return 12 * builder.GIB

        with patch.object(sys, "argv", ["build", "output", "--jobs", "3"]), patch.dict("os.environ", {
            "TB_DUNGEON_RUN_ONE_PIECE": "0", "TB_DUNGEON_RUN_MAX_COMPILE_JOBS": "4",
        }), patch.object(builder, "open", mock_open(), create=True), patch("fcntl.flock") as lock, \
             patch.object(builder, "available_memory", available_memory), patch.object(builder, "choose_parts") as choose, \
             patch.object(builder, "SplitSource") as splitter, patch.object(Path, "read_text"):
            choose.return_value = 3
            builder.main()
        self.assertEqual(choose.call_args.args[1:], (12 * builder.GIB, 4))
        self.assertLessEqual(choose.call_args.args[0], 3)
        splitter.return_value.build.assert_called_once_with(Path("output"), 3)

    def test_rejects_invalid_lock_wait_override(self):
        for value in ("", "0", "-1", "1.5", "many"):
            with self.subTest(value=value), patch.dict("os.environ", {"TB_DUNGEON_RUN_LOCK_WAIT_SECONDS": value}):
                with patch.object(sys, "argv", ["build", "output"]), patch.object(builder, "open", create=True) as lock:
                    with patch("sys.stderr", new_callable=io.StringIO) as err, self.assertRaises(SystemExit) as error:
                        builder.main()
                lock.assert_not_called()
                self.assertEqual(error.exception.code, 2)
                self.assertIn("TB_DUNGEON_RUN_LOCK_WAIT_SECONDS", err.getvalue())

    def test_build_lock_wait(self):
        flock = fcntl.flock

        def try_flock(handle, flags):
            self.assertEqual(flags, fcntl.LOCK_EX | fcntl.LOCK_NB)
            flock(handle, flags)

        for taken, release_at, limit in ((False, None, 2), (True, 61, 62), (True, None, 2)):
            with self.subTest(taken=taken, release_at=release_at), tempfile.TemporaryDirectory(dir=".") as scratch:
                lock_path = Path(scratch) / "build.lock"
                with lock_path.open("a") as holder:
                    if taken:
                        flock(holder, fcntl.LOCK_EX)
                    elapsed = 0

                    def sleep(seconds):
                        nonlocal elapsed
                        elapsed += seconds
                        if release_at is not None and elapsed >= release_at:
                            flock(holder, fcntl.LOCK_UN)

                    def available_memory():
                        with self.assertRaises(BlockingIOError):
                            flock(holder, fcntl.LOCK_EX | fcntl.LOCK_NB)
                        return 0

                    with patch.object(sys, "argv", ["build", "output"]), patch.dict("os.environ", {
                        "TB_DUNGEON_RUN_ONE_PIECE": "0", "TB_DUNGEON_RUN_LOCK_WAIT_SECONDS": str(limit),
                    }), patch.object(builder, "open", lambda _, *args, **kwargs: open(lock_path, *args, **kwargs),
                                     create=True), patch("fcntl.flock", side_effect=try_flock), \
                         patch.object(builder, "time", create=True) as clock, \
                         patch.object(builder, "available_memory", side_effect=available_memory) as memory, \
                         patch.object(builder, "compile_cpp") as compile_test, patch.object(builder, "write_manifest"), \
                         patch("sys.stderr", new_callable=io.StringIO) as err, patch("sys.stdout", new=io.StringIO()):
                        clock.monotonic.side_effect = lambda: elapsed
                        clock.sleep.side_effect = sleep
                        if taken and release_at is None:
                            with self.assertRaises(SystemExit) as error:
                                builder.main()
                            self.assertEqual(error.exception.code, 1)
                            self.assertEqual(elapsed, limit)
                            self.assertIn("Timed out after 2 seconds", err.getvalue())
                            memory.assert_not_called()
                            compile_test.assert_not_called()
                        else:
                            builder.main()
                            memory.assert_called_once()
                            compile_test.assert_called_once()
                            flock(holder, fcntl.LOCK_EX | fcntl.LOCK_NB)
                        lines = err.getvalue().splitlines()
                        if taken:
                            self.assertIn("Another build", lines[0])
                            self.assertEqual(len(lines), 2)
                            if release_at is not None:
                                self.assertIn("60 seconds", lines[1])
                        else:
                            self.assertEqual(lines, [])
                            clock.sleep.assert_not_called()

    def test_killed_compiler_is_a_build_error(self):
        for returncode in (137, -9):
            with self.subTest(returncode=returncode):
                result = subprocess.CompletedProcess([], returncode, "", "compiler output\n")
                with patch("tools.build_dungeon_run_policy.subprocess.run", return_value=result):
                    with self.assertRaisesRegex(SplitError, r"part-3\.o \(exit 137\)\ncompiler output"):
                        compile_cpp(["-c", "part-3.cpp", "-o", "part-3.o"])

    @unittest.skipUnless(shutil.which("g++"), "g++ is required")
    def test_linked_parts_keep_cli_and_report_real_assertion_line(self):
        with tempfile.TemporaryDirectory() as scratch:
            source = Path(scratch) / "fixture.cpp"
            binary = Path(scratch) / "test_dungeon_run_policy"
            for works in (True, False):
                with self.subTest(works=works):
                    fixture = FIXTURE if works else FIXTURE.replace("CHECK(true);", "CHECK(false);")
                    source.write_text(fixture)
                    split = SplitSource(source, fixture)
                    split.build(binary, 3)
                    manifest = binary.with_suffix(".cases.json")
                    expected = json.loads(manifest.read_text())
                    self.assertEqual(expected, NAMES)
                    self.assertEqual(
                        subprocess.check_output([binary, "--list", "--shard", "2/3"], text=True).splitlines(),
                        NAMES[1::3],
                    )
                    result = subprocess.run(
                        [sys.executable, "tools/run_dungeon_run_policy.py", binary, "--expected-cases", manifest],
                        capture_output=True, text=True,
                    )
                    if works:
                        timed = subprocess.run([binary, "--times"], capture_output=True, text=True, check=True)
                        self.assertEqual([line.split("\t")[0] for line in timed.stderr.splitlines()], NAMES)
                        self.assertEqual(result.returncode, 0, result.stderr)
                        self.assertEqual(result.stdout.strip(), "test_dungeon_run_policy: ok (6 cases across 4 shards)")
                    else:
                        line = fixture[:fixture.index("CHECK(false); }")].count("\n") + 1
                        self.assertNotEqual(result.returncode, 0)
                        self.assertRegex(result.stderr, rf"Shard 2/4[^\n]*\nAssertion failed at line {line}:")


if __name__ == "__main__":
    unittest.main()
