"""A bot answers every open loot roll (#1319).

The vote rule for a roll the bot cannot judge or use is pure
(ai/playerbot/policy/loot/LootRollPolicy.h: FallbackRollVote). These pins prove the glue:
- AutoLootRollAction::Execute sweeps the bot's live core rolls (Player::GetLootRolls) into the rolls it
  answers, and isPossible does not leave it unscheduled when only those exist;
- an unreadable roll item (GetRollItem returns no id) still gets an answer through RollOnItemInSlot
  using FallbackRollVote instead of silence;
- CalculateRollVote answers ITEM_USAGE_NONE or an unknown template with FallbackRollVote from bag room
  and the loot settings, before the recipe gate keeps its own verdict.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ROLL = (ROOT / "ai/playerbot/strategy/actions/LootRollAction.cpp").read_text()
POLICY = (ROOT / "ai/playerbot/policy/loot/LootRollPolicy.h").read_text()


def body(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class RollAnswerWiringTest(unittest.TestCase):
    def test_fallback_rule_is_pure_and_greeds_only_with_room_and_settings(self):
        self.assertIn("inline LootRollVote FallbackRollVote(", POLICY)
        fn = body(POLICY, "inline LootRollVote FallbackRollVote(", "\n    }")
        self.assertIn("bagFloorBlocks", fn)
        self.assertIn("settingsAllow", fn)
        self.assertIn("LootRollVote::Greed", fn)
        self.assertIn("LootRollVote::Pass", fn)

    def test_auto_roll_answers_live_core_rolls_missing_from_active_rolls(self):
        fn = body(ROLL, "bool AutoLootRollAction::Execute(", "\n}\n")
        self.assertIn("bot->GetLootRolls()", fn)
        self.assertIn("LootListId", fn)
        self.assertIn("RollsInGroupLoot", fn)
        self.assertLess(fn.index("bot->GetLootRolls()"), fn.index("for (auto const& roll : lootRolls)"))
        possible = body(ROLL, "bool AutoLootRollAction::isPossible(", "\n}\n")
        self.assertIn("bot->GetLootRolls()", possible)

    def test_unreadable_item_still_gets_an_answer(self):
        fn = body(ROLL, "bool RollAction::RollWithEtiquette(", "\n}\n")
        self.assertIn("if (!itemQualifier.GetId())", fn)
        check = fn[fn.index("if (!itemQualifier.GetId())"):]
        check = check[:check.index("\n    }")]
        self.assertNotIn("return false;", check)
        self.assertIn("ai::FallbackRollVote(", check)
        self.assertIn("RollOnItemInSlot(", check)
        self.assertIn("HireMayLoot(", check)

    def test_cannot_judge_or_use_vote_uses_room_and_loot_settings(self):
        fn = body(ROLL, "BotRollVote RollAction::CalculateRollVote(", "\n}\n")
        self.assertIn("bool const unjudged", fn)
        marker = fn.index("bool const unjudged")
        tail = fn[marker:]
        self.assertIn("ItemUsage::ITEM_USAGE_NONE", tail)
        self.assertIn("ai::FallbackRollVote(", tail)
        self.assertIn("BagFloor(", tail)
        self.assertIn("canLoot", tail)
        gate = "if (poolRoll && itemProto->GetClass() == ITEM_CLASS_RECIPE)"
        self.assertIn(gate, fn)
        self.assertLess(fn.index(gate), fn.index("ai::FallbackRollVote("))


if __name__ == "__main__":
    unittest.main()
