"""Check that self-heals recheck their target's health before casting."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ACTIONS = (ROOT / "ai/playerbot/strategy/actions/GenericSpellActions.cpp").read_text()


class HealFullTargetWiringTest(unittest.TestCase):
    def test_self_heal_checks_current_health_before_the_aura_gate(self):
        heal = ACTIONS.split("bool CastHealingSpellAction::isUseful()", 1)
        self.assertEqual(len(heal), 2)
        body = heal[1].split("\n}", 1)[0]
        self.assertRegex(
            body,
            r"Unit\* const target = GetTarget\(\);\s+"
            r"return target && \(target != bot \|\| target->GetHealth\(\) < target->GetMaxHealth\(\)\) &&\s+"
            r"CastAuraSpellAction::isUseful\(\);",
        )

    def test_area_heals_check_their_own_target(self):
        area = ACTIONS.split("bool CastAoeHealSpellAction::isUseful()", 1)[1].split("\n}", 1)[0]
        self.assertIn("return CastSpellAction::isUseful();", area)


if __name__ == "__main__":
    unittest.main()
