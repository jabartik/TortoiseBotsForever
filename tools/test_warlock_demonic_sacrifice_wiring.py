"""Affliction warlock Demonic Sacrifice wiring.

With Demonic Sacrifice learned and no pet talent that needs the demon, an Affliction
warlock summons the imp out of combat, sacrifices it for the shadow bonus, and does
not summon a new demon while the buff runs. A player's pet order wins.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
WARLOCK = ROOT / "ai/playerbot/strategy/warlock"
POLICY = ROOT / "runtime/policy/pet/WarlockPetPolicy.h"


def body(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class WarlockDemonicSacrificeWiringTest(unittest.TestCase):
    def test_affliction_runs_the_imp_sacrifice_out_of_combat(self):
        text = (WARLOCK / "AfflictionWarlockStrategy.cpp").read_text()
        rows = body(text, "void AfflictionWarlockStrategy::InitNonCombatTriggers(", "\nvoid ")
        self.assertIn('"demonic sacrifice"', rows)
        self.assertIn('NextAction("demonic sacrifice imp", ACTION_HIGH)', rows)

    def test_the_sacrifice_action_summons_the_imp_first(self):
        text = (WARLOCK / "WarlockStrategy.cpp").read_text()
        self.assertIn('creators["demonic sacrifice imp"] = &demonic_sacrifice_imp;', text)
        self.assertIn('ACTION_NODE_P(demonic_sacrifice_imp, "demonic sacrifice", "summon imp");', text)

    def test_the_policy_keeps_the_buff_and_player_order_rules(self):
        policy = POLICY.read_text()
        self.assertIn("WarlockSummonBlockedBySacrifice(bool buffActive, bool playerPetOrdered)", policy)
        self.assertIn("return buffActive && !playerPetOrdered;", policy)

    def test_the_trigger_needs_the_talent_no_pet_talent_no_order_and_no_buff(self):
        triggers = (WARLOCK / "WarlockTriggers.cpp").read_text()
        self.assertIn("bool ai::PlayerOrderedPet(PlayerbotAI* ai)", triggers)
        self.assertIn("OrderedPetWord(ai).empty()", triggers)
        for manual in ("pet imp", "pet voidwalker", "pet succubus", "pet felhunter"):
            self.assertIn(manual, body(triggers, "bool ai::PlayerOrderedPet(", "\n}\n"))
        self.assertIn("bool HasPetTalentNeedingDemon(PlayerbotAI* ai)", triggers)
        self.assertIn("HasSpell(19028)", body(triggers, "bool HasPetTalentNeedingDemon(", "\n}\n"))
        trigger = body(triggers, "bool DemonicSacrificeTrigger::IsActive()", "\n}\n")
        for part in ("ai->HasSpell(18788)", "HasPetTalentNeedingDemon(ai)", "PlayerOrderedPet(ai)"):
            self.assertIn(part, trigger)
        for aura in ("18789", "18790", "18791", "18792"):
            self.assertIn(aura, trigger)
        self.assertIn("bool PlayerOrderedPet(PlayerbotAI* ai);", (WARLOCK / "WarlockTriggers.h").read_text())

    def test_automatic_summons_wait_while_the_sacrifice_buff_runs(self):
        actions = (WARLOCK / "WarlockActions.h").read_text()
        self.assertIn("WarlockSummonBlockedBySacrifice(PlayerbotAI* ai)", actions)
        self.assertIn("TortoiseBots::WarlockSummonBlockedBySacrifice(buffActive, PlayerOrderedPet(ai))", actions)
        for cls in ("CastSummonImpAction", "CastSummonSuccubusAction", "CastSummonFelhunterAction",
                    "CastSummonVoidwalkerAction"):
            block = body(actions, "class " + cls + " :", "\n    };")
            self.assertIn("WarlockSummonBlockedBySacrifice(ai)", block, cls)


if __name__ == "__main__":
    unittest.main()
