"""Wiring pin for #1037: the stay walk never breaks an opening cast.

Live (Uldaman, Baelog's Chest): the loot task's 5 s Opening cast was broken by the stay walk ("return to stay position")
on the first engine tick after the cast, 6 ms before it landed, so the loot window never opened. StayWalkDueNow (the
rule both the trigger and the walk ask) reads the bot's current generic spell and hands StayWalkDue whether it has an
OPEN_LOCK effect.

Run: python3 tools/test_stay_walk_opening_cast_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


class StayWalkOpeningCastWiring(unittest.TestCase):
    def test_policy_holds_the_walk_while_opening(self):
        text = read("runtime/StayArrivalPolicy.h")
        head = text.index("inline bool StayWalkDue(")
        self.assertIn("bool openingCast = false", text[head:head + 300])
        self.assertRegex(text[head:], r"if \(openingCast\)\s*\{\s*b\.attemptOn = false;[^\n]*\s*return false;")

    def test_due_now_reads_the_current_cast_and_passes_it(self):
        text = read("ai/playerbot/strategy/actions/PositionAction.cpp")
        start = text.index("bool ai::StayWalkDueNow(")
        end = text.index("bool ReturnToStayPositionAction::isUseful()")
        body = text[start:end]
        self.assertIn("GetCurrentSpell(CURRENT_GENERIC_SPELL)", body)
        self.assertIn("SPELL_EFFECT_OPEN_LOCK", body)
        self.assertRegex(body, r"WorldTimer::getMSTime\(\),\s*openingCast\)")


if __name__ == "__main__":
    unittest.main()
