#!/usr/bin/env python3
"""Check the release switches page and its generator."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
TOOL = REPO / "tools/gen_switches_page.py"


def run_tool(root, *args):
    return subprocess.run(
        [sys.executable, str(TOOL), "--root", str(root), *args],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
    )


class SwitchesPageTest(unittest.TestCase):
    def make_fixture(self):
        scratch = tempfile.TemporaryDirectory(prefix="switches-page-", dir=REPO)
        self.addCleanup(scratch.cleanup)
        root = Path(scratch.name)
        (root / "docs/server").mkdir(parents=True)
        (root / "forever/conf").mkdir(parents=True)
        (root / "forever/data").mkdir(parents=True)
        (root / "forever/conf/tortoisebots.conf.dist").write_text(
            "TortoiseBots.Run.Zebra = 1\n"
            "TortoiseBots.Run.Yards = 12.50\n"
            "TortoiseBots.Run.Zero = 0.0\n"
            "TortoiseBots.Party.Chat = 0\n",
            encoding="utf-8",
        )
        (root / "forever/conf/aiplayerbot.conf.dist").write_text(
            "# AiPlayerbot.Alpha = 1\n"
            "AiPlayerbot.Alpha = 0\n"
            "AiPlayerbot.Beta = 1\n",
            encoding="utf-8",
        )
        (root / "forever/data/switch-reasons.tsv").write_text(
            "key\tgroup\tnotice\twhy\n"
            "TortoiseBots.Run.Zero\tdungeon\tBots wait.\tThey can rest.\n"
            "TortoiseBots.Run.Zebra\tdungeon\tBots walk.\tThey stay close.\n"
            "TortoiseBots.Run.Yards\tdungeon\tBots follow.\tThey stay close.\n"
            "AiPlayerbot.Alpha\tdungeon\tBots stop.\tThey can rest.\n"
            "AiPlayerbot.Beta\tdungeon\tBots run.\tThey stay close.\n",
            encoding="utf-8",
        )
        (root / "forever/data/player-switches.tsv").write_text(
            "key\tgroup\tsince\tshipped\tnotice\twhy\n"
            "TortoiseBots.Party.Chat\tgroup\t1.0\t0\tBots talk in party chat.\tapproved: Players can opt in.\n",
            encoding="utf-8",
        )
        return root

    def test_page_is_fresh(self):
        result = run_tool(REPO, "--check")
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_hawk_is_on_with_older_core_guidance(self):
        page = (REPO / "docs/server/switches.md").read_text(encoding="utf-8")
        hawk = next(line for line in page.splitlines() if line.startswith("| `AiPlayerbot.HunterSummonHawk` |"))
        _, _, default, _, reason, guidance, _ = hawk.split("|")
        self.assertEqual(default.strip(), "`1`")
        self.assertIn("ForeverCore 0.1.45 or newer", reason)
        self.assertEqual(guidance.strip(), "Leave at `0` on older cores because the server can stop.")
        self.assertIn("| How to change it |", page)

    def test_unknown_key_is_refused(self):
        root = self.make_fixture()
        with (root / "forever/data/switch-reasons.tsv").open("a", encoding="utf-8") as reasons:
            reasons.write("AiPlayerbot.Missing\tcombat\tBots stop.\tThey can rest.\n")
        result = run_tool(root)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("unknown key AiPlayerbot.Missing", result.stdout)

    def test_changed_conf_value_makes_check_fail(self):
        root = self.make_fixture()
        result = run_tool(root)
        self.assertEqual(result.returncode, 0, result.stdout)
        page = root / "docs/server/switches.md"
        original = page.read_text(encoding="utf-8")
        conf = root / "forever/conf/tortoisebots.conf.dist"
        conf.write_text(conf.read_text(encoding="utf-8").replace("12.50", "15"), encoding="utf-8")
        result = run_tool(root, "--check")
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("docs/server/switches.md is stale", result.stdout)
        self.assertEqual(page.read_text(encoding="utf-8"), original)

    def test_on_and_off_are_sorted_by_key(self):
        root = self.make_fixture()
        result = run_tool(root)
        self.assertEqual(result.returncode, 0, result.stdout)
        page = (root / "docs/server/switches.md").read_text(encoding="utf-8")
        dungeon = page.split("## Dungeon\n", 1)[1].split("\n## ", 1)[0]
        on, off = dungeon.split("\n### Off\n")
        self.assertIn("### On\n", on)
        self.assertEqual(self.keys_in(on), ["AiPlayerbot.Beta", "TortoiseBots.Run.Yards", "TortoiseBots.Run.Zebra"])
        self.assertEqual(self.keys_in(off), ["AiPlayerbot.Alpha", "TortoiseBots.Run.Zero"])
        self.assertIn("| `TortoiseBots.Run.Yards` | `12.50` |", on)
        self.assertIn("| `TortoiseBots.Run.Zero` | `0.0` |", off)

    def test_group_row_renders_without_empty_tables(self):
        root = self.make_fixture()
        result = run_tool(root)
        self.assertEqual(result.returncode, 0, result.stdout)
        page = (root / "docs/server/switches.md").read_text(encoding="utf-8")
        self.assertIn("## Group\n\n### Off\n", page)
        group = page.split("## Group\n", 1)[1]
        self.assertEqual(self.keys_in(group), ["TortoiseBots.Party.Chat"])
        self.assertNotIn("### On", group)
        self.assertNotIn("## Combat", page)
        self.assertNotIn("## World", page)

    def test_page_uses_public_reasons(self):
        root = self.make_fixture()
        result = run_tool(root)
        self.assertEqual(result.returncode, 0, result.stdout)
        page = (root / "docs/server/switches.md").read_text(encoding="utf-8")
        self.assertIn("| Players can opt in. |", page)
        self.assertNotIn("approved:", page)

    def test_ritual_fill_reason_has_no_internal_note(self):
        page = (REPO / "docs/server/switches.md").read_text(encoding="utf-8")
        row = next(line for line in page.splitlines() if line.startswith("| `TortoiseBots.RitualFill.Enable` |"))
        self.assertNotRegex(row, r"(?i)owner|needed:|approved:")

    def test_matching_player_reason_is_listed_once(self):
        root = self.make_fixture()
        key = "TortoiseBots.Party.Chat"
        players = (root / "forever/data/player-switches.tsv").read_text(encoding="utf-8")
        _, group, _, _, notice, why = next(line.split("\t") for line in players.splitlines() if line.startswith(key))
        with (root / "forever/data/switch-reasons.tsv").open("a", encoding="utf-8") as reasons:
            reasons.write(f"{key}\t{group}\t{notice}\t{why}\n")
        result = run_tool(root)
        self.assertEqual(result.returncode, 0, result.stdout)
        page = (root / "docs/server/switches.md").read_text(encoding="utf-8")
        self.assertEqual(page.count(f"| `{key}` |"), 1)

    def test_missing_reason_is_refused(self):
        root = self.make_fixture()
        reasons = root / "forever/data/switch-reasons.tsv"
        reasons.write_text(reasons.read_text(encoding="utf-8").replace("They can rest.", "  ", 1), encoding="utf-8")
        result = run_tool(root)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("missing reason for TortoiseBots.Run.Zero", result.stdout)

    @staticmethod
    def keys_in(table):
        return [line.split("`")[1] for line in table.splitlines() if line.startswith("| `")]


if __name__ == "__main__":
    unittest.main()
