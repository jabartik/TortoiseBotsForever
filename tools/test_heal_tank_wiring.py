"""Healer and tank rows: the host glue around the rules in runtime/policy/class (their values are in the policy tests).

Run: python3 -m unittest tools/test_heal_tank_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
STRATEGY = ROOT / "ai/playerbot/strategy"


def source(path):
    return (STRATEGY / path).read_text()


def block(text, marker):
    """The brace block that follows `marker`."""
    start = text.index("{", text.index(marker))
    end, depth = start + 1, 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


class SwiftJudgementSecondTauntTest(unittest.TestCase):
    def test_rows_follow_the_fury_judgement(self):
        rows = block(source("paladin/ProtectionPaladinStrategy.cpp"),
                     "void ProtectionPaladinStrategy::InitCombatTriggers")
        self.assertRegex(rows, r'"lose aggro",\s*NextAction::array\(0, '
                               r'new NextAction\("fury judgement", ACTION_INTERRUPT \+ 1\), '
                               r'new NextAction\("fury swift judgement", ACTION_INTERRUPT\), ')
        self.assertRegex(rows, r'"party member attacked",\s*NextAction::array\(0, '
                               r'new NextAction\("fury judgement on attacker", ACTION_INTERRUPT \+ 1\),\s*'
                               r'new NextAction\("fury swift judgement on attacker", ACTION_INTERRUPT\), ')

    def test_actions_are_registered(self):
        context = source("paladin/PaladinAiObjectContext.cpp")
        self.assertRegex(context, r'creators\["fury swift judgement"\][^\n]*new CastFurySwiftJudgementAction\(ai\)')
        self.assertRegex(context, r'creators\["fury swift judgement on attacker"\][^\n]*'
                                  r'new CastFurySwiftJudgementOnAttackerAction\(ai\)')

    def test_action_asks_the_rule_and_the_taunt_gates(self):
        body = block(source("paladin/PaladinActions.cpp"), "bool CastFurySwiftJudgementAction::isUseful()")
        for call in ("OffersSwiftTaunt(", "HasCooldown(judgementId)", "SPELL_AURA_MOD_TAUNT",
                     "TauntRefusedByGate(", "TauntTargetHeldByOtherTank(", "CastSpellAction::isUseful()"):
            self.assertIn(call, body)

    def test_the_damage_row_does_not_spend_the_second_taunt(self):
        body = block(source("paladin/PaladinTriggers.cpp"), "bool SwiftJudgementTrigger::IsActive()")
        self.assertNotIn('"seal of fury"', body)


if __name__ == "__main__":
    unittest.main()
