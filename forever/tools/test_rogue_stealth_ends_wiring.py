"""Check that the rogue "stealthed" strategy removes itself when the aura ends.

The "stealthed" strategy restricts actions until CheckStealthAction removes it.
The rotation cases are in test_subtlety_rogue_wiring.py.

Run: python3 -B -m unittest forever/tools/test_rogue_stealth_ends_wiring.py
Build with BUILD_TORTOISEBOTS=1 and TORTOISEBOTS_SLICE1 set to ON and OFF in separate builds.
"""

import unittest

from forever.tools.test_rogue_dagger_wiring import body
from tools.test_rogue_shank_wiring import ROGUE, read, rows, value


STRATEGY = ROGUE / "RogueStrategy.cpp"
ACTIONS = ROGUE / "RogueActions.h"
HEADER = ROGUE / "RogueStrategy.h"
CLASS = "RogueStealthedStrategy"


class RogueStealthedEnds(unittest.TestCase):
    def assert_cleanup_row(self, method, relevance):
        self.assertIn(f"void {CLASS}::{method}(", read(STRATEGY))
        found = [(action, expr) for trigger, action, expr in rows(STRATEGY, CLASS, method)
                 if trigger == "no stealth"]
        self.assertEqual(len(found), 1)
        action, expr = found[0]
        self.assertEqual(action, "check stealth")
        self.assertEqual(value(expr), value(relevance))

    def test_combat_cleanup_runs_at_emergency_priority(self):
        self.assert_cleanup_row("InitCombatTriggers", "ACTION_EMERGENCY")

    def test_non_combat_cleanup_runs_at_high_priority(self):
        self.assert_cleanup_row("InitNonCombatTriggers", "ACTION_HIGH")

    def test_the_header_declares_the_non_combat_rows(self):
        header = body(read(HEADER), "class RogueStealthedStrategy :")
        self.assertIn("void InitNonCombatTriggers(std::list<TriggerNode*>& triggers) override;", header)

    def test_the_multiplier_lets_check_stealth_through(self):
        multiplier = body(read(STRATEGY), "class RogueStealthedStrategyMultiplier")
        allowed = multiplier[:multiplier.index("return 0.0f;")]
        self.assertIn('(actionName == "check stealth")', allowed)

    def test_check_stealth_takes_stealthed_off_in_both_states_without_the_aura(self):
        check = body(read(ACTIONS), "class CheckStealthAction")
        branch = check[check.index("else if (!isStealthed && hasStealthStrategy)"):]
        branch = branch[:branch.index("return false;")]
        self.assertIn('ai->ChangeStrategy("-stealthed", BotState::BOT_STATE_COMBAT);', branch)
        self.assertIn('ai->ChangeStrategy("-stealthed", BotState::BOT_STATE_NON_COMBAT);', branch)
        useful = check[check.index("bool isUseful() override"):]
        self.assertIn("(!isStealthed && hasStealthStrategy)", useful)


if __name__ == "__main__":
    unittest.main()
