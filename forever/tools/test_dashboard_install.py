#!/usr/bin/env python3
"""Configure and install test for the dashboard download option in the repository's CMakeLists.txt.

The build fetches the observability dashboard for the platform from this module's release, checks it against the
published SHA-256 and installs it next to worldserver, together with the generated zone art. This test runs `cmake` on
a tiny stand-in core (a no-op `trinity_add_module` and one dummy module source) with the repository added as the module:

  * release files not yet published  -> configure succeeds, one warning, no program; configure can retry
  * a release with a matching hash  -> the program lands in build/tortoise-observability and installs next to the server
  * a release with a wrong hash     -> refused with the same warning
  * TORTOISEBOTS_DASHBOARD_DOWNLOAD=OFF -> no download, no warning; the art rule stays
  * Windows install with --prefix   -> the server, program and art stay in the configured prefix

The generated ForeverCore art set (`maps/`, `icons/` and the lookup tables) is installed into `forever-art/` next to the
program, where the auto-start looks for it when `TortoiseBots.Dashboard.ArtDir` is empty.

Run:  python3 -m unittest forever/tools/test_dashboard_install.py        (needs cmake, plus Ninja for multi-config)
      DASH_INSTALL_MUTATE=1 python3 -m unittest forever/tools/test_dashboard_install.py   (install rule removed: must FAIL)
"""
import hashlib
import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CMAKE = ROOT / "CMakeLists.txt"
PROGRAM = "tortoise-observability-windows-amd64.exe" if os.name == "nt" else "tortoise-observability-linux-amd64"
WARNING = "could not download the dashboard program"
WINDOWS_PROGRAM = "tortoise-observability-windows-amd64.exe"

STANDIN_CORE = """cmake_minimum_required(VERSION 3.16)
project(standin NONE)
set(CMAKE_CXX_CREATE_STATIC_LIBRARY "")
function(trinity_add_module library loader)
endfunction()
# The stand-in has no bundled zlib. Simulate the Windows install layout on any host.
set(UNIX TRUE)
if(TEST_WINDOWS_LAYOUT)
  set(WIN32 TRUE)
  file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/worldserver-$<CONFIG>.exe" CONTENT "$<CONFIG>")
  # ForeverCore uses the absolute configured prefix for its Windows worldserver target.
  install(PROGRAMS "${CMAKE_BINARY_DIR}/worldserver-$<CONFIG>.exe"
    DESTINATION "${CMAKE_INSTALL_PREFIX}" RENAME "worldserver.exe")
endif()
add_subdirectory(module)
set_target_properties(tortoisebots PROPERTIES LINKER_LANGUAGE CXX)
"""


def module_cmake():
    text = CMAKE.read_text()
    if os.environ.get("DASH_INSTALL_MUTATE"):
        text = re.sub(r"  install\(PROGRAMS \"\$\{TB_DASH_PATH\}\".*?\n", "", text)
        assert 'install(PROGRAMS "${TB_DASH_PATH}"' not in text, "mutation did not remove the install rule"
    return text


def publish_release(directory, program_bytes, sha_hex):
    directory.mkdir(parents=True, exist_ok=True)
    (directory / PROGRAM).write_bytes(program_bytes)
    (directory / "tortoise-observability-sha256.txt").write_text(f"{sha_hex}  {PROGRAM}\n")


def write_module(tmp):
    module = tmp / "module"
    (module / "forever" / "src").mkdir(parents=True)
    (module / "forever" / "src" / "standin.cpp").write_text("")
    art = tmp / "art"
    (art / "maps").mkdir(parents=True)
    (art / "maps" / "index.json").write_text('{"1": {"w": 1, "h": 1}}')
    (art / "maps" / "1.webp").write_bytes(b"RIFF0000WEBP")
    (art / "icons").mkdir()
    (art / "icons" / "1.png").write_bytes(b"\x89PNG")
    (art / "spells-text.json").write_text("{}")
    (module / "CMakeLists.txt").write_text(module_cmake())
    (tmp / "CMakeLists.txt").write_text(STANDIN_CORE)


