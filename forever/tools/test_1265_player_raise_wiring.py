#!/usr/bin/env python3
"""#1265: a dead player of the party. The rule is tools/test_dungeon_run_policy.cpp's (TestDeadPlayerIsGoneBackFor); this pins
the glue: who can resurrect is read from the party, and the policy's line reaches the player's chat."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


class PlayerRaiseWiring(unittest.TestCase):
    def test_the_party_read_names_a_living_bot_that_can_resurrect(self):
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("if (e.canResurrect && (f.raiserName.empty() || e.healer))", pure)

    def test_the_line_is_told_in_the_players_chat(self):
        run = text("forever/src/host/run/TbRun.cpp")
        at = run.index("if (!run.playerLine.empty())")
        block = run[at:at + 300]
        self.assertIn('TellPlayer(rec, nowMs, playerwait::Told::Raise, "TortoiseBots: " + run.playerLine);', block)
        self.assertIn("run.playerLine.clear();", block)


if __name__ == "__main__":
    unittest.main()
