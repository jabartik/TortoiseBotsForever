#!/usr/bin/env python3
"""Wiring pins: a paused run watches for the player it waits for and goes on when he is back.

The rule itself is tested in tools/test_dungeon_run_policy.cpp (TestPlayerHoldPauseResumesByItself).

Run: python3 -m unittest forever/tools/test_player_back_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
RUN = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
POLICY = (ROOT / "runtime/DungeonRunPolicy.h").read_text()


def func(source, signature, end_signature):
    begin = source.index(signature)
    return source[begin:source.index(end_signature, begin)]


class PlayerBack(unittest.TestCase):
    def test_the_paused_tick_reads_the_player_and_says_going_on(self):
        paused = func(RUN, "// ---- paused: only the pauses that end by themselves are watched ----", "// ---- running ----")
        self.assertIn("run.playerHoldPaused", paused)
        self.assertIn("ReadPlayersBack(rec, lead, back)", paused)
        self.assertIn("DungeonRun::PlayerHoldBackWhilePaused(run, back, dt)", paused)
        self.assertIn("playerwait::Told::Back", paused)
        self.assertIn("playerwait::BackLine()", paused)

    def test_the_read_takes_floor_fight_and_unread_members(self):
        body = func(RUN, "bool ReadPlayersBack(RunRec const& rec, Player* lead, DungeonRun::Facts& f)", "\n}\n")
        for piece in ("f.leadZ = lead->GetPositionZ();", "f.anyInCombat = PartyInCombat(rec);", "++f.unreadMemberSlots;",
                      "p.z = member->GetPositionZ();", "p.online = false;", "h3::IsHostBot(member)"):
            self.assertIn(piece, body)

    def test_the_pause_line_of_a_self_ending_hold_asks_for_nothing(self):
        self.assertRegex(func(RUN, "playerwait::PauseLine(", ");\n"),
                         r"\|\|\s+run\.playerHoldPaused\s*\|\|\s*run\.doorPaused\)$")

    def test_a_read_party_with_no_player_can_resume(self):
        self.assertEqual(RUN.count("bool ReadPlayersBack("), 1)
        body = func(RUN, "bool ReadPlayersBack(", "\n}\n")
        self.assertRegex(body, r"if \(!group\)\s+return false;")
        self.assertTrue(body.endswith("return true;"))
        self.assertRegex(RUN, r"ReadPlayersBack\(rec, lead, back\)\s*&&\s*DungeonRun::PlayerHoldBackWhilePaused")
        policy = func(POLICY, "TB_RUN_FN bool PlayerHoldBackWhilePaused(", "\n}\n")
        self.assertIn("!f.anyInCombat && f.unreadMemberSlots == 0", policy)
        self.assertNotIn("!f.players.empty()", policy)

    def test_only_a_hold_with_no_dead_player_ends_by_itself(self):
        wait = func(POLICY, "inline bool RegroupPlayerWait(Run& r, const Facts& f, std::uint32_t dt)", "const PlayerFact* farthest")
        self.assertIn("false);", wait)

    def test_his_own_pause_holds_a_run_that_waits_for_him(self):
        pause = func(RUN, "StateOutcome PauseRun(RunRec& rec, uint32 nowMs)\n{", "StateOutcome ResumeRun(")
        branch = pause[:pause.index('out.code = "not-running";')]
        self.assertIn("rec.run.state == State::Paused && (rec.run.playerHoldPaused || rec.run.doorPaused)", branch)
        self.assertIn('DungeonRun::PausePlayer(rec.run, "paused by .tb run pause");', branch)
        self.assertNotIn("PauseWith(", branch)     # Observe clears the code at a state change only: it would label the next pause


if __name__ == "__main__":
    unittest.main()
