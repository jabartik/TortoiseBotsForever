#!/usr/bin/env python3
"""Exercise both config comparison commands with local fixtures."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest


SCRIPT = Path(__file__).with_name("conf_compare.py")
TEMPLATES = SCRIPT.resolve().parent.parent / "forever"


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
        self.old.write_text("Previous = 1.0\nCustom = 2\nChanged = 3\nSame = 1\nRun.BuiltIn = 0\n", encoding="utf-8")
        self.new.write_text(
            "[AiPlayerbotConf]\nPrevious = 2\nRepeated = 4\nCustom = 5\nAdded = 6\nChanged = 7\nSame = 1.0\n"
            "# Run.BuiltIn = 8\n",
            encoding="utf-8",
        )

        output = self.report("--mine", self.mine, "--old", self.old)
        self.assertLess(output.index("old default, probably never chosen by you"), output.index("Previous"))
        self.assertLess(output.index("Previous"), output.index("Custom"))
        self.assertIn("Previous = 1 (new default: 2)", output)
        self.assertIn("Custom = 9 (new default: 5)", output)
        self.assertIn("Added = 6", output)
        self.assertIn("Changed = 7", output)
        self.assertIn("Run.BuiltIn = no line", output)
        self.assertIn("Retired = 2", output)
        self.assertIn("repeated uses line 6 = 4", output)
        self.assertNotIn("Same", output)
        self.assertNotIn("= 3", output)
        self.assertEqual(self.mine.read_bytes(), mine)

    def test_owner_without_old_ignores_order_comments_and_equivalent_values(self):
        self.mine.write_text(
            '[AiPlayerbotConf]\nText = "part=two # literal"\nNumber = "1e0"\n; Missing = 9\n'
            'Run.StillKnown = 2\n',
            encoding="utf-8",
        )
        self.new.write_text(
            "[AiPlayerbotConf]\nNumber = 1.0\nText = part=two # literal\n"
            "Missing = 3\n; Run.StillKnown = 1\n",
            encoding="utf-8",
        )
        output = self.report("--mine", self.mine)
        self.assertIn("Missing = 3", output)
        self.assertIn("Run.StillKnown = 2 (new default: no line)", output)
        self.assertNotIn("old default, probably never chosen by you", output)
        self.assertNotIn("Number", output)
        self.assertNotIn("Text", output)

    def test_owner_ignores_comment_only_defaults_without_old(self):
        self.mine.write_text("Number = 1\n", encoding="utf-8")
        self.new.write_text("Number = 1\n# Run.Commented = 8\n", encoding="utf-8")
        self.assertNotIn("Run.Commented", self.report("--mine", self.mine))

    def test_owner_ignores_comments_that_look_like_undotted_keys(self):
        self.mine.write_text("0 = 2\n", encoding="utf-8")
        self.new.write_text("Number = 1\n# 0 = off\n", encoding="utf-8")
        self.assertIn("Settings absent from the new template\n  0 = 2", self.report("--mine", self.mine))

    def test_markdown_lists_changed_added_and_removed_defaults(self):
        self.old.write_text('Changed = "old"\nRemoved = 8\nRun.Commented = 7\nNumber = 1\n', encoding="utf-8")
        self.new.write_text(
            'Number = "1.0"\n# Run.Commented = 6\nAdded = 0\nChanged = new # comment\n', encoding="utf-8",
        )
        output = self.report("--old", self.old, "--markdown")
        self.assertEqual(
            output.splitlines(),
            ["| Key | Old | New |", "| --- | --- | --- |", "| Added | no line | 0 |",
             "| Changed | old | new |", "| Removed | 8 | no line |", "| Run.Commented | 7 | no line |"],
        )

    def test_both_reports_hide_sensitive_values_in_every_list(self):
        for header in ("", "[AiPlayerbotConf]\n"):
            with self.subTest(header=header):
                self.mine.write_text(
                    header + "Password = redacted-a\nSomePass = redacted-b\nSomePass = redacted-c\n"
                    "RemovedSecret = redacted-d\nRemovedAccount = redacted-e\nPassword = redacted-a\n"
                    "CustomLogin = redacted-f\nSameHost = redacted-g\n",
                    encoding="utf-8",
                )
                self.old.write_text(
                    header + "Password = redacted-a\nSomePass = redacted-h\nCustomLogin = redacted-i\n"
                    "SameHost = redacted-g\nRemovedAccount = redacted-e\n",
                    encoding="utf-8",
                )
                self.new.write_text(
                    header + "Password = redacted-j\nSomePass = redacted-k\nApiTOKEN = redacted-l\n"
                    "Example.Info = redacted-m\nCustomLogin =\nSameHost = redacted-g\n",
                    encoding="utf-8",
                )
                owner = self.report("--mine", self.mine, "--old", self.old)
                without_old = self.report("--mine", self.mine)
                release = self.report("--old", self.old, "--markdown")
                self.assertNotIn("redacted-", owner + without_old + release)
                hidden_line = 4 if header else 3
                repeated_line = 7 if header else 6
                self.assertEqual(owner.splitlines(), [
                    "old default, probably never chosen by you",
                    "  Password = changed",
                    "Your other values that differ from the new template",
                    "  CustomLogin = changed",
                    "  SomePass = (hidden) (new default: (hidden))",
                    "Missing settings with new defaults",
                    "  ApiTOKEN (value not shown)",
                    "  Example.Info = (hidden)",
                    "Settings absent from the new template",
                    "  RemovedAccount (value not shown)",
                    "  RemovedSecret = (hidden)",
                    "Repeated settings (last line used)",
                    f"  Password uses line {repeated_line} (value not shown)",
                    f"  SomePass uses line {hidden_line} = (hidden)",
                ])
                self.assertIn("Settings missing from your file\n  ApiTOKEN (value not shown)\n", without_old)
                self.assertIn("| Password |  | changed |", release)
                self.assertIn("| CustomLogin |  | changed |", release)
                self.assertIn("| ApiTOKEN |  | (value not shown) |", release)
                self.assertIn("| RemovedAccount |  | (value not shown) |", release)
                self.assertNotIn("SameHost", release)

    def test_numeric_exceptions_require_two_short_integers(self):
        cases = (
            ("AiPlayerbot.HireMinAccountSecurity", "0", "1", True),
            ("TortoiseBots.Pool.LoginsPerMinute", "999999", "1800", True),
            ("TortoiseBots.LoginsPerPass", "1", "2", True),
            ("TortoiseBots.LoginsPerPass", "1000000", "2", False),
            ("TortoiseBots.LoginsPerPass", "1", "2.0", False),
            ("TortoiseBots.LoginsPerPass", "1", "redacted", False),
            ("Example.LoginsPerPass", "1", "2", False),
        )
        for key, before, after, visible in cases:
            with self.subTest(key=key, before=before, after=after):
                for path, value in ((self.mine, before), (self.old, before), (self.new, after)):
                    path.write_text(f"[AiPlayerbotConf]\n{key} = {value}\n", encoding="utf-8")
                owner = self.report("--mine", self.mine)
                release = self.report("--old", self.old, "--markdown")
                if visible:
                    self.assertIn(f"{key} = {before} (new default: {after})", owner)
                    self.assertIn(f"| {key} | {before} | {after} |", release)
                else:
                    self.assertIn(f"{key} = changed", owner)
                    self.assertIn(f"| {key} |  | changed |", release)

    def test_both_reports_hide_every_shipped_sensitive_key(self):
        keys = {"Example.Database", "Example.Password", "Example.Token"}
        sensitive = ("account", "login", "password", "database", "host", "token")
        templates = sorted(TEMPLATES.rglob("*.conf.dist"))
        self.assertTrue(templates)
        for path in templates:
            names = re.findall(r"(?m)^[ \t]*(?:[#;][ \t]*)?([A-Za-z0-9_.-]+)[ \t]*=", path.read_text(encoding="utf-8"))
            keys.update(name for name in names if any(part in name.lower() for part in sensitive))

        for path, value in ((self.mine, "redacted-mine"), (self.old, "redacted-old"), (self.new, "redacted-new")):
            path.write_text("".join(f"{key} = {value}\n" for key in sorted(keys)), encoding="utf-8")
        owner = self.report("--mine", self.mine, "--old", self.old)
        release = self.report("--old", self.old, "--markdown")
        self.assertNotIn("redacted-", owner + release)
        for key in sorted(keys):
            self.assertIn(f"  {key} = changed\n", owner)
            self.assertIn(f"| {key} |  | changed |", release)

    def test_file_with_no_readable_settings_returns_two_without_a_report(self):
        for header in ("", "[AiPlayerbotConf]\n"):
            valid = header + "Number = 1\n"
            invalid = ((header + "ordinary text\n", "utf-8"), ("", "utf-8"),
                       (valid, "utf-16"), (valid, "utf-16-le"), (valid, "utf-16-be"))
            for path in (self.mine, self.new, self.old):
                cases = invalid + ((header + "# Run.Commented = 8\n", "utf-8"),) if path == self.mine else invalid
                for contents, encoding in cases:
                    with self.subTest(header=header, path=path.name, contents=contents, encoding=encoding):
                        for fixture in (self.mine, self.new, self.old):
                            fixture.write_text(valid, encoding="utf-8")
                        path.write_text(contents, encoding=encoding)
                        result = self.run_compare("--mine", self.mine, "--old", self.old)
                        self.assertEqual(result.returncode, 2)
                        self.assertEqual(result.stdout, "")
                        self.assertIn(f"no settings found in {path}", result.stderr)
                        self.assertIn("plain text (UTF-8)", result.stderr)

    def test_templates_with_only_commented_keys_are_readable(self):
        for header in ("", "[AiPlayerbotConf]\n"):
            with self.subTest(header=header):
                self.mine.write_text(header + "Number = 1\n", encoding="utf-8")
                self.old.write_text(header + "; Run.Commented = 7\n", encoding="utf-8")
                self.new.write_text(header + "# Run.Commented = 8\n", encoding="utf-8")
                owner = self.report("--mine", self.mine, "--old", self.old)
                self.assertIn("Settings absent from the new template\n  Number = 1\n", owner)
                release = self.report("--old", self.old, "--markdown")
                self.assertEqual(release.splitlines(), ["| Key | Old | New |", "| --- | --- | --- |"])

    def test_unreadable_file_returns_two(self):
        self.new.write_text("Number = 1\n", encoding="utf-8")
        result = self.run_compare("--mine", self.mine)
        self.assertEqual(result.returncode, 2)
        self.assertIn("Cannot read", result.stderr)
        self.assertIn(self.mine.name, result.stderr)
        self.assertEqual(result.stdout, "")


if __name__ == "__main__":
    unittest.main()
