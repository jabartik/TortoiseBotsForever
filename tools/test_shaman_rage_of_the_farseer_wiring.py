"""Enhancement casts Rage of the Farseer on a boss or a strong fight.

The talent (425336: 3 min cooldown, 25 s of faster attacks) had no action. The row sits in the enhancement boost
strategy; its trigger needs the target in melee reach and a boss, an enemy player or an outnumbering fight.

Run: python3 -m unittest tools/test_shaman_rage_of_the_farseer_wiring.py
"""
import pathlib
import unittest

SHAMAN = pathlib.Path(__file__).resolve().parents[1] / "ai/playerbot/strategy/shaman"
TRIGGERS = (SHAMAN / "ShamanTriggers.h").read_text()
ACTIONS = (SHAMAN / "ShamanActions.h").read_text()
CONTEXT = (SHAMAN / "ShamanAiObjectContext.cpp").read_text()
ENHANCEMENT = (SHAMAN / "EnhancementShamanStrategy.cpp").read_text()


class RageOfTheFarseerWiring(unittest.TestCase):
    def test_boost_row(self):
        start = ENHANCEMENT.index("void EnhancementShamanBoostStrategy::InitCombatTriggers")
        body = ENHANCEMENT[start:ENHANCEMENT.index("\n}\n", start)]
        self.assertRegex(body, r'"rage of the farseer",\s*NextAction::array\(0, '
                               r'new NextAction\("rage of the farseer", ACTION_HIGH \+ 1\)')

    def test_action_and_registrations(self):
        self.assertIn('CastBuffSpellAction(ai, "rage of the farseer")', ACTIONS)
        self.assertIn('creators["rage of the farseer"] = [](PlayerbotAI* ai) { return new RageOfTheFarseerTrigger(ai); };',
                      CONTEXT)
        self.assertIn('creators["rage of the farseer"] = [](PlayerbotAI* ai) { return new CastRageOfTheFarseerAction(ai); };',
                      CONTEXT)

    def test_trigger_waits_for_a_fight_worth_it(self):
        start = TRIGGERS.index("class RageOfTheFarseerTrigger")
        body = TRIGGERS[start:TRIGGERS.index("\n    };", start)]
        for needed in ("BuffTrigger::IsActive()", "IsWithinMeleeRange", "ai::BoostReady(", "IsEncounterInProgress()",
                       "isWorldBoss()", 'AI_VALUE(uint8, "balance")', "ShamanRageOfTheFarseerFight("):
            self.assertIn(needed, body)
        # the core strips the dungeon-boss flag from creature templates, so it is true for nobody
        self.assertNotIn("->IsDungeonBoss()", body)


if __name__ == "__main__":
    unittest.main()
