"""Immolation Trap is placed on a long-lived enemy when the short walk is worth it and no CC is in its reach.

The pure rule is HunterImmolationTrapAllowed in HunterSwitchPolicy.h: target lifetime at least 15 seconds,
walk at most 2 seconds, and no crowd-controlled enemy inside the trap's reach. The hunter may walk to the target
only while the rule allows it, never into a crowd-controlled target.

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
    def test_pure_rule(self):
        policy = (ROOT / "ai/playerbot/HunterSwitchPolicy.h").read_text()
        rule = between(policy, "HunterImmolationTrapAllowed(", "\n    }")
        for needle in ("kHunterImmolationMinLifetimeSec = 15.0f", "kHunterImmolationMaxWalkSec = 2.0f",
                       "lifetimeSec >= kHunterImmolationMinLifetimeSec",
                       "walkSec <= kHunterImmolationMaxWalkSec", "!ccInReach"):
            self.assertIn(needle, rule if needle.startswith("lifetime") or needle.startswith("walk") else policy)

    def test_action_uses_lifetime_walk_and_cc_guard(self):
        header = (HUNTER / "HunterActions.h").read_text()
        cls = between(header, "class CastImmolationTrapOnTargetAction", "\n    };")
        self.assertIn("static bool Wanted(", cls)
        self.assertIn("bool Execute(Event& event) override", cls)
        code = (HUNTER / "HunterActions.cpp").read_text()
        wanted = between(code, "bool CastImmolationTrapOnTargetAction::Wanted", "\n}\n")
        for needle in ('GetValue<float>("estimated lifetime", "current target")', "GetSpeed(MOVE_RUN)",
                       "BreakableCcNear(", "HunterImmolationTrapAllowed("):
            self.assertIn(needle, wanted)
        useful = between(code, "bool CastImmolationTrapOnTargetAction::isUseful", "\n}\n")
        self.assertIn("Wanted(", useful)

    def test_short_walk_then_cast(self):
        code = (HUNTER / "HunterActions.cpp").read_text()
        execute = between(code, "bool CastImmolationTrapOnTargetAction::Execute", "\n}\n")
        self.assertIn("Catches(bot, target)", execute)
        self.assertIn("MoveNear(", execute)
        self.assertIn("CastSpellAction::Execute(event)", execute)


if __name__ == "__main__":
    unittest.main()
