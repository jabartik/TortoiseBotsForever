#!/usr/bin/env python3
"""The rooted trigger and root pick ignore a daze.

Blessing of Freedom (1044) removes only auras whose spell mechanic is root (7) or
snare (11) on this core. The Dazed spell 1604 and its kind (12705, 13495, 13496,
15571, 51400) carry no such mechanic, so a daze is not removed by it. The shared
root check counts a root aura and any other movement slow, never a daze, and the
rooted trigger plus both remove-roots picks use it.

    python3 forever/tools/test_freedom_daze_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
TRIGGERS = ROOT / "ai/playerbot/strategy/triggers/GenericTriggers.h"
PARTY = ROOT / "ai/playerbot/strategy/values/PartyMemberToHeal.cpp"
HELPERS = ROOT / "forever/src/host/TbUnitHelpers.h"
PALADIN_DOC = ROOT / "docs/classes/paladin.md"
DAZED_IDS = ("SPELL_DAZED", "12705", "13495", "13496", "15571", "51400")


def function(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}\n", start)]


def class_text(text, name):
    start = text.index("class %s" % name)
    return text[start:text.index("\n    };", start)]


class RootedSkipsDaze(unittest.TestCase):
    def test_shared_check_skips_daze_and_keeps_roots_and_other_slows(self):
        body = function(HELPERS.read_text(encoding="utf-8"), "inline bool RootedOrSlowedCompat(Unit const* unit)")
        self.assertIn("GetAuraEffectsByType(SPELL_AURA_MOD_DECREASE_SPEED)", body)
        self.assertIn("MECHANIC_DAZE", body)
        for spell in DAZED_IDS:
            self.assertIn(spell, body)
        self.assertIn("RootedCompat(unit)", body)

    def test_rooted_trigger_uses_the_shared_check(self):
        body = class_text(TRIGGERS.read_text(encoding="utf-8"), "RootedTrigger")
        self.assertIn("RootedOrSlowedCompat(bot)", body)
        self.assertNotIn("SPELL_AURA_MOD_DECREASE_SPEED", body)

    def test_root_picks_use_the_shared_check(self):
        source = PARTY.read_text(encoding="utf-8")
        for signature in ("Unit* PartyMemberToRemoveRoots::Calculate()",
                          "Unit* TankToRemoveRoots::Calculate()"):
            body = function(source, signature)
            self.assertIn("RootedOrSlowedCompat(player)", body)
            self.assertNotIn("SPELL_AURA_MOD_DECREASE_SPEED", body)

    def test_doc_says_a_daze_is_not_rooted(self):
        self.assertIn("never a dazed one", PALADIN_DOC.read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
