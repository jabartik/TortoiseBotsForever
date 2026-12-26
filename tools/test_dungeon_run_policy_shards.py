"""Check the standalone dungeon policy shard runner without building the C++ test."""

import subprocess
import unittest
from pathlib import Path
from threading import Barrier
from unittest.mock import patch

from tools.run_dungeon_run_policy import run_shards


class DungeonRunPolicyShardsTest(unittest.TestCase):
    def setUp(self):
        self.names = list("ABCDEFGHI")
        self.parts = {"1/4": list("AEI"), "2/4": list("BF"), "3/4": list("CG"), "4/4": list("DH")}
        self.reports = {part: (0, len(names)) for part, names in self.parts.items()}
        self.barrier = None

    def run_binary(self, command, **kwargs):
        args = command[1:]
        if args == ["--list"]:
            return subprocess.CompletedProcess(command, 0, "\n".join(self.names), "")
        if args[:2] == ["--list", "--shard"]:
            return subprocess.CompletedProcess(command, 0, "\n".join(self.parts[args[2]]), "")
        self.assertEqual(args[0], "--shard")
        if self.barrier:
            self.barrier.wait()
        code, count = self.reports[args[1]]
        return subprocess.CompletedProcess(command, code, f"test_dungeon_run_policy: ok ({count} cases)\n", "")

    def run_suite(self):
        with patch("tools.run_dungeon_run_policy.subprocess.run", side_effect=self.run_binary):
            return run_shards(Path("test_dungeon_run_policy"))

    def test_runs_four_parts_concurrently_and_counts_every_case_once(self):
        self.barrier = Barrier(4, timeout=5)
        self.assertEqual(self.run_suite(), len(self.names))

    def test_rejects_overlapping_parts_with_the_right_total(self):
        self.parts["2/4"] = list("AF")
        with self.assertRaisesRegex(RuntimeError, "2/4.*case list"):
            self.run_suite()

    def test_rejects_wrong_run_count(self):
        self.reports["3/4"] = (0, 1)
        with self.assertRaisesRegex(RuntimeError, "3/4.*expected 2 cases"):
            self.run_suite()

    def test_rejects_a_failed_part_even_if_it_reports_the_right_count(self):
        self.reports["4/4"] = (1, 2)
        with self.assertRaisesRegex(RuntimeError, "4/4.*exited with 1"):
            self.run_suite()


if __name__ == "__main__":
    unittest.main()
