#!/usr/bin/env python3
"""A herb with a quest item in its loot stays a herb for a bot that does not need the item (ForeverCore 0.1.44).

Since 0.1.44 GameObject::ActivateToQuest answers true to every player for a herb or ore node (IsGatheringChest), so it
no longer tells whether this bot needs something from the node. Peacebloom and Silverleaf hold the quest item Root
Sample: asked that way, both herb sites took them for quest objects for every bot, and the loot queue refused them with
`no-quest-items`, so herbalists stopped gathering them. Both sites must ask LootObject::NeedsQuestFromNode instead,
which reads the bot's own quests and the node's quest loot.

Run:
  python3 -m unittest tools/test_gathering_quest_node_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(rel):
    return (ROOT / rel).read_text()


def between(text, start, end):
    begin = text.index(start)
    return text[begin:text.index(end, begin)]


class GatheringQuestNode(unittest.TestCase):
    def test_the_loot_queue_asks_what_this_bot_needs(self):
        herb = between(read("ai/playerbot/LootObjectStack.cpp"),
                       "// herb-like quest objects", "//Ignore objects that are currently in use.")
        self.assertIn("if (NeedsQuestFromNode(bot, go))", herb)
        self.assertNotIn("ActivateToQuest", herb,
                         "true for every herb since 0.1.44: the bot would refuse the node as `no-quest-items`")

    def test_the_open_path_asks_what_this_bot_needs(self):
        herb = between(read("ai/playerbot/strategy/actions/LootAction.cpp"),
                       "// herb-like quest objects", "if (!isForQuest)")
        self.assertIn("LootObject::NeedsQuestFromNode(bot, go)", herb)
        self.assertNotIn("ActivateToQuest", herb, "true for every herb since 0.1.44: no Herb Gathering cast")

    def test_the_need_is_the_bot_s_own(self):
        need = between(read("ai/playerbot/LootObjectStack.cpp"),
                       "bool LootObject::NeedsQuestFromNode(", "\n}\n")
        self.assertIn("go->getLootState() == GO_NOT_READY", need)
        self.assertIn("bot->HasQuestForGO(go->GetEntry())", need)
        self.assertIn("bot->GetQuestStatus(info->chest.questID) == QUEST_STATUS_INCOMPLETE", need)
        for loot in ("chestLoot", "chestPersonalLoot", "chestPushLoot"):
            self.assertIn(f"LootTemplates_Gameobject.HaveQuestLootForPlayer(info->chest.{loot}, bot)", need)


if __name__ == "__main__":
    unittest.main()
