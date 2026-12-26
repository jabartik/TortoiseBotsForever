#!/usr/bin/env python3
"""Test the merge symbol checker against committed revisions in temporary repositories."""

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

CHECKER = Path(__file__).with_name("merge_symbol_check.py").resolve()


class MergeSymbolCheckTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory(prefix="tbf-merge-symbol-")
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
        self.git("commit", "-q", "--allow-empty", "-m", "fixture")
        return self.git("rev-parse", "HEAD")

    def branches(self, base, ours, theirs):
        common = self.commit(base)
        self.git("checkout", "-qb", "ours")
        self.commit(ours)
        self.git("checkout", "-qb", "theirs", common)
        self.commit(theirs)
        return common

    def check(self, expected_status, *args, ours="ours", theirs="theirs"):
        result = subprocess.run(
            [sys.executable, str(CHECKER), ours, theirs, *args], cwd=self.root,
            capture_output=True, text=True,
        )
        self.assertEqual(result.returncode, expected_status, result.stdout + result.stderr)
        return result.stdout or result.stderr

    def test_door_helpers_removed_and_called(self):
        door = "runtime/RunDoorWatchPolicy.h"
        wait = "runtime/FollowShutDoorWaitPolicy.h"
        self.branches(
            {door: "namespace DoorWatch {\ninline bool PlaneUsable(int box) { return box; }\n"
                   "inline bool PlaneCrossed(int box) { return box; }\n}\n"},
            {door: "namespace DoorWatch {}\n"},
            {wait: "bool RoundStillNeeded(int box) {\n"
                   "    return DoorWatch::PlaneUsable(box) &&\n"
                   "        DoorWatch::PlaneCrossed(box);\n}\n"},
        )
        output = self.check(1)
        self.assertIn(f"BROKEN PlaneUsable  removed by ours ({door}:2)  used by theirs ({wait}:2)", output)
        self.assertIn(f"BROKEN PlaneCrossed  removed by ours ({door}:3)  used by theirs ({wait}:3)", output)
        self.assertRegex(output, r"Time: \d+\.\d+ s")

    def test_removed_definition_used_by_tools(self):
        source = "runtime/Door.h"
        paths = ["tools/test_door.cpp", "tools/Door.h", "forever/tools/test_door.cpp", "forever/tools/Door.h"]
        self.branches(
            {source: "int ResolveDoor() { return 1; }\n"},
            {source: "", "tools/Helper.h": "int ResolveDoor() { return 1; }\n"},
            {path: "int UseDoor() { return ResolveDoor(); }\n" for path in paths}
            | {"tools/nested/test_door.cpp": "int UseDoor() { return ResolveDoor(); }\n"},
        )
        report = json.loads(self.check(1, "--json"))
        self.assertEqual({(row["file"], row["name"]) for row in report["findings"]},
                         {(path, "ResolveDoor") for path in paths})

    def test_both_directions_and_definition_kinds(self):
        self.branches(
            {
                "runtime/Types.h": "struct DoorState {\n"
                                   "    bool latchEngaged = false, motorReady{true};\n"
                                   "    bool CanOpen() const { return true; }\n"
                                   "};\n"
                                   "using DoorAlias = DoorState;\n"
                                   "enum class DoorMode { Locked = 1, Unlocked };\n"
                                   "inline constexpr int DoorLimit = 5;\n",
                "ai/Select.cpp": "int SelectDoor() { return 0; }\n",
            },
            {"runtime/Types.h": "", "ai/Choose.cpp": "int Choose() { return SelectDoor(); }\n"},
            {
                "ai/Select.cpp": "",
                "forever/src/Reader.cpp": "bool Read(DoorState state, DoorAlias other) {\n"
                                          "    return state.latchEngaged && other.motorReady && state.CanOpen() &&\n"
                                          "        int(DoorMode::Locked) < DoorLimit;\n}\n",
            },
        )
        output = self.check(1)
        for name in ("DoorState", "DoorAlias", "latchEngaged", "motorReady", "CanOpen",
                     "DoorMode", "Locked", "DoorLimit"):
            self.assertIn(f"BROKEN {name}  removed by ours", output)
        self.assertIn("BROKEN SelectDoor  removed by theirs", output)
        self.assertNotIn("BROKEN Unlocked", output)

    def test_moved_and_duplicate_definitions(self):
        definition = "int ResolveDoor() { return 1; }\n"
        duplicate = "int SharedDoor() { return 1; }\n"
        self.branches(
            {"runtime/Old.h": definition + duplicate, "runtime/Other.h": duplicate},
            {"runtime/Old.h": "", "forever/src/Moved.cpp": definition},
            {"ai/Use.cpp": "int UseDoor() { return ResolveDoor() + SharedDoor(); }\n"},
        )
        self.assertNotIn("BROKEN", self.check(0))

    def test_removed_pure_virtual_method(self):
        header = "runtime/Door.h"
        self.branches(
            {header: "struct Door { virtual int ResolveDoor(int entry) const = 0; };\n"},
            {header: "struct Door {};\n"},
            {"ai/Use.cpp": "int UseDoor(Door const& door) { return door.ResolveDoor(4); }\n"},
        )
        self.assertIn("BROKEN ResolveDoor", self.check(1))

    def test_removed_non_const_globals(self):
        source = "runtime/Door.cpp"
        self.branches(
            {source: "int DoorCount;\nnamespace Door { static int DoorLimit = 5; inline bool DoorReady{true}; }\n"},
            {source: "extern int DoorCount;\n"},
            {"ai/Use.cpp": "bool UseDoor() { return Door::DoorReady && DoorCount < Door::DoorLimit; }\n"},
        )
        output = self.check(1)
        for name in ("DoorCount", "DoorLimit", "DoorReady"):
            self.assertIn(f"BROKEN {name}  removed by ours", output)

    def test_removed_macro_and_moved_macro(self):
        header = "runtime/Door.h"
        use = "ai/Use.cpp"
        self.branches(
            {header: "#define DoorReady(entry) \\\n    ((entry) > 0)\n# define DoorLimit 5\n#define DoorRetry 2\n"},
            {header: "/*\n#define DoorLimit 5\n*/\n", "forever/src/Moved.h": "#define DoorRetry 2\n"},
            {use: "bool UseDoor() { return DoorReady(DoorLimit + DoorRetry); }\n"},
        )
        output = self.check(1)
        self.assertIn(f"BROKEN DoorReady  removed by ours ({header}:1)  used by theirs ({use}:1)", output)
        self.assertIn(f"BROKEN DoorLimit  removed by ours ({header}:3)  used by theirs ({use}:1)", output)
        self.assertNotIn("BROKEN DoorRetry", output)

    def test_comments_strings_and_partial_words(self):
        self.branches(
            {"runtime/Old.h": "int ResolveDoor() { return 1; }\n",
             "runtime/Note.h": "/* Existing comment\n*/\n"},
            {"runtime/Old.h": ""},
            {"runtime/Note.h": '/* Existing comment\nResolveDoor();\n*/\n'
                               '// ResolveDoor();\n'
                               'const char* text = "ResolveDoor()";\n'
                               'const char* raw = R"tag(\nResolveDoor();\n)tag";\n'
                               'int LongerResolveDoor() { return 0; }\n'},
        )
        self.assertNotIn("BROKEN", self.check(0))

    def test_previous_use_and_explicit_base(self):
        base = self.branches(
            {"runtime/Old.h": "int ResolveDoor() { return 1; }\n",
             "runtime/Use.h": "int UseDoor() { return ResolveDoor(); }\n"},
            {"runtime/Old.h": ""},
            {"runtime/Use.h": "int OtherDoor() { return 2; }\nint UseDoor() { return ResolveDoor(); }\n"},
        )
        self.assertNotIn("BROKEN", self.check(0))
        self.assertNotIn("BROKEN", self.check(0, "--base", base))

    def test_required_parameter_count_changes(self):
        self.branches(
            {"runtime/Old.h": "int ResolveDoor(int entry, int delay = 0) { return entry; }\n"},
            {"runtime/Old.h": "int ResolveDoor(int entry, int delay, int mode = 0) { return entry; }\n"},
            {"ai/Use.cpp": "int UseDoor() { return ResolveDoor(4); }\n"},
        )
        output = json.loads(self.check(0, "--json"))
        self.assertGreaterEqual(output["elapsed_seconds"], 0)
        self.assertEqual(len(output["findings"]), 1)
        finding = output["findings"][0]
        self.assertEqual((finding["kind"], finding["name"]), ("CHANGED", "ResolveDoor"))
        self.assertEqual((finding["old_required"], finding["new_required"]), (1, 2))

    def test_defaulted_parameter_added_and_reference_added(self):
        self.branches(
            {"runtime/Old.h": "int ResolveDoor(int entry) { return entry; }\n"
                              "int RetryDoor(int entry) { return entry; }\n"},
            {"runtime/Old.h": "int ResolveDoor(int entry, int delay = 0) { return entry; }\n"
                              "int RetryDoor() { return 0; }\n"},
            {"ai/Use.cpp": "int UseDoor() { return ResolveDoor(4); }\nauto retry = &RetryDoor;\n"},
        )
        self.assertEqual(json.loads(self.check(0, "--json"))["findings"], [])

    def test_generated_vendor_and_short_names_are_ignored(self):
        self.branches(
            {"runtime/Old.gen.h": "int ResolveDoor() { return 1; }\n",
             "ai/third-party/Old.h": "int VendorDoor() { return 1; }\n",
             "forever/src/Old.h": "int Get() { return 1; }\nint LocalDoor() { return 1; }\n"},
            {"runtime/Old.gen.h": "", "ai/third-party/Old.h": "", "forever/src/Old.h": ""},
            {"ai/Use.cpp": "int UseDoor() { return ResolveDoor() + VendorDoor() + Get(); }\n",
             "runtime/Use.gen.h": "int UseDoor() { return LocalDoor(); }\n",
             "forever/src/vendor/Use.cpp": "int UseDoor() { return LocalDoor(); }\n"},
        )
        self.assertEqual(json.loads(self.check(0, "--json"))["findings"], [])

    def test_header_declaration_does_not_keep_definition_alive(self):
        self.branches(
            {"runtime/Old.h": "int ResolveDoor(int entry);\n",
             "runtime/Old.cpp": "int ResolveDoor(int entry) { return entry; }\n"},
            {"runtime/Old.cpp": ""},
            {"ai/Use.cpp": "int UseDoor() { return ResolveDoor(4); }\n"},
        )
        self.assertIn("BROKEN ResolveDoor", self.check(1))

    def test_clean_pair_and_bad_revision(self):
        self.branches(
            {"runtime/Old.h": "int ResolveDoor() { return 1; }\n"},
            {"runtime/Old.h": "int ResolveDoor() { return 2; }\n"},
            {"ai/Use.cpp": "int UseDoor() { return ResolveDoor(); }\n"},
        )
        self.write("runtime/Old.h", "")
        self.git("add", "runtime/Old.h")
        status = self.git("status", "--porcelain")
        self.assertEqual(json.loads(self.check(0, "--json"))["findings"], [])
        self.assertEqual(self.git("status", "--porcelain"), status)
        self.check(2, ours="absent")
        self.check(2, "--base", "absent")

    def test_same_revision(self):
        revision = self.commit({"runtime/Old.h": "int ResolveDoor() { return 1; }\n"})
        self.assertEqual(json.loads(self.check(0, "--json", ours=revision, theirs=revision))["findings"], [])

    def test_clean_report_counts_files_and_names(self):
        self.branches(
            {"runtime/Door.h": "inline int DoorLimit = 5;\n"},
            {"runtime/Door.h": "inline int DoorLimit = 6;\n"},
            {"ai/Use.cpp": "int UseDoor() { return DoorLimit; }\n"},
        )
        output = self.check(0)
        self.assertIn("base: 1 file, 1 name", output)
        self.assertIn("ours: 1 file, 1 name", output)
        self.assertIn("theirs: 2 files, 2 names", output)
        self.assertIn("OK", output)

    def test_no_eligible_files_at_base(self):
        self.branches(
            {"README.md": "# Example\n", "ai/third-party/Old.h": "int VendorDoor;\n",
             "runtime/Old.gen.h": "int GeneratedDoor;\n"},
            {"runtime/Door.h": "int DoorLimit;\n"},
            {},
        )
        self.assertIn("NOT CHECKED", self.check(2))
        report = json.loads(self.check(2, "--json"))
        self.assertEqual(report["status"], "NOT CHECKED")

    def test_explicit_base_must_be_ancestor_of_both_sides(self):
        header = "runtime/Door.h"
        self.branches({header: "int DoorLimit;\n"}, {header: "int DoorLimit = 1;\n"}, {header: "int DoorLimit = 2;\n"})
        for base in ("ours", "theirs"):
            output = self.check(2, "--base", base)
            self.assertIn("NOT CHECKED", output)
            self.assertIn("ancestor of both sides", output)

    def test_defaults_in_header_and_multiline_call(self):
        header = "runtime/Joint Door.h"
        self.branches(
            {header: "int ResolveDoor(int entry, int delay = 0);\n",
             "runtime/JointDoor.cpp": "int ResolveDoor(int entry, int delay) { return entry; }\n"},
            {header: "int ResolveDoor(int entry, int delay);\n"},
            {"runtime/Use.h": "int UseDoor() {\n    return ResolveDoor\n        (4);\n}\n"},
        )
        finding, = json.loads(self.check(0, "--json"))["findings"]
        self.assertEqual((finding["old_required"], finding["new_required"], finding["line"]), (1, 2, 2))

    def test_field_after_destructor_and_braced_initializer(self):
        self.branches(
            {"runtime/Types.h": "struct DoorState {\n"
                                "    ~DoorState() {}\n"
                                "    struct Lamp latchLamp{1};\n"
                                "    bool latchReady = false;\n"
                                "};\n"},
            {"runtime/Types.h": "struct DoorState {};\n"},
            {"ai/Use.cpp": "bool UseDoor(DoorState door) { return door.latchReady && door.latchLamp.on; }\n"},
        )
        output = self.check(1)
        self.assertIn("BROKEN latchLamp", output)
        self.assertIn("BROKEN latchReady", output)

    def test_local_constant_and_typedef_with_body(self):
        source = "runtime/Types.h"
        declaration = "int ReachDoor(bool ready) {\n    if (ready) {\n"
        self.branches(
            {source: "typedef struct { int value; } DoorSetting;\n" + declaration
                     + "        constexpr int DoorReach(5);\n        return 1;\n    }\n    return 0;\n}\n"},
            {source: "struct NewSetting { int value; };\n" + declaration
                     + "        return 1;\n    }\n    return 0;\n}\n"},
            {source: "typedef struct { int value; } DoorSetting;\n" + declaration
                     + "        constexpr int DoorReach(5);\n"
                     + "        return DoorSetting{DoorReach}.value;\n    }\n    return 0;\n}\n"},
        )
        output = self.check(1)
        self.assertIn("BROKEN DoorReach", output)
        self.assertIn("BROKEN DoorSetting", output)


if __name__ == "__main__":
    unittest.main()
