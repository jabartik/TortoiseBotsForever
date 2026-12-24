"""Arms Slam: its row fires on the castable spell, below Mortal Strike, only when the bot stands,
the target is above Execute's range and Mortal Strike is not delayed (WarriorRageGatePolicy.h).

Run: python3 -m unittest tools/test_warrior_arms_slam_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
WARRIOR = ROOT / "ai/playerbot/strategy/warrior"


def function_body(text, signature):
    i = text.index(signature)
    return text[i:text.index("\n}", i)]


class ArmsSlamWiringTest(unittest.TestCase):
    def test_row_sits_below_mortal_strike(self):
        body = function_body((WARRIOR / "ArmsWarriorStrategy.cpp").read_text(),
                             "void ArmsWarriorStrategy::InitCombatTriggers")
        self.assertNotIn('"instant slam"', body)
        self.assertIn('new NextAction("slam", ACTION_NORMAL + 2.5f)', body)
        self.assertIn('new NextAction("mortal strike", ACTION_NORMAL + 3)', body)

    def test_trigger_gates_before_the_cast_check(self):
        body = function_body((WARRIOR / "WarriorTriggers.cpp").read_text(), "bool SlamTrigger::IsActive")
        for needle in ("MOVEMENTFLAG_MASK_MOVING", "movespline->Finalized()", '"health", "current target"',
                       "ModSpellCastTime", "GetRemainingCooldown", '"rage", "self target"', "ShouldSlam("):
            self.assertIn(needle, body)
        # The cast check stops a free bot that is still walking, so it must not run before the movement gate.
        self.assertLess(body.index("ShouldSlam("), body.index("SpellCanBeCastedTrigger::IsActive()"))


if __name__ == "__main__":
    unittest.main()
