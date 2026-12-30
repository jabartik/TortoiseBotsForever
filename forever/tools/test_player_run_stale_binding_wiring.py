#!/usr/bin/env python3
"""Wiring pins: `.bot run start` drops a binding the caller's party has moved on from and binds the party as if there were none.

The rule itself is tested in forever/tools/test_player_commander.cpp (stale_binding_at_a_start).

Run: python3 -m unittest forever/tools/test_player_run_stale_binding_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CMD = (ROOT / "forever/src/host/player/TbPlayerCmdRun.cpp").read_text()


class StaleBindingAtAStart(unittest.TestCase):
    def test_only_a_start_drops_it_and_before_it_binds_anew(self):
        handle = CMD[CMD.index("bool HandleRunCommand("):]
        drop = handle.index("StaleStartBinding(")
        self.assertLess(handle.index('if (verb == "start")'), drop)
        self.assertLess(drop, handle.index("DriveStart(facts, player->GetGroup() != nullptr, ops);"))
        block = handle[drop:handle.index("DriveStart(facts, ")]
        self.assertIn("ReleaseAutoBind(player)", block)     # no order goes to any bot
        self.assertIn("facts.bound = false;", block)
        # A typo in the start's words keeps the binding, and a run of the player's own keyed by another tank holds it.
        self.assertLess(block.index("CheckStartWords(player, args.w)"), block.index("ReleaseAutoBind(player)"))
        self.assertIn("rec->commander == player->GetGUID() && !run::Ended(*rec)", handle[:drop])


if __name__ == "__main__":
    unittest.main()
