"""A rogue does not stealth on its own while the party fights, and leaves an own-accord Stealth that sits
through a party fight. The decisions' values are tested in tools/test_rogue_stealth_policy.cpp.

Run: python3 -m unittest tools/test_rogue_restealth_wiring.py
"""
import pathlib
import re
import unittest

ROGUE = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/rogue"


def body(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i)]


class RogueRestealthWiringTest(unittest.TestCase):
    def test_the_first_swing_is_not_held_in_a_party_fight(self):
        attack = (ROGUE.parent / "actions/AttackAction.cpp").read_text()
        rogue = body(attack, "bot->GetClass() == CLASS_ROGUE)", "const uint32_t nowMs")
        self.assertIn("openerFacts.inCombat = StealthOpenerInCombat(sServerFacade.IsInCombat(bot), "
                      "ai->IsGroupMemberNearInCombat());", rogue)

    def test_the_cat_follows_the_same_rule(self):
        party = "StealthOpenerInCombat(sServerFacade.IsInCombat(bot), ai->IsGroupMemberNearInCombat());"
        attack = (ROGUE.parent / "actions/AttackAction.cpp").read_text()
        cat = body(attack, "if (bot->GetClass() == CLASS_DRUID)", "bot->GetClass() == CLASS_ROGUE)")
        self.assertIn("openerFacts.inCombat = " + party, cat)
        prowl = body((ROGUE.parent / "druid/DruidTriggers.h").read_text(), "inline ProwlFacts MakeProwlFacts", "\n    }")
        self.assertIn("facts.inCombat = " + party, prowl)

    def test_the_stealth_row_reads_the_party(self):
        trigger = body((ROGUE / "RogueTriggers.h").read_text(), "class StealthTrigger", "\n    };")
        self.assertIn("!TortoiseBots::AutoStealthAllowed(sServerFacade.IsInCombat(bot), ai->IsGroupMemberNearInCombat())",
                      trigger)

    def test_the_leave_row_is_armed_in_both_engines_above_the_openers(self):
        text = (ROGUE / "RogueStrategy.cpp").read_text()
        for method in ("InitCombatTriggers", "InitNonCombatTriggers"):
            rows = body(text, "void RogueStealthStrategy::%s" % method, "\n}")
            self.assertRegex(rows, r'"stealth party fight",\s*NextAction::array\(0, '
                                   r'new NextAction\("unstealth", ACTION_HIGH\)')
        context = (ROGUE / "RogueAiObjectContext.cpp").read_text()
        self.assertIn('creators["stealth party fight"] = [](PlayerbotAI* ai) '
                      '{ return new StealthPartyFightTrigger(ai); };', context)
        trigger = body((ROGUE / "RogueTriggers.h").read_text(), "class StealthPartyFightTrigger", "\n    };")
        self.assertIn("LeaveStealthForPartyFight(", trigger)
        self.assertIn("ai->IsGroupMemberNearInCombat()", trigger)

    def test_only_an_own_accord_stealth_is_marked(self):
        action = body((ROGUE / "RogueActions.h").read_text(), "class CastStealthAction", "\n    };")
        self.assertIn('->Set(event.getOwner() ? 0 : 1);', action)


if __name__ == "__main__":
    unittest.main()
