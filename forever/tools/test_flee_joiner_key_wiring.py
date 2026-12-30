#!/usr/bin/env python3
"""TortoiseBots.Run.FleeFinishJoinerPct: a fleeing joiner can be finished above 10 %; 0 keeps 10.
Run: python3 -m unittest forever/tools/test_flee_joiner_key_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text()


class FleeJoinerKeyWiringTest(unittest.TestCase):
    def test_the_policy_reads_the_key_and_keeps_ten_without_it(self):
        self.assertIn("Tuning().fleeFinishJoinerPct ? Tuning().fleeFinishJoinerPct : kFleeFinishJoinerPct", text("runtime/DungeonRunPolicy.h"))
        self.assertIn('GetIntDefault("TortoiseBots.Run.FleeFinishJoinerPct"', text("forever/src/host/run/TbRunTuning.cpp"))

if __name__ == "__main__":
    unittest.main()
