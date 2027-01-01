"""Immolation Trap is laid in reach of a long-lived enemy without walking or breaking crowd control.

Run: python3 -m unittest tools/test_hunter_immolation_trap_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
HUNTER = ROOT / "ai/playerbot/strategy/hunter"


def between(code, start, end):
    i = code.index(start)
    return code[i:code.index(end, i)]


class HunterImmolationTrapWiring(unittest.TestCase):
    def test_lifetime_and_cc_guard(self):
        policy = (ROOT / "ai/playerbot/HunterSwitchPolicy.h").read_text()
        self.assertIn("kHunterImmolationMinLifetimeSec = 15.0f", policy)
        code = (HUNTER / "HunterActions.cpp").read_text()
        useful = between(code, "bool CastImmolationTrapOnTargetAction::isUseful", "\nbool HunterFreezeTrapStepAction")
        self.assertIn('AI_VALUE2(float, "estimated lifetime", "current target")', useful)
        self.assertIn("life >= kHunterImmolationMinLifetimeSec", useful)
        self.assertIn("!CcGuard(ai).BreakableCcNear(bot, kHunterTrapReachYd)", useful)

    def test_action_uses_the_in_place_trap_path(self):
        header = (HUNTER / "HunterActions.h").read_text()
        cls = between(header, "class CastImmolationTrapOnTargetAction", "\n    };")
        self.assertIn(": public TrapOnTargetAction", cls)
        self.assertNotIn("Execute(", cls)
        self.assertNotIn("WalksToTrapTarget(", cls)
        code = (HUNTER / "HunterActions.cpp").read_text()
        useful = between(code, "bool CastImmolationTrapOnTargetAction::isUseful", "\n}\n")
        self.assertIn("TrapOnTargetAction::isUseful()", useful)


if __name__ == "__main__":
    unittest.main()
