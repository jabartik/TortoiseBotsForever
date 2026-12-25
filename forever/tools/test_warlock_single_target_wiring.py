#!/usr/bin/env python3
"""Single-target Warlock rotation wiring, without a running core."""

from pathlib import Path
import unittest

WARLOCK = Path(__file__).resolve().parents[2] / "ai/playerbot/strategy/warlock"


def body(file, signature):
    source = (WARLOCK / file).read_text(encoding="utf-8")
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class WarlockSingleTarget(unittest.TestCase):
    def test_affliction_only_uses_the_medium_health_row_when_tanking(self):
        rotation = body("AfflictionWarlockStrategy.cpp", "void AfflictionWarlockStrategy::InitCombatTriggers(")
        self.assertEqual(rotation.count('"medium health"'), 1)
        self.assertRegex(rotation, r'if \(PlayerbotAI::IsTank\(ai->GetBot\(\)\)\)\s+'
                                   r'triggers.push_back\(new TriggerNode\(\s*"medium health",')
        self.assertRegex(rotation, r'"low health",\s+NextAction::array\(0, new NextAction\("drain life", ACTION_HIGH\)')

    def test_destruction_keeps_agony_when_elements_is_known(self):
        curses = body("DestructionWarlockStrategy.cpp", "void DestructionWarlockCursesStrategy::InitCombatTriggers(")
        after_fallback = curses[curses.index("return;"):]
        self.assertRegex(after_fallback, r'if \(!PlayerbotAI::IsTank\(ai->GetBot\(\)\)\)\s+'
                                         r'triggers.push_back\(new TriggerNode\(\s*"no curse",\s+'
                                         r'NextAction::array\(0, new NextAction\("curse of agony",')
        gate = body("WarlockTriggers.cpp", "bool NoCurseTrigger::IsActive()")
        self.assertIn("ShouldNoCurseTriggerFire(OrderedCurseFor(ai))", gate)
        self.assertIn('!HasMyCurseInSlot(ai, target, "curse of agony")', gate)

    def test_demonology_drains_for_life_tap_after_dot_upkeep(self):
        rotation = body("DemonologyWarlockStrategy.cpp", "void DemonologyWarlockStrategy::InitCombatTriggers(")
        self.assertRegex(rotation, r'if \(!PlayerbotAI::IsTank\(ai->GetBot\(\)\)\)\s+'
                                   r'triggers.push_back\(new TriggerNode\(\s*"drain life for tap",\s+NextAction::array\(0, '
                                   r'new NextAction\("drain life", ACTION_NORMAL - 1\)')
        context = (WARLOCK / "WarlockAiObjectContext.cpp").read_text(encoding="utf-8")
        self.assertIn('creators["drain life for tap"] = [](PlayerbotAI* ai) { return new DrainLifeForTapTrigger(ai); }',
                      context)
        trigger = body("WarlockTriggers.cpp", "bool DrainLifeForTapTrigger::IsActive()")
        self.assertIn('AI_VALUE2(uint8, "mana", "self target") >= 25', trigger)
        self.assertIn('AI_VALUE2(uint8, "health", "self target") > sPlayerbotAIConfig.lowHealth', trigger)
        self.assertIn('ai->HasSpell("life tap")', trigger)
        self.assertIn('target->GetHealthPct() > 15', trigger)
        self.assertIn('ai->CanCastSpell("drain life", target, 0, nullptr, true)', trigger)


if __name__ == "__main__":
    unittest.main()
