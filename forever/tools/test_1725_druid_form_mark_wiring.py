#!/usr/bin/env python3
"""TortoiseBots #1725: a druid in a combat form casts no Mark of the Wild on the party in combat.

The combat row's cast has "caster form" as its prerequisite, so it shifted the druid out, and the form row
shifted it straight back: bear, cat, moonkin or tree shifting in and out instead of fighting. The form check
stands before the base trigger, so the rest of the party scan is not even asked.

    python3 forever/tools/test_1725_druid_form_mark_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
TRIGGERS = (ROOT / "ai/playerbot/strategy/druid/DruidTriggers.h").read_text(encoding="utf-8")


class DruidFormMarkWiring(unittest.TestCase):
    def test_the_party_mark_stands_down_in_a_form_in_combat(self):
        start = TRIGGERS.index("class MarkOfTheWildOnPartyTrigger")
        body = TRIGGERS[start:TRIGGERS.index("\n    };", start)]
        self.assertIn("bot->IsInCombat()", body)
        for form in ("bear form", "dire bear form", "cat form", "moonkin form", "tree of life form"):
            self.assertIn('"%s"' % form, body)
        self.assertLess(body.index("bot->IsInCombat()"), body.index("BuffOnPartyTrigger::IsActive()"))


if __name__ == "__main__":
    unittest.main()
