#!/usr/bin/env python3
"""Fortitude first (class test priest-holy-fort-ooc), and Mark of the Wild before Thorns, pinned on the real rows.

The priest's out-of-combat Fortitude, Shadow Protection and Divine Spirit rows rank alike, so Shadow Protection took
the mana and Fortitude landed a drink later. A non-combat multiplier holds the other buffs (HoldBuffForFortitude in
ai/playerbot/GroupBuffPolicy.h). The druid's "thorns on tank" row ranked above Mark of the Wild.

    python3 forever/tools/test_fortitude_first_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
STRATEGY = ROOT / "ai/playerbot/strategy"


def read(path):
    return (STRATEGY / path).read_text(encoding="utf-8")


def function(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}\n", start)]


class FortitudeFirst(unittest.TestCase):
    def test_every_priest_has_the_multiplier_out_of_combat_only(self):
        strategy = read("priest/PriestStrategy.cpp")
        non_combat = function(strategy, "void PriestStrategy::InitNonCombatMultipliers(")
        self.assertIn("new PriestFortitudeFirstMultiplier(ai)", non_combat)
        self.assertNotIn("PriestFortitudeFirstMultiplier",
                         function(strategy, "void PriestStrategy::InitCombatMultipliers("))

    def test_the_multiplier_asks_the_rule_about_the_real_fortitude(self):
        body = function(read("priest/PriestMultipliers.cpp"), "float PriestFortitudeFirstMultiplier::GetValue(")
        self.assertIn("BuffFollowsFortitude(action->getName())", body)
        self.assertIn('"party member without aura", "power word: fortitude-0"', body)
        # A member out of reach or sight holds nothing back.
        self.assertIn('ai->GetRange("heal")', body)
        self.assertIn("sServerFacade.IsWithinLOSInMap(bot, member)", body)
        # "Can cast now" is the Fortitude action's own verdict (mana floor, claim, retry), single or group.
        self.assertIn('castable("power word: fortitude")', body)
        self.assertIn('castable("power word: fortitude on party")', body)
        self.assertIn('castable("prayer of fortitude on party")', body)
        self.assertIn("HoldBuffForFortitude(bot->IsInCombat(), selfLacks || memberLacks, canCast", body)
        self.assertIn("HealerRestStartManaPct", body)


class MarkBeforeThorns(unittest.TestCase):
    def rank(self, rows, name):
        match = re.search(r'NextAction\("%s", ACTION_NORMAL \+ ([0-9.]+)f?\)' % re.escape(name), rows)
        self.assertIsNotNone(match, name)
        return float(match.group(1))

    def test_every_mark_row_ranks_above_every_thorns_row(self):
        rows = function(read("druid/DruidStrategy.cpp"), "void DruidBuffStrategy::InitNonCombatTriggers(")
        thorns = max(self.rank(rows, name) for name in ("thorns on tank", "thorns on party", "thorns"))
        for name in ("mark of the wild on party", "mark of the wild"):
            self.assertGreater(self.rank(rows, name), thorns, name)
        self.assertGreater(self.rank(rows, "gift of the wild on party"), self.rank(rows, "mark of the wild on party"))
        self.assertGreater(self.rank(rows, "thorns on tank"), self.rank(rows, "thorns on party"))


if __name__ == "__main__":
    unittest.main()