def configure(tmp, url, download="ON", seed=None, extra=()):
    build = tmp / "build"
    if seed:
        target = build / "tortoise-observability"
        target.mkdir(parents=True)
        (target / seed).write_bytes(b"seeded")
        os.chmod(target / seed, 0o755)
    result = subprocess.run(
        ["cmake", "-S", str(tmp), "-B", str(build),
         "-DBUILD_TORTOISEBOTS=1",
         f"-DTORTOISEBOTS_DASHBOARD_DOWNLOAD={download}",
         f"-DTORTOISEBOTS_DASHBOARD_RELEASE_URL={url}",
         f"-DTORTOISEBOTS_DASHBOARD_ART_DIR={tmp / 'art'}", *extra],
        capture_output=True, text=True)
    return result, build


def output(result):
    return " ".join((result.stdout + result.stderr).split())


@unittest.skipUnless(shutil.which("cmake"), "cmake not installed")
class DashboardInstall(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory(dir=ROOT)
        self.tmp = Path(self._tmp.name).resolve()
        self.release = self.tmp / "release"
        self.release_url = self.release.as_uri()
        write_module(self.tmp)

    def tearDown(self):
        self._tmp.cleanup()

    def test_unpublished_release_warns_once_and_can_retry(self):
        result, build = configure(self.tmp, self.release_url)
        self.assertEqual(result.returncode, 0, output(result))
        self.assertEqual(output(result).count(WARNING), 1, output(result))
        self.assertIn(self.release_url + "/tortoise-observability-sha256.txt", output(result))
        self.assertIn("run CMake configure again", output(result))
        self.assertFalse((build / "tortoise-observability" / PROGRAM).exists())

        program = b"published"
        publish_release(self.release, program, hashlib.sha256(program).hexdigest())
        result, _ = configure(self.tmp, self.release_url)
        self.assertEqual(result.returncode, 0, output(result))
        self.assertNotIn(WARNING, output(result))
        self.assertEqual((build / "tortoise-observability" / PROGRAM).read_bytes(), program)

    def test_verified_release_is_fetched_and_installed(self):
        program = b"#!/bin/sh\necho tortoise-observability\n"
        publish_release(self.release, program, hashlib.sha256(program).hexdigest())
        configured_prefix = self.tmp / "configured prefix"
        result, build = configure(self.tmp, self.release_url, extra=(f"-DCMAKE_INSTALL_PREFIX={configured_prefix}",))
        self.assertEqual(result.returncode, 0, output(result))
        self.assertNotIn(WARNING, output(result))
        fetched = build / "tortoise-observability" / PROGRAM
        self.assertEqual(fetched.read_bytes(), program)
        if os.name != "nt":
            self.assertTrue(os.access(fetched, os.X_OK), "the downloaded program is not executable")

        override_prefix = self.tmp / "override prefix"
        installed = subprocess.run(["cmake", "--install", str(build), "--prefix", str(override_prefix)],
                                   capture_output=True, text=True)
        self.assertEqual(installed.returncode, 0, output(installed))
        root = configured_prefix if os.name == "nt" else override_prefix / "bin"
        self.assertEqual((root / PROGRAM).read_bytes(), program)
        self.assertEqual((root / "forever-art" / "maps" / "index.json").read_text(), '{"1": {"w": 1, "h": 1}}')
        self.assertTrue((root / "forever-art" / "maps" / "1.webp").is_file(), "the map art was not installed")
        self.assertTrue((root / "forever-art" / "icons" / "1.png").is_file(), "the icon art was not installed")
        self.assertTrue((root / "forever-art" / "spells-text.json").is_file())

    def test_checksum_mismatch_is_refused(self):
        publish_release(self.release, b"tampered", "0" * 64)
        result, build = configure(self.tmp, self.release_url)
        self.assertEqual(result.returncode, 0, output(result))
        self.assertEqual(output(result).count(WARNING), 1, output(result))
        self.assertFalse((build / "tortoise-observability" / PROGRAM).exists())

    def test_option_off_does_not_fetch(self):
        result, build = configure(self.tmp, self.release_url, download="OFF")
        self.assertEqual(result.returncode, 0, output(result))
        self.assertNotIn(WARNING, output(result))
        self.assertNotIn("downloading the dashboard program", output(result))
        self.assertFalse((build / "tortoise-observability").exists())
        self.assertIn("forever-art", (build / "module" / "cmake_install.cmake").read_text())

    def test_install_rule_names_the_program_and_the_art(self):
        # A build folder with the program already there (a previous configure) needs no network at all.
        result, build = configure(self.tmp, self.release_url, seed=PROGRAM)
        self.assertEqual(result.returncode, 0, output(result))
        self.assertNotIn(WARNING, output(result))
        install = (build / "module" / "cmake_install.cmake").read_text()
        self.assertIn(PROGRAM, install)
        self.assertIn("forever-art", install)

    def check_windows_install(self, generator_args, configs):
        configured_prefix = self.tmp / "configured prefix"
        result, build = configure(
            self.tmp, self.release_url, seed=WINDOWS_PROGRAM,
            extra=("-DTEST_WINDOWS_LAYOUT=ON", f"-DCMAKE_INSTALL_PREFIX={configured_prefix}", *generator_args))
        self.assertEqual(result.returncode, 0, output(result))
        for config in configs:
            with self.subTest(config=config):
                override_prefix = self.tmp / f"{config} override prefix"
                installed = subprocess.run(
                    ["cmake", "--install", str(build), "--config", config, "--prefix", str(override_prefix)],
                    capture_output=True, text=True)
                self.assertEqual(installed.returncode, 0, output(installed))
                self.assertEqual((configured_prefix / "worldserver.exe").read_text(), config)
                self.assertTrue((configured_prefix / WINDOWS_PROGRAM).is_file(), output(installed))
                self.assertTrue((configured_prefix / "forever-art" / "maps" / "1.webp").is_file(), output(installed))
                self.assertFalse(override_prefix.exists(), output(installed))
                shutil.rmtree(configured_prefix)

    def test_windows_single_config_install_uses_configured_prefix(self):
        generator = "Ninja" if os.name == "nt" else "Unix Makefiles"
        if generator == "Ninja" and not shutil.which("ninja"):
            self.skipTest("Ninja not installed")
        self.check_windows_install(("-G", generator, "-DCMAKE_BUILD_TYPE=Release"), ("Release",))

    @unittest.skipUnless(shutil.which("ninja"), "Ninja not installed")
    def test_windows_multi_config_install_uses_configured_prefix(self):
        self.check_windows_install(("-G", "Ninja Multi-Config"), ("Debug", "Release"))


class BuildWiring(unittest.TestCase):
    def test_slice_option_names_the_source_list_it_reads(self):
        cmake = module_cmake()
        manifest = re.search(r"set\(TB_SLICE_LIST \$\{CMAKE_CURRENT_SOURCE_DIR\}/([^\s)]+)\)", cmake)[1]
        self.assertTrue((ROOT / manifest).is_file())
        option_at = cmake.index("option(TORTOISEBOTS_SLICE1 ")
        self.assertIn(manifest, cmake[option_at:cmake.index("\n", option_at)])
        self.assertNotIn("forever/SLICE1.txt", cmake[:option_at])

    def test_windows_launcher_accepts_the_installed_program_and_dashboard_flags(self):
        launcher = (ROOT / "tools/observability/run-dashboard-forever.ps1").read_text()
        self.assertIn(WINDOWS_PROGRAM, launcher)
        self.assertIn("Get-Setting 'TBDASH_INSTALL_DIR' $PSScriptRoot", launcher)
        self.assertIn("'-data-dir', (Get-Setting 'TBDASH_DATA_DIR' $installDir)", launcher)
        self.assertIn("'forever-art'", launcher)
        self.assertIn("@dashArgs @args", launcher)


if __name__ == "__main__":
    unittest.main()
