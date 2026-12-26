#!/usr/bin/env python3
"""Exercise both config comparison commands with local fixtures."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


SCRIPT = Path(__file__).with_name("conf_compare.py")


class ConfCompareTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.mine = Path(folder.name) / "mine.conf"
        self.old = Path(folder.name) / "old.conf.dist"
        self.new = Path(folder.name) / "new.conf.dist"

    def run_compare(self, *args):
        return subprocess.run([sys.executable, SCRIPT, "--new", self.new, *args], capture_output=True, text=True)

    def report(self, *args):
        result = self.run_compare(*args)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stderr, "")
        return result.stdout

    def test_owner_lists_old_defaults_first_and_flags_missing_removed_and_repeated_keys(self):
        mine = b"[AiPlayerbotConf]\r\nCustom = 9\r\nRetired = 2\r\nPrevious = 1\r\nRepeated = 3\r\nrepeated = 4\r\n"
        self.mine.write_bytes(mine)
        self.old.write_text("Previous = 1.0\nCustom = 2\nChanged = 3\nSame = 1\nBuiltIn = 0\n", encoding="utf-8")
        self.new.write_text(
            "[AiPlayerbotConf]\nPrevious = 2\nRepeated = 4\nCustom = 5\nAdded = 6\nChanged = 7\nSame = 1.0\n"
            "# BuiltIn = 8\n",
            encoding="utf-8",
        )

        output = self.report("--mine", self.mine, "--old", self.old)
        self.assertLess(output.index("old default, probably never chosen by you"), output.index("Previous"))
        self.assertLess(output.index("Previous"), output.index("Custom"))
        self.assertIn("Previous = 1 (new default: 2)", output)
        self.assertIn("Custom = 9 (new default: 5)", output)
        self.assertIn("Added = 6", output)
        self.assertIn("Changed = 7", output)
        self.assertIn("BuiltIn = no line", output)
        self.assertIn("Retired = 2", output)
        self.assertIn("repeated uses line 6 = 4", output)
        self.assertNotIn("Same", output)
        self.assertNotIn("= 3", output)
        self.assertEqual(self.mine.read_bytes(), mine)

    def test_owner_without_old_ignores_order_comments_and_equivalent_values(self):
        self.mine.write_text(
            '[AiPlayerbotConf]\nText = "part=two # literal"\nNumber = "1e0"\n; Missing = 9\n'
            'StillKnown = 2\n',
            encoding="utf-8",
        )
        self.new.write_text(
            "[AiPlayerbotConf]\n# ignored = 6\nNumber = 1.0\nText = part=two # literal\n"
            "Missing = 3\n; StillKnown = 1\n",
            encoding="utf-8",
        )
        output = self.report("--mine", self.mine)
        self.assertIn("Missing = 3", output)
        self.assertIn("StillKnown = 2 (new default: no line)", output)
        self.assertNotIn("old default, probably never chosen by you", output)
        self.assertNotIn("Number", output)
        self.assertNotIn("Text", output)

    def test_markdown_lists_changed_added_and_removed_defaults(self):
        self.old.write_text('Changed = "old"\nRemoved = 8\nCommented = 7\nNumber = 1\n', encoding="utf-8")
        self.new.write_text(
            'Number = "1.0"\n# Commented = 6\nAdded = 0\nChanged = new # comment\n', encoding="utf-8",
        )
        output = self.report("--old", self.old, "--markdown")
        self.assertEqual(
            output.splitlines(),
            ["| Key | Old | New |", "| --- | --- | --- |", "| Added | no line | 0 |",
             "| Changed | old | new |", "| Commented | 7 | no line |", "| Removed | 8 | no line |"],
        )

    def test_both_reports_hide_sensitive_values_in_every_list(self):
        self.mine.write_text(
            "Password = redacted-a\nSomePass = redacted-b\nSomePass = redacted-c\n"
            "RemovedSecret = redacted-d\n",
            encoding="utf-8",
        )
        self.old.write_text("Password = redacted-a\nSomePass = redacted-e\n", encoding="utf-8")
        self.new.write_text(
            "Password = redacted-f\nSomePass = redacted-g\napiTOKEN = redacted-h\nLogInfo = redacted-i\n",
            encoding="utf-8",
        )
        owner = self.report("--mine", self.mine, "--old", self.old)
        release = self.report("--old", self.old, "--markdown")
        self.assertNotIn("redacted-", owner + release)
        self.assertIn("Password = (hidden) (new default: (hidden))", owner)
        self.assertIn("SomePass uses line 3 = (hidden)", owner)
        self.assertIn("RemovedSecret = (hidden)", owner)
        self.assertIn("apiTOKEN = (hidden)", owner)
        self.assertIn("LogInfo = (hidden)", owner)
        self.assertIn("| Password | (hidden) | (hidden) |", release)

    def test_unreadable_file_returns_two(self):
        self.new.write_text("Number = 1\n", encoding="utf-8")
        result = self.run_compare("--mine", self.mine)
        self.assertEqual(result.returncode, 2)
        self.assertIn("Cannot read", result.stderr)
        self.assertIn(self.mine.name, result.stderr)
        self.assertEqual(result.stdout, "")


if __name__ == "__main__":
    unittest.main()
