#!/usr/bin/env python3
"""Check test selection and execution in temporary repositories."""

import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import call, patch

SELECTOR = Path(__file__).with_name("tests_for_change.py").resolve()


class TestsForChangeTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory(prefix="tbf-tests-for-change-")
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.git("init", "-q", "-b", "main")
        self.git("config", "user.name", "Test")
        self.git("config", "user.email", "test@example.invalid")

    def git(self, *args):
        return subprocess.run(
            ["git", *args], cwd=self.root, check=True, capture_output=True, text=True,
        ).stdout.strip()

    def write(self, path, source):
        file = self.root / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(source, encoding="utf-8")

    def commit(self, files):
        for path, source in files.items():
            self.write(path, source)
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "fixture")

    def check(self, *args, expected_status=0, env=None):
        result = subprocess.run(
            [sys.executable, str(SELECTOR), *args], cwd=self.root, capture_output=True, text=True, env=env,
        )
        self.assertEqual(result.returncode, expected_status, result.stdout + result.stderr)
        self.assertIn("not run", result.stdout)
        return result.stdout

    def test_body_change_includes_removed_lines_and_ranks_above_path(self):
        path = "runtime/Door.cpp"
        source = "int ResolveDoor()\n{\n    int delay = 0;\n    return 1;\n}\nint Untouched() { return 0; }\n"
        self.commit({
            path: source,
            "forever/tools/test_function.py": "assert 'ResolveDoor'\n",
            "tools/test_other.py": "assert 'Untouched' and 'ResolveDoorAgain'\n",
            "tools/test_file.py": "path = ROOT / 'runtime' / 'Door.cpp'\n",
        })
        self.write(path, source.replace("    int delay = 0;\n", ""))
        output = self.check("--list")
        self.assertIn("names ResolveDoor", output)
        self.assertIn("reads Door.cpp", output)
        self.assertLess(output.index("test_function.py"), output.index("test_file.py"))
        self.assertNotIn("test_other.py", output)

    def test_changed_declarations_types_and_constants(self):
        path = "runtime/Door.h"
        source = "int ResolveDoor(\n    int delay = 0);\nstruct DoorState {\n    int delay;\n};\n"
        source += "inline constexpr int DoorLimit =\n    2;\n"
        source += "typedef struct {\n    bool unlocked;\n} DoorStatus;\n"
        names = ("ResolveDoor", "DoorState", "DoorLimit", "DoorStatus")
        self.commit({path: source} | {f"tools/test_{name}.py": f"assert '{name}'\n" for name in names})
        changed = source.replace("delay = 0", "delay = 1").replace("int delay;", "bool delay;").replace("2;", "3;")
        self.write(path, changed.replace("bool unlocked;", "int unlocked;"))
        output = self.check()
        for name in names:
            self.assertIn(f"names {name}", output)

    def test_key_on_changed_line(self):
        path = "forever/conf/tortoisebots.conf.dist"
        self.commit({
            path: "TortoiseBots.TestSelector.Door = 0\nTortoiseBots.TestSelector.Other = 0\n",
            "tools/test_key.py": "assert 'TortoiseBots.TestSelector.Door'\n",
            "tools/test_other.py": "assert 'TortoiseBots.TestSelector.DoorExtra' or 'TortoiseBots.TestSelector.Other'\n",
        })
        self.write(path, "TortoiseBots.TestSelector.Door = 1\nTortoiseBots.TestSelector.Other = 0\n")
        output = self.check()
        self.assertIn("test_key.py", output)
        self.assertIn("names TortoiseBots.TestSelector.Door", output)
        self.assertNotIn("test_other.py", output)

    def test_changed_file_only_and_new_file(self):
        path = "forever/sql/world/door.sql"
        self.commit({
            "tools/test_added.py": "assert 'forever/sql/world/door.sql'\n",
            "tools/test_similar.py": "assert 'other-door.sql'\n",
        })
        self.write(path, "SELECT 1;\n")
        output = self.check()
        self.assertIn("reads door.sql", output)
        self.assertNotIn("test_similar.py", output)

    def test_common_name_requires_the_changed_file(self):
        path = "runtime/Door.cpp"
        tests = {f"tools/test_{i}.py": "assert 'ResolveDoor'\n" for i in range(40)}
        self.commit(tests | {
            path: "int ResolveDoor() { return 1; }\n",
            "tools/test_specific.py": "assert 'ResolveDoor' and 'runtime/Door.cpp'\n",
            "tools/test_path.py": "assert 'Door.cpp'\n",
            "tools/test_other.py": "assert 'ResolveDoor' and 'other/Door.cpp'\n",
        })
        self.write(path, "int ResolveDoor() { return 2; }\n")
        output = self.check()
        self.assertIn("names ResolveDoor and reads Door.cpp", output)
        self.assertLess(output.index("test_specific.py"), output.index("test_path.py"))
        self.assertNotIn("test_0.py", output)
        self.assertNotIn("test_other.py", output)

    def test_common_file_requires_a_name_or_another_file(self):
        path = "forever/conf/tortoisebots.conf.dist"
        read_config = "assert 'tortoisebots.conf.dist'\n"
        tests = {f"tools/test_{i}.py": read_config for i in range(40)}
        self.commit(tests | {
            path: "TortoiseBots.TestSelector.Door = 0\n",
            "runtime/Door.cpp": "int ResolveDoor() { return 1; }\n",
            "tools/test_key.py": read_config + "print('PASS: TortoiseBots.TestSelector.Door')\n",
            "tools/test_other.py": read_config + "print('PASS: Door.cpp')\n",
        })
        self.write(path, "TortoiseBots.TestSelector.Door = 1\n")
        self.write("runtime/Door.cpp", "int ResolveDoor() { return 2; }\n")
        for mode, summary in (("--list", "0 passed, 0 failed, 2 not run"), ("--run", "2 passed, 0 failed, 0 not run")):
            with self.subTest(mode=mode):
                lines = self.check(mode).splitlines()
                self.assertIn("tools/test_key.py: names TortoiseBots.TestSelector.Door", lines)
                self.assertIn("tools/test_other.py: reads Door.cpp", lines)
                self.assertEqual(lines[-2:], [
                    summary, f"Skipped file-only matches for {path} (42 tests). Run bash tools/verify_all.sh.",
                ])
                self.assertFalse(any("test_0.py" in line for line in lines))

    def test_no_matches_for_macros_or_generated_headers(self):
        self.commit({
            "runtime/Door.h": "int ResolveDoor() {\n#define DOOR_DELAY 1\n    return DOOR_DELAY;\n}\n",
            "runtime/Door.gen.h": "int GeneratedDoor() { return 1; }\n",
            "tools/test_none.py": "assert 'DOOR_DELAY' and 'ResolveDoor' and 'Door.gen.h' and 'GeneratedDoor'\n",
        })
        self.write("runtime/Door.h", "int ResolveDoor() {\n#define DOOR_DELAY 2\n    return DOOR_DELAY;\n}\n")
        self.write("runtime/Door.gen.h", "int GeneratedDoor() { return 2; }\n")
        output = self.check()
        self.assertIn("No matching tests", output)
        self.assertNotIn("test_none.py", output)
        self.assertNotIn("Skipped file-only matches", output)

    def test_common_file_only_matches_are_reported(self):
        engine = "forever/conf/aiplayerbot.conf.dist"
        module = "forever/conf/tortoisebots.conf.dist"
        tests = {f"tools/test_{i}.py": "assert 'aiplayerbot.conf.dist' and 'tortoisebots.conf.dist'\n" for i in range(41)}
        self.commit(tests | {engine: "# old comment\n", module: "# old comment\n"})
        self.write(engine, "# new comment\n")
        self.write(module, "# new comment\n")
        lines = self.check("--list").splitlines()
        self.assertEqual(lines[1:], [
            "0 passed, 0 failed, 0 not run",
            f"Skipped file-only matches for {engine} (41 tests). Run bash tools/verify_all.sh.",
            f"Skipped file-only matches for {module} (41 tests). Run bash tools/verify_all.sh.",
        ])

    def test_upstream_merge_base_and_explicit_base(self):
        path = "runtime/Door.cpp"
        self.commit({path: "int ResolveDoor() { return 1; }\n", "tools/test_door.py": "assert 'ResolveDoor'\n"})
        common = self.git("rev-parse", "HEAD")
        self.git("checkout", "-qb", "feature")
        self.commit({path: "int ResolveDoor() { return 2; }\n"})
        self.git("branch", "--set-upstream-to=main")
        self.git("checkout", "-q", "main")
        self.commit({"tools/other.txt": "upstream\n"})
        self.git("checkout", "-q", "feature")
        output = self.check()
        self.assertIn(f"Base: {common}", output)
        self.assertIn("test_door.py", output)
        head = self.git("rev-parse", "HEAD")
        output = self.check("--base", "HEAD", expected_status=2)
        self.assertIn(f"Base: {head}", output)
        self.assertIn("NOT COMPARED", output)
        self.git("checkout", "--detach", "-q")
        self.assertIn("NOT COMPARED", self.check(expected_status=2))

    def test_pushed_branch_prefers_gitlab_dev_then_origin_dev(self):
        path = "runtime/Door.cpp"
        self.commit({path: "int ResolveDoor() { return 1; }\n", "tools/test_door.py": "print('PASS: ResolveDoor check')\n"})
        origin = self.git("rev-parse", "HEAD")
        self.git("update-ref", "refs/remotes/origin/dev", origin)
        self.commit({path: "int ResolveDoor() { return 2; }\n"})
        gitlab = self.git("rev-parse", "HEAD")
        self.git("update-ref", "refs/remotes/gitlab/dev", gitlab)
        self.commit({path: "int ResolveDoor() { return 3; }\n"})
        head = self.git("rev-parse", "HEAD")
        self.git("remote", "add", "origin", ".")
        self.git("update-ref", "refs/remotes/origin/main", head)
        self.git("branch", "--set-upstream-to=origin/main")

        output = self.check("--run")
        self.assertIn(f"Base: {gitlab}", output)
        self.assertIn("PASS tools/test_door.py", output)
        self.assertNotIn("only unpushed commits", output)
        self.git("update-ref", "refs/remotes/origin/main", origin)
        self.assertIn(f"Base: {origin}", self.check())
        self.git("checkout", "--detach", "-q")
        self.assertIn(f"Base: {gitlab}", self.check())
        self.git("update-ref", "-d", "refs/remotes/gitlab/dev")
        self.assertIn(f"Base: {origin}", self.check())

    def test_pushed_tip_base_reports_unpushed_scope(self):
        self.commit({"runtime/Door.cpp": "int ResolveDoor() { return 1; }\n"})
        self.git("update-ref", "refs/remotes/gitlab/dev", "HEAD")
        self.git("remote", "add", "origin", ".")
        self.git("checkout", "-qb", "feature")
        self.commit({"runtime/Door.cpp": "int ResolveDoor() { return 2; }\n"})
        pushed = self.git("rev-parse", "HEAD")
        self.git("update-ref", "refs/remotes/origin/feature", pushed)
        self.git("branch", "--set-upstream-to=origin/feature")
        self.commit({"runtime/Door.cpp": "int ResolveDoor() { return 3; }\n"})

        note = "only unpushed commits are compared; use --base gitlab/dev for the whole branch"
        for args in ((), ("--base", "origin/feature")):
            output = self.check(*args)
            self.assertIn(f"Base: {pushed}\n{note}\n", output)
        self.assertNotIn(note, self.check("--base", "gitlab/dev"))

    def test_unrelated_upstream_falls_back_and_clean_head_is_not_compared(self):
        self.commit({"tools/test_door.py": "assert 'ResolveDoor'\n"})
        common = self.git("rev-parse", "HEAD")
        self.git("update-ref", "refs/remotes/origin/dev", common)
        unrelated = self.git("commit-tree", "HEAD^{tree}", "-m", "unrelated fixture")
        self.git("branch", "unrelated", unrelated)
        self.git("branch", "--set-upstream-to=unrelated")
        self.commit({"runtime/Door.cpp": "int ResolveDoor() { return 1; }\n"})
        output = self.check()
        self.assertIn(f"Base: {common}", output)
        self.assertIn("names ResolveDoor", output)
        self.git("update-ref", "-d", "refs/remotes/origin/dev")
        output = self.check("--run", expected_status=2)
        self.assertIn(f"Base: {self.git('rev-parse', 'HEAD')}", output)
        self.assertIn("NOT COMPARED", output)
        self.assertIn("--base REF", output)

    def compiler_path(self):
        bindir = self.root / "bin"
        bindir.mkdir()
        (bindir / "git").symlink_to(shutil.which("git"))
        return {**os.environ, "PATH": str(bindir)}

    def test_run_uses_each_python_test_mode_and_reports_unavailable_cpp(self):
        path = "runtime/Door.h"
        self.commit({
            path: "int ResolveDoor();\n",
            "tools/test_door.cpp": "int main() { return ResolveDoor(); }\n",
            "tools/test_script.py": "print('PASS: ResolveDoor check')\n",
            "forever/tools/test_unit.py": "import unittest\n\nclass DoorTest(unittest.TestCase):\n"
                                          "    def test_door(self):\n        self.assertTrue('ResolveDoor')\n",
        })
        self.write(path, "")
        env = self.compiler_path()
        output = self.check("--run", env=env)
        self.assertIn("tools/test_door.cpp: not run here", output)
        self.assertIn("2 passed, 0 failed, 1 not run", output)
        self.write("tools/test_script.py", "print('SKIP: ResolveDoor needs node')\n")
        output = self.check("--run", env=env)
        self.assertIn("tools/test_script.py: not run here (names ResolveDoor; SKIP: ResolveDoor needs node)", output)
        self.assertIn("1 passed, 0 failed, 2 not run", output)
        self.write("tools/test_script.py", "raise RuntimeError('ResolveDoor')\n")
        output = self.check("--run", expected_status=1, env=env)
        self.assertIn("1 passed, 1 failed, 1 not run", output)

    def test_run_passes_standalone_build_flags_and_scratch_argument(self):
        path = "runtime/Door.h"
        self.commit({
            path: "int ResolveDoor();\n",
            "tools/test_run_trace_writer.cpp": "int main() { return ResolveDoor(); }\n",
            "forever/tools/test_door.cpp": "int main() { return ResolveDoor(); }\n",
        })
        self.write(path, "")
        env = self.compiler_path()
        binary_text = f"#!{sys.executable}\nimport sys\nprint(f'arguments={{len(sys.argv) - 1}}')\n"
        self.write("bin/g++", f"#!{sys.executable}\n"
                   "import sys\nfrom pathlib import Path\n"
                   'print(" ".join(sys.argv[1:]))\n'
                   'binary = Path(sys.argv[-1])\n'
                   f"binary.write_text({binary_text!r})\n"
                   "binary.chmod(0o700)\n")
        (self.root / "bin/g++").chmod(0o700)
        output = self.check("--run", env=env)
        self.assertIn("-std=c++17 -Wall -Wextra -pthread tools/test_run_trace_writer.cpp runtime/RunTraceWriter.cpp",
                      output)
        self.assertIn("-std=c++17 -Wall -Wextra -I. -Iforever/src forever/tools/test_door.cpp", output)
        self.assertIn("arguments=1", output)
        self.assertIn("2 passed, 0 failed, 0 not run", output)


class StandaloneCppTest(unittest.TestCase):
    def test_dungeon_policy_uses_one_build_and_the_shard_runner(self):
        with patch.object(sys, "path", [str(SELECTOR.parent), *sys.path]):
            from tools.tests_for_change import run_cpp

        source = "tools/test_dungeon_run_policy.cpp"
        binary = "scratch/test_dungeon_run_policy"
        with patch("subprocess.run", return_value=subprocess.CompletedProcess([], 0)) as run:
            self.assertTrue(run_cpp(source, "g++", "scratch"))
        self.assertEqual(run.call_args_list, [
            call(["g++", "-std=c++17", "-Wall", "-Wextra", "-I.", "-Iforever/src", source, "-o", binary]),
            call([sys.executable, "tools/run_dungeon_run_policy.py", binary]),
        ])


if __name__ == "__main__":
    unittest.main()
