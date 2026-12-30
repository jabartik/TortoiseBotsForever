#!/usr/bin/env python3
"""Wiring pins: `.bot run` says and takes every step number from 1; `.tb run` keeps its own numbers.

The rewrite rule itself is tested in forever/tools/test_player_commander.cpp (case player_step_numbers), the
placed start in forever/tools/test_run_wc.cpp.

Run: python3 -m unittest forever/tools/test_player_run_steps_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def text(rel):
    return (ROOT / rel).read_text()


def func(text_, signature, end_signature):
    begin = text_.index(signature)
    end = text_.index(end_signature, begin)
    return text_[begin:end]


def joined(source):
    """Adjacent string literals and line breaks folded, so a text split over lines is found whole."""
    return re.sub(r'"\s*\n\s*"', "", source)


CMD = text("forever/src/host/player/TbPlayerCmdRun.cpp")


class PlayerRunSteps(unittest.TestCase):
    def test_a_player_start_reads_from_step_from_one(self):
        start = func(CMD, "bool StartRun(Player* player", "void ControlRun(")
        self.assertIn("run::PreflightStart(&handler, tank, leaderName, plan->name, from, fromValue, start.until, nullptr, true)", start)
        self.assertIn("run::StartRun(lead, check.plan, nowMs, startFrom, check.untilStep, check.untilText, walkFrom, false, nullptr, true)",
                      start)
        run = text("forever/src/host/run/TbRun.cpp")
        self.assertIn("facts::ResolvePlacedStart(*plan, from, fromValue, out.fromStep, playerSteps)", run)
        self.assertIn("plan->name, fromStep + (playerSteps ? 1 : 0));", run)

    def test_the_console_and_scripts_keep_their_numbers(self):
        console = text("forever/src/host/run/TbRunCommands.cpp") + text("forever/src/host/TbLuaBots.cpp")
        self.assertNotIn("playerSteps", console)
        self.assertNotIn("PlayerStepNumbers", console)
        self.assertNotIn("PlayerRunReason", console)
        self.assertNotIn("PlayerPackPauseNote", console)

    def test_the_player_reads_notes_and_events_from_one(self):
        status = func(CMD, "std::string RunText(", "std::string EventText(")
        self.assertIn("PlayerRunReason(DungeonRun::PlayerPackPauseNote(why))", status)
        event = func(CMD, "std::string EventText(", "run::RunRec* FindRun(")
        self.assertIn('" step=" + std::to_string(event.step + 1)', event)
        self.assertIn("PlayerRunReason(DungeonRun::PlayerPackPauseNote(event.why),", event)
        self.assertIn('event.kind != "leave-later"', event)

    def test_the_rewritten_texts_still_read_so_at_their_source(self):
        # A source text that changes its words (or starts counting from 1) must change the player's rewrite with it.
        policy = joined(text("runtime/DungeonRunPolicy.h"))
        for piece in (
            'return "step " + std::to_string(r.unreachableMoveStep) + ": move unreachable "',
            '" left to the loot row at step " + std::to_string(later);',
            '" step=" + std::to_string(r.step) + " open="',
            '" open-step=" +',
            '"resume-step=" + std::to_string(resumeStep) +',
            '"respawned-pack-cleared step=" + std::to_string(r.step) +',
            '"pull-step-cap step=" + std::to_string(r.step) +',
            '"stand pull step " + std::to_string(r.step) + ":',
            '"the run left step " + std::to_string(r.postClearStep) + " for step " + std::to_string(r.step)',
            '" yd, after step " +\n                std::to_string(clearedStep);',
            '" for step " + std::to_string(step) + ", body "',
            '" (died as an add) for item " + std::to_string(rec.item) + " before step " + std::to_string(rec.step)',
        ):
            self.assertIn(piece, policy)
        self.assertIn('changes; restarted at step " +\n            std::to_string(check.fromStep)',
                      text("forever/src/host/run/TbRunCommands.cpp"))


if __name__ == "__main__":
    unittest.main()
