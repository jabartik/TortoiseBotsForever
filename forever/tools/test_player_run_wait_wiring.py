#!/usr/bin/env python3
"""Wiring pins: `.bot run status` says why a run waits, and a player-led run says it in chat once per long wait.

The rules themselves are tested in forever/tools/test_player_commander.cpp (run_status_says_why, player_wait_line).

Run: python3 -m unittest forever/tools/test_player_run_wait_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def text(rel):
    return (ROOT / rel).read_text()


class PlayerRunWait(unittest.TestCase):
    def test_the_status_line_takes_its_reason_from_the_rule(self):
        cmd = text("forever/src/host/player/TbPlayerCmdRun.cpp")
        self.assertIn("RunStatusWhy(state, run::IsPlayerLed(rec), rec.stopReason, rec.run.note)", cmd)

    def test_the_tick_tells_the_commander_once_per_wait(self):
        run = text("forever/src/host/run/TbRun.cpp")
        tick = run[run.index("void TickRun(RunRec& rec, uint32 nowMs)"):]
        self.assertIn("playerwait::WaitsForPlayerOn(run.note)", tick)
        self.assertIn("playerwait::SayDue(rec.playerWait, ", tick)
        self.assertIn("InWorld(rec.commander)", tick)
        self.assertIn("SendSysMessage", tick)
        self.assertLess(tick.index("PlayerLed::Tick(run, rec.pl, facts, anchor, dt)"), tick.index("playerwait::SayDue("))


if __name__ == "__main__":
    unittest.main()
