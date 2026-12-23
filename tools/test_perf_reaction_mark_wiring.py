#!/usr/bin/env python3
"""The reaction engine marks its trigger walk for BOTSLOW/BOTHANG."""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


class ReactionMark(unittest.TestCase):
    def test_reaction_engine_marks_before_its_triggers(self):
        source = (ROOT / "ai/playerbot/strategy/ReactionEngine.cpp").read_text()
        self.assertRegex(source, r'perfguard::Work\("engine", "triggers\.isactive",[^;]*;\s*ProcessTriggers\(false\);')


if __name__ == "__main__":
    unittest.main()
