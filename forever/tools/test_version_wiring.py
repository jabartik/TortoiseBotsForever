#!/usr/bin/env python3
"""The module's version (`.bot version`, `.tb version`).

1. forever/cmake/TbVersion.cmake writes what it can know: a release tag, another commit, a changed checkout, a source archive
   without git (also inside another repository) and a machine without git.
2. VERSION.txt, the one place of the release number, is not behind the newest release heading of CHANGELOG.md.
3. CMakeLists.txt runs the script, and every place that shows a version asks forever/src/TbVersion.h.
4. forever/tools/test_version_pure.cpp (the text) compiles and passes when g++ is available.
"""
import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def release_key(version):
    """Sorts "0.4.0-beta" before "0.4.0" and "0.10.0" after "0.9.0"."""
    number, _, pre = version.partition("-")
    return tuple(int(part) for part in number.split(".")), not pre, pre


def git(folder, *args):
    env = dict(os.environ, GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1")
    for name in ("GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE"):
        env.pop(name, None)
    return subprocess.run(["git", "-C", str(folder), "-c", "user.name=t", "-c", "user.email=t@example.invalid", *args],
                          check=True, capture_output=True, text=True, env=env).stdout.strip()


def run_script(folder, out, *defines):
    result = subprocess.run(
        ["cmake", f"-DTB_SOURCE_DIR={folder}", f"-DTB_OUTPUT={out}", *defines, "-P",
         str(ROOT / "forever" / "cmake" / "TbVersion.cmake")], capture_output=True, text=True)
    if result.returncode:
        raise AssertionError(result.stdout + result.stderr)
    text = Path(out).read_text()
    return {key: value.strip('"') for key, value in re.findall(r"#define TB_VERSION_(\w+) (\S*)", text)}


@unittest.skipUnless(shutil.which("cmake") and shutil.which("git"), "cmake or git unavailable")
class VersionScript(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.tmp = Path(self._tmp.name)
        self.module = self.tmp / "module"
        self.module.mkdir()
        (self.module / "VERSION.txt").write_text("1.0.0\r\n")
        self.out = self.tmp / "out" / "TbVersionData.h"

    def tearDown(self):
        self._tmp.cleanup()

    def commit_module(self):
        git(self.module, "init", "-q")
        git(self.module, "add", "VERSION.txt")
        git(self.module, "commit", "-q", "-m", "one")
        return git(self.module, "rev-parse", "--short=10", "HEAD")

    def test_source_archive_without_git(self):
        self.assertEqual(run_script(self.module, self.out),
                         {"RELEASE": "1.0.0", "COMMIT": "", "TAGGED": "0", "MODIFIED": "0"})

    def test_source_archive_inside_another_repository(self):
        git(self.tmp, "init", "-q")
        git(self.tmp, "commit", "-q", "--allow-empty", "-m", "the core")
        self.assertEqual(run_script(self.module, self.out)["COMMIT"], "")

    def test_commit_tag_and_change(self):
        commit = self.commit_module()
        self.assertEqual(run_script(self.module, self.out),
                         {"RELEASE": "1.0.0", "COMMIT": commit, "TAGGED": "0", "MODIFIED": "0"})
        git(self.module, "tag", "v1.0.0")
        self.assertEqual(run_script(self.module, self.out)["TAGGED"], "1")
        (self.module / "VERSION.txt").write_text("1.0.0\n\n")
        self.assertEqual(run_script(self.module, self.out)["MODIFIED"], "1")

    def test_machine_without_git(self):
        self.commit_module()
        values = run_script(self.module, self.out, f"-DTB_GIT={self.tmp / 'no-git-here'}")
        self.assertEqual((values["RELEASE"], values["COMMIT"]), ("1.0.0", ""))


class VersionWiring(unittest.TestCase):
    def test_version_file_is_not_behind_the_changelog(self):
        released = re.findall(r"(?m)^## v(\S+) \(", read("CHANGELOG.md"))
        self.assertTrue(released)
        newest = max(released, key=release_key)
        self.assertGreaterEqual(release_key(read("VERSION.txt").strip()), release_key(newest),
                                f"raise VERSION.txt to {newest}: the changelog lists it as released")
        self.assertLess(release_key("0.4.0-beta"), release_key("0.4.0"))
        self.assertLess(release_key("0.9.0"), release_key("0.10.0"))

    def test_the_build_writes_the_header(self):
        cmake = read("CMakeLists.txt")
        self.assertIn("forever/cmake/TbVersion.cmake", cmake)
        self.assertIn("add_dependencies(tortoisebots tortoisebots_version)", cmake)

    def test_every_place_asks_the_one_source(self):
        player = read("forever/src/host/player/TbPlayerCmd.cpp")
        self.assertIn('"TortoiseBots: version: " + VersionReport()', player)
        self.assertIn('"TBM:VERSION|" + BuildVersion()', player)
        self.assertIn('{ "version", HandleVersion,', read("forever/src/TbScripts.cpp"))
        self.assertIn("VersionLine(BuildVersion())", read("forever/src/host/TbAddonRoster.cpp"))
        self.assertIn('#include "TbVersion.h"', read("host/ModuleVersion.h"))
        for rel in ("forever/src/host/player/TbPlayerCmd.cpp", "forever/src/TbDashboard.cpp"):
            self.assertNotIn("forever-port", read(rel), rel)
        self.assertIn("meta.moduleVersion = BuildVersion();", read("forever/src/dash/TbDashRuns.cpp"))

    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_text_checks_build_and_pass(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / "test_version_pure"
            build = subprocess.run(
                ["g++", "-std=c++20", "-O1", "-Wall", "-Wextra", "-I", str(ROOT),
                 str(ROOT / "forever" / "tools" / "test_version_pure.cpp"), "-o", str(binary)],
                capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertIn("PASS:", run.stdout)


if __name__ == "__main__":
    unittest.main()
