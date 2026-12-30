"""Wiring pin for the quest scope rule (#1073).

Pickup and travel must agree on which quests bots may work: Expansion 0, Expansion -2 minus the deny list, or a
Forever custom re-ID (91xxx / 99xxx), and a quest needs both a spawned giver and a spawned ender. The pickup gate
calls the shared policy with the quest's title; both travel files call the pickup eligibility (cached spawn sets,
build time only) for their giver/taker rows instead of deciding by expansion themselves.

Run: python3 -m unittest forever/tools/test_quest_scope_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent

TRAVEL_FILES = ("forever/src/host/TbTravelHelpers.cpp", "forever/src/host/travel/TbTravelCore.cpp")


class QuestScopeWiring(unittest.TestCase):
    def test_travel_files_no_longer_compare_expansion_directly(self):
        for rel in TRAVEL_FILES:
            text = (ROOT / rel).read_text()
            self.assertNotIn("GetExpansion() != 0", text, rel)

    def test_travel_giver_rows_use_the_pickup_eligibility(self):
        # One gated row build per file: a spawned starter with no spawned ender never becomes a travel destination,
        # exactly as pickup refuses it, while turn-in rows keep the scope rule (item-started quests keep their NPC).
        for rel in TRAVEL_FILES:
            text = (ROOT / rel).read_text()
            self.assertEqual(
                text.count("ai::QuestRelationRowInTravelScope(giver, inScope, pickupEligible)"), 1, rel
            )
            self.assertIn(
                "bool const pickupEligible = giver && tbhost::quest::IsVanillaEligible(quest);", text, rel
            )
            self.assertIn("#include \"host/TbQuestHelpers.h\"", text, rel)

    def test_travel_objective_rows_use_the_shared_scope_helper(self):
        for rel in TRAVEL_FILES:
            text = (ROOT / rel).read_text()
            self.assertIn("QuestInBotScope", text, rel)

    def test_travel_objective_rows_use_the_spawn_gate(self):
        helpers = (ROOT / "forever/src/host/TbQuestHelpers.h").read_text()
        self.assertIn(
            "return entry > 0 ? sets.spawnedCreatures.count(uint32(entry)) != 0 : sets.spawnedGOs.count(uint32(-entry)) != 0;",
            helpers,
        )
        for rel in TRAVEL_FILES:
            text = (ROOT / rel).read_text()
            self.assertIn("tbhost::quest::HasSpawnedEntry(entry)", text, rel)

    def test_pickup_gate_passes_the_quest_title(self):
        text = (ROOT / "forever/src/host/TbQuestHelpers.h").read_text()
        self.assertIn(
            "IsVanillaOrCustomQuest(questId, quest->GetExpansion(), hasGiver, hasEnder, quest->GetLogTitle())",
            text,
        )

    def test_policy_exposes_the_shared_scope_helper(self):
        text = (ROOT / "ai/playerbot/policy/quest/QuestFilterPolicy.h").read_text()
        self.assertIn("bool QuestInBotScope(", text)
        self.assertIn("bool QuestRelationRowInTravelScope(", text)
        self.assertIn("bool IsDeniedForeverQuest(", text)


if __name__ == "__main__":
    unittest.main()
