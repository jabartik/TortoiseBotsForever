#!/usr/bin/env python3
"""Wiring pins for #1314: the pool reset leaves out a bot a player is playing with.

Proven by reading the sources (the reset needs the core and two databases):
(1) a reset target in a party with a real player, or with a real master, is left out: the planning pass does not make it
    a target, the drain does not log it out, and the deletion step checks again directly before the delete;
(2) the left-out bots are logged and are not counted as a failed deletion by the verification;
(3) only the startup reset leaves bots out (a purge and the pair repair keep their own rules).

Run: python3 -m unittest forever/tools/test_1314_pool_reset_leave_out_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def body(text, signature):
    i = text.index(signature)
    depth = 0
    for k in range(text.index("{", i), len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[i:k + 1]
    raise AssertionError(signature)


RESET = (ROOT / "forever/src/host/pool/TbPoolReset.cpp").read_text(encoding="utf-8")
POLICY = (ROOT / "ai/playerbot/policy/world/PoolResetSafetyPolicy.h").read_text(encoding="utf-8")


class ResetLeavesOutPlayerBots(unittest.TestCase):
    def test_the_decision_has_a_leave_out_answer(self):
        self.assertIn("LeaveOut", POLICY)

    def test_the_plan_does_not_target_a_left_out_bot(self):
        self.assertIn("LeaveOutReason(", RESET)
        plan = body(RESET, "void PlanAtStartup(")
        self.assertIn("LeaveOutReason(", plan)

    def test_the_drain_does_not_log_a_left_out_bot_out(self):
        drain = body(RESET, "bool Drain(State& s")
        self.assertIn("LeaveOutReason(", drain)
        self.assertLess(drain.index("LeaveOutReason("), drain.index("Logout("))

    def test_the_delete_step_asks_again_right_before_the_delete(self):
        step = body(RESET, "Step DeleteOne(")
        self.assertIn("groupedWithRealPlayer", step)
        self.assertIn("hasRealMaster", step)
        self.assertIn("PoolResetTargetAction::LeaveOut", step)
        self.assertLess(step.index("PoolResetTargetAction::LeaveOut"), step.index("Player::DeleteFromDB("))

    def test_the_left_out_are_logged_and_not_verified_as_deleted(self):
        self.assertIn("left out of tonight's reset", RESET)
        update = body(RESET, "void Update(std::uint32_t diff)")
        verifying = update[update.index("case Phase::Verifying:"):]
        self.assertIn("leftOut", verifying[:verifying.index("case Phase::Rebuilding:")])

    def test_only_the_startup_reset_leaves_bots_out(self):
        self.assertIn("State::Mode::StartupReset", RESET[RESET.index("LeaveOutReason("):])


if __name__ == "__main__":
    unittest.main()
