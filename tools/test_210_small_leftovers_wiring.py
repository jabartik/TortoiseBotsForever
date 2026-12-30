"""Wiring pins: three leftovers of the class reviews (#210).

Run: python3 -m unittest tools/test_210_small_leftovers_wiring.py
"""
import re
import unittest
from pathlib import Path

STRATEGY = Path(__file__).resolve().parent.parent / "ai/playerbot/strategy"


def read(rel):
    return (STRATEGY / rel).read_text(encoding="utf-8")


class SmallLeftovers(unittest.TestCase):
    def test_an_ordered_curse_spreads_to_an_enemy_at_the_debuff_cap(self):
        triggers = read("warlock/WarlockTriggers.h")
        start = triggers.index("class WarlockCurseOnAttackerTrigger : public DebuffOnAttackerTrigger")
        self.assertIn("bool IgnoresDebuffCap() override { return CurseOrderReplacesOwnCurse(ai, spell, GetTarget()); }",
                      triggers[start:triggers.index("};", start)])
        for curse in ("Agony", "Doom", "TheElements", "Recklessness", "Weakness", "Tongues"):
            self.assertRegex(triggers, r"class CurseOf%sOnAttackerTrigger : public WarlockCurseOnAttackerTrigger\b" % curse)

    def test_an_area_spell_ignores_a_controlled_fighter_on_another_floor(self):
        source = read("values/TargetValue.cpp")
        start = source.index("bool CcGuard::ProtectedEnemyNearImpl(")
        attackers = source[start:source.index("Group* const group = bot->GetGroup();", start)]
        self.assertIn("(spell && !CcMarkInAreaCylinder(true, radius, heightOf(unit)))", attackers)

    def test_no_hamstring_on_a_runner_the_howl_already_slows(self):
        actions = read("warrior/WarriorActions.h")
        howl = actions[actions.index("class CastPiercingHowlAction"):]
        howl = howl[:howl.index("class CastTauntAction")]
        self.assertIn("bool isAlternativeAllowed() override { return HowlFallbackAllowed(InRaid()) && !RunnerDazed(); }",
                      howl)
        self.assertTrue(re.search(r'bool RunnerDazed\(\)[^}]*HasAura\("piercing howl", snare, false, true\)', howl, re.S))


if __name__ == "__main__":
    unittest.main()
