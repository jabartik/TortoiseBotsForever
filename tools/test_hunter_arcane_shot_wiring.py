"""Both Arcane Shot paths use the Survival or ordinary mana floor.

Run: python3 -m unittest tools/test_hunter_arcane_shot_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
TRIGGERS = (ROOT / "ai/playerbot/strategy/hunter/HunterTriggers.h").read_text()
ACTIONS = (ROOT / "ai/playerbot/strategy/hunter/HunterActions.h").read_text()
POLICY = (ROOT / "ai/playerbot/policy/class/HunterArcaneShotPolicy.h").read_text()


def arcane_trigger():
    start = TRIGGERS.index("class ArcaneShotTrigger")
    return TRIGGERS[start:TRIGGERS.index("\n    };", start)]


def arcane_action():
    start = ACTIONS.index("CastArcaneShotAction")
    return ACTIONS[start:ACTIONS.index("END_SPELL_ACTION()", start)]


class HunterArcaneShotWiring(unittest.TestCase):
    def test_knowing_aimed_shot_does_not_switch_the_row_off(self):
        self.assertNotRegex(arcane_trigger(), r"HasSpell\(19434\)\)\s*return false")

    def test_survival_and_ordinary_mana_floors(self):
        self.assertRegex(POLICY, r"if \(survival\)\s+return manaPercent >= lowManaPct;")
        self.assertRegex(POLICY, r"moving \? manaPercent >= 40 : manaPercent > 80")

    def test_trigger_and_fallback_supply_the_spec_and_movement(self):
        for body in (arcane_trigger(), arcane_action()):
            self.assertIn("ai->GetTalentSpec() == PlayerTalentSpec::TALENT_SPEC_HUNTER_SURVIVAL", body)
            self.assertIn("!bot->IsStopped() || sServerFacade.isMoving(bot)", body)
            self.assertIn("sPlayerbotAIConfig.lowMana", body)
            self.assertIn("HunterArcaneShotManaAllows(bot->HasSpell(19434)", body)
        self.assertIn('ai->CanCastSpell("arcane shot", target', arcane_trigger())


if __name__ == "__main__":
    unittest.main()
