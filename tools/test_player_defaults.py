#!/usr/bin/env python3
"""Check the player switch rules against fixtures and the shipped templates."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
TOOL = REPO / "tools/check_player_defaults.py"


def run_tool(root, *options):
    return subprocess.run(
        [sys.executable, str(TOOL), "--root", str(root), *options],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
    )


class PlayerDefaultsTest(unittest.TestCase):
    def make_fixture(self, value="0", shipped="0", why="Players can opt in.", extra="", since="1.0"):
        scratch = tempfile.TemporaryDirectory(prefix="player-defaults-", dir=REPO)
        self.addCleanup(scratch.cleanup)
        root = Path(scratch.name)
        conf = root / "forever/conf"
        data = root / "forever/data"
        conf.mkdir(parents=True)
        data.mkdir(parents=True)
        (conf / "tortoisebots.conf.dist").write_text(f"TortoiseBots.Party.Chat = {value}\n{extra}", encoding="utf-8")
        (conf / "aiplayerbot.conf.dist").write_text(
            "AiPlayerbot.RunOnly = 1\nAiPlayerbot.Documented = 0\nAiPlayerbot.Old = 1\n"
            "AiPlayerbot.Limit = 9\n# AiPlayerbot.Example = 1\n; AiPlayerbot.OtherExample = 0\n",
            encoding="utf-8",
        )
        (data / "player-switches.tsv").write_text(
            "key\tgroup\tsince\tshipped\tnotice\twhy\n"
            f"TortoiseBots.Party.Chat\tgroup\t{since}\t{shipped}\tBots talk in party chat.\t{why}\n",
            encoding="utf-8",
        )
        (data / "switch-reasons.tsv").write_text(
            "key\tgroup\tnotice\twhy\nAiPlayerbot.Documented\tdungeon\tBots rest.\tPlayers can opt in.\n",
            encoding="utf-8",
        )
        (data / "run-only-switches.txt").write_text("AiPlayerbot.RunOnly\n", encoding="utf-8")
        (data / "numeric-settings.txt").write_text("AiPlayerbot.Limit\n", encoding="utf-8")
        (data / "switch-keys-0.4.1.txt").write_text("AiPlayerbot.Old\n", encoding="utf-8")
        return root

    def test_new_player_switch_ships_off(self):
        result = run_tool(self.make_fixture(value="1", shipped="1"))
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("TortoiseBots.Party.Chat: new player switch ships on", result.stdout)

    def test_approved_player_switch_can_ship_on(self):
        root = self.make_fixture(value="1", shipped="1", why="approved: Bots can answer party requests.")
        for options in ((), ("--release",)):
            with self.subTest(options=options):
                result = run_tool(root, *options)
                self.assertEqual(result.returncode, 0, result.stdout)
                self.assertNotIn("Undecided:", result.stdout)

    def test_undecided_defaults_are_listed(self):
        for why in ("approved: The default is still being decided.", "approved: This is an Open Question."):
            with self.subTest(why=why):
                root = self.make_fixture(value="1", shipped="1", why=why)
                result = run_tool(root)
                self.assertEqual(result.returncode, 0, result.stdout)
                self.assertIn("Undecided:\n  TortoiseBots.Party.Chat: 1", result.stdout)

    def test_release_refuses_undecided_defaults(self):
        root = self.make_fixture(value="1", shipped="1", why="approved: open question")
        result = run_tool(root, "--release")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("Undecided:\n  TortoiseBots.Party.Chat: 1", result.stdout)

    def test_open_default_is_listed_on_the_page_and_fails_only_in_release_mode(self):
        root = self.make_fixture(value="1", shipped="1", why="open: The release value is under review.")
        result = run_tool(root)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("Undecided:\n  TortoiseBots.Party.Chat: 1", result.stdout)
        result = run_tool(root, "--release")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("Undecided:\n  TortoiseBots.Party.Chat: 1", result.stdout)
        (root / "docs/server").mkdir(parents=True)
        result = subprocess.run(
            [sys.executable, str(TOOL.with_name("gen_switches_page.py")), "--root", str(root)],
            capture_output=True, text=True,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        page = (root / "docs/server/switches.md").read_text(encoding="utf-8")
        self.assertIn("| Undecided. The release value is under review. |", page)

    def test_old_player_switch_needs_approval_to_ship_on(self):
        root = self.make_fixture(value="1", shipped="1", since="0.4.1")
        with (root / "forever/data/switch-keys-0.4.1.txt").open("a", encoding="utf-8") as baseline:
            baseline.write("TortoiseBots.Party.Chat\t0\n")
        result = run_tool(root)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("TortoiseBots.Party.Chat: was off in 0.4.1 and ships on without an approved reason", result.stdout)

    def test_unlisted_old_switch_turned_on_needs_classification(self):
        root = self.make_fixture()
        (root / "forever/data/switch-keys-0.4.1.txt").write_text("AiPlayerbot.Old\t0\n", encoding="utf-8")
        result = run_tool(root)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertEqual(result.stdout.strip(), "AiPlayerbot.Old: say who notices this switch")

    def test_old_switches_turned_on_with_boolean_text(self):
        for value in ("true", '" YeS "', "on", "0", "off"):
            with self.subTest(value=value):
                root = self.make_fixture(extra=f"TortoiseBots.Unlisted = {value}\n")
                with (root / "forever/data/switch-keys-0.4.1.txt").open("a", encoding="utf-8") as baseline:
                    baseline.write("TortoiseBots.Unlisted\t0\n")
                result = run_tool(root)
                if value in ("0", "off"):
                    self.assertEqual(result.returncode, 0, result.stdout)
                else:
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertEqual(result.stdout.strip(), "TortoiseBots.Unlisted: say who notices this switch")

    def test_old_dungeon_switch_can_turn_on(self):
        root = self.make_fixture()
        conf = root / "forever/conf/aiplayerbot.conf.dist"
        conf.write_text(conf.read_text(encoding="utf-8").replace("Documented = 0", "Documented = 1"), encoding="utf-8")
        with (root / "forever/data/switch-keys-0.4.1.txt").open("a", encoding="utf-8") as baseline:
            baseline.write("AiPlayerbot.Documented\t0\n")
        result = run_tool(root)
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_shipped_value_matches_the_template(self):
        result = run_tool(self.make_fixture(value="0", shipped="1"))
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("TortoiseBots.Party.Chat: shipped value 1 differs from the template value 0", result.stdout)

    def test_new_binary_keys_need_classification(self):
        result = run_tool(self.make_fixture(extra="TortoiseBots.Unlisted = 0\n"))
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertEqual(result.stdout.strip(), "TortoiseBots.Unlisted: say who notices this switch")

    def test_new_nonzero_numeric_keys_need_classification(self):
        result = run_tool(self.make_fixture(extra="TortoiseBots.Unlisted = 10\n"))
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertEqual(result.stdout.strip(), "TortoiseBots.Unlisted: say who notices this switch")

    def test_new_on_or_nonnumeric_values_need_classification(self):
        for value in ("true", "YeS", "on", '"1"', "'1'", '" true "', "5,10", "text", "NaN", "Infinity"):
            with self.subTest(value=value):
                result = run_tool(self.make_fixture(extra=f"TortoiseBots.Unlisted = {value}\n"))
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertEqual(result.stdout.strip(), "TortoiseBots.Unlisted: say who notices this switch")

    def test_new_off_values_pass(self):
        for value in ("false", "No", "off", '"OFF"', "", '""', "0.0"):
            with self.subTest(value=value):
                result = run_tool(self.make_fixture(extra=f"TortoiseBots.Unlisted = {value}\n"))
                self.assertEqual(result.returncode, 0, result.stdout)

    def test_listed_text_value_passes(self):
        root = self.make_fixture(extra='TortoiseBots.Run.RestLines = "5 10"\n')
        with (root / "forever/data/numeric-settings.txt").open("a", encoding="utf-8") as settings:
            settings.write("TortoiseBots.Run.RestLines  # Rest thresholds.\n")
        result = run_tool(root)
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_new_documented_switches_that_ship_on_are_reported(self):
        root = self.make_fixture()
        conf = root / "forever/conf/aiplayerbot.conf.dist"
        conf.write_text(conf.read_text(encoding="utf-8").replace("Documented = 0", "Documented = 1"), encoding="utf-8")
        result = run_tool(root)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("AiPlayerbot.Documented: new switch ships on in switch-reasons.tsv", result.stdout)

    def test_shipped_files(self):
        result = run_tool(REPO)
        self.assertEqual(result.returncode, 0, result.stdout)


if __name__ == "__main__":
    unittest.main()
