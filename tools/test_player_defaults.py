#!/usr/bin/env python3
"""Check the player switch rules against fixtures and the shipped templates."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
TOOL = REPO / "tools/check_player_defaults.py"


def run_tool(root):
    return subprocess.run(
        [sys.executable, str(TOOL), "--root", str(root)],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
    )


class PlayerDefaultsTest(unittest.TestCase):
    def make_fixture(self, value="0", shipped="0", why="Players can opt in.", extra=""):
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
            f"TortoiseBots.Party.Chat\tgroup\t1.0\t{shipped}\tBots talk in party chat.\t{why}\n",
            encoding="utf-8",
        )
        (data / "switch-reasons.tsv").write_text(
            "key\tgroup\tnotice\twhy\nAiPlayerbot.Documented\tdungeon\tBots rest.\tPlayers can opt in.\n",
            encoding="utf-8",
        )
        (data / "run-only-switches.txt").write_text("AiPlayerbot.RunOnly\n", encoding="utf-8")
        (data / "switch-keys-0.4.1.txt").write_text("AiPlayerbot.Old\n", encoding="utf-8")
        return root

    def test_new_player_switch_ships_off(self):
        result = run_tool(self.make_fixture(value="1", shipped="1"))
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("TortoiseBots.Party.Chat: new player switch ships on", result.stdout)

    def test_approved_player_switch_can_ship_on(self):
        result = run_tool(self.make_fixture(value="1", shipped="1", why="approved: open question"))
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_shipped_value_matches_the_template(self):
        result = run_tool(self.make_fixture(value="0", shipped="1", why="approved: open question"))
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("TortoiseBots.Party.Chat: shipped value 1 differs from the template value 0", result.stdout)

    def test_new_binary_keys_need_classification(self):
        result = run_tool(self.make_fixture(extra="TortoiseBots.Unlisted = 0\n"))
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertEqual(result.stdout.strip(), "TortoiseBots.Unlisted: say who notices this switch")

    def test_shipped_files(self):
        result = run_tool(REPO)
        self.assertEqual(result.returncode, 0, result.stdout)


if __name__ == "__main__":
    unittest.main()
