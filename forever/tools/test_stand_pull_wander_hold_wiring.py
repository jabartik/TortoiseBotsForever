#!/usr/bin/env python3
"""Wiring pins for the stand-pull wander wait (TortoiseBots.Run.StandPullWanderWaitSec, WanderHoldTick in runtime/DungeonRunPolicy.h).

The wait has one owner: WanderHoldTick is called once, from FightStep, before the stall recovery, and while it holds FightStep
returns. The owner never writes the stand-pull clocks or sets the gate and the stall recovery own (standPullMs, standPullStatic,
standPullPlainArmed, the stall clocks), so no other pull path can be reached through it. These checks read the source text.

Run: python3 -m unittest forever/tools/test_stand_pull_wander_hold_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
POLICY = ROOT / "runtime" / "DungeonRunPolicy.h"

# Fields the wait must never write: the gate's clocks and sets, and the stall recovery's clocks.
FORBIDDEN = ["standPullMs", "standPullStatic", "standPullPlainArmed", "stallIdleEnds", "stallIdleSinceMs",
             "stallFightEnds", "stallOutMs", "stallRepulled", "standPullCapMs", "standPullNoWalkAsked"]


def function_body(text: str, header: str) -> str:
    """The body of the DEFINITION whose signature starts with `header` (brace matched). A declaration (`;` before its `{`)
    with the same text is skipped."""
    for match in re.finditer(re.escape(header), text):
        open_brace = text.find("{", match.end())
        if open_brace < 0 or ";" in text[match.end():open_brace]:
            continue
        depth = 0
        for i in range(open_brace, len(text)):
            if text[i] == "{":
                depth += 1
            elif text[i] == "}":
                depth -= 1
                if depth == 0:
                    return text[open_brace:i + 1]
        raise AssertionError("unbalanced braces after " + header)
    raise AssertionError("no definition of " + header)


class StandPullWanderHoldWiring(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = POLICY.read_text(encoding="utf-8")
        cls.fight = function_body(cls.text, "inline void FightStep(Run& r, const Facts& f, const PlanStep& s,")

    def test_single_owner_definition(self):
        self.assertEqual(len(re.findall(r"inline WanderTick WanderHoldTick\(", self.text)), 1)

    def test_single_call_site_in_fightstep(self):
        calls = re.findall(r"\bWanderHoldTick\(r,", self.text)
        self.assertEqual(len(calls), 1, "WanderHoldTick must be called exactly once")
        self.assertIn("WanderHoldTick(r, f, s, dt, order)", self.fight)

    def test_call_precedes_stall_recovery_and_holding_returns(self):
        call = self.fight.index("WanderHoldTick(r, f, s, dt, order)")
        stall = self.fight.index("StalledPullRoundTick(r, f, s)")
        self.assertLess(call, stall, "the wait must run before the stall recovery")
        after_call = self.fight[call:stall]
        self.assertIn("if (wander == WanderTick::Holding)\n        return;", after_call)
        self.assertIn("FruitlessFightsTick(r, f, s)", self.fight[:call])

    def test_owner_writes_no_gate_or_stall_clock(self):
        body = function_body(self.text, "inline WanderTick WanderHoldTick(")
        for field in FORBIDDEN:
            self.assertIsNone(re.search(r"\b" + field + r"\b\s*(=[^=]|\+=|-=|\.insert|\.clear|\.erase)", body),
                              field + " must not be written by WanderHoldTick")
        # Its own state is the only Run field it writes besides the shot authorization, the idle clock and the note.
        writes = set(re.findall(r"\br\.(\w+)\s*(?:=[^=]|\+=|-=)", body))
        self.assertLessEqual(writes, {"standPullShotGuid", "stepIdleMs", "note"},
                             "unexpected Run writes in WanderHoldTick: " + str(writes))

    def test_fight_cancels_in_tick_before_the_fight_rules(self):
        # A fight's ticks never reach FightStep: Tick cancels the wait first (a spent mark only, no other write).
        start = self.text.index("TB_RUN_FN std::string Tick(Run& r, const Facts& raw,")
        cancel_at = self.text.index("WanderHoldCancelInFight(r, f);", start)
        self.assertEqual(self.text.count("WanderHoldCancelInFight(r, f);"), 1)
        self.assertLess(cancel_at, self.text.index("if (r.fighting)", start))
        cancel = function_body(self.text, "inline void WanderHoldCancelInFight(Run& r, const Facts& f)")
        self.assertIn("h.spent = true;", cancel)
        self.assertEqual(len(re.findall(r"\bWanderHoldCancelInFight\(r, f\)", self.text)), 1)

    def test_key_zero_has_an_early_return(self):
        body = function_body(self.text, "inline WanderTick WanderHoldTick(")
        self.assertIn("if (waitMs == 0)\n        return WanderTick::Off;", body)
        self.assertLess(body.index("if (waitMs == 0)"), body.index("WanderRead const read"))

    def test_gate_suffix_is_the_only_gate_edit(self):
        self.assertEqual(len(re.findall(r"WanderHoldSuffix\(r\)", self.text)), 1)
        gate = function_body(self.text, "inline const UnitFact* PatrolStandPullGate(Run& r, const Facts& f, const PlanStep& s,")
        self.assertIn('" yd shot or out of sight" + WanderHoldSuffix(r)', gate)

    def test_reset_points_clear_the_hold(self):
        for header in ["TB_RUN_FN void EndRunEarly(Run& r, const std::string& note)",
                       "inline void ResetStandPullHold(Run& r)"]:
            self.assertIn("r.wanderHold = WanderHold{};", function_body(self.text, header), header)
        lead = function_body(self.text, "inline void NoteLeadDeath(Run& r, const Facts& f)\n")
        self.assertIn("r.wanderHold = WanderHold{};", lead)

    def test_resume_keeps_the_wait_of_its_step(self):
        # Resume calls ResetStep on the same step: the wait is cumulative across it (a spent one stays spent); a new step clears it.
        reset = function_body(self.text, "TB_RUN_FN void ResetStep(Run& r)")
        self.assertIn("if (r.wanderHold.step != r.step)\n        r.wanderHold = WanderHold{};", reset)
        self.assertNotIn("wanderHold", function_body(self.text, "inline void StandPullResumeLap(Run& r)"))


if __name__ == "__main__":
    unittest.main()
