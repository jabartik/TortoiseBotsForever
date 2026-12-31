#!/usr/bin/env python3
"""Wiring checks for quest credit from a player's own bot."""

import re
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


class QuestsWithPlayer(unittest.TestCase):
    def test_disabled_in_code_and_shipped_config(self):
        config = read("ai/playerbot/PlayerbotAIConfig.cpp")
        self.assertTrue('GetBoolDefault("AiPlayerbot.QuestsWithPlayer", false)' in config)
        self.assertRegex(read("forever/conf/aiplayerbot.conf.dist"),
                         re.compile(r"^AiPlayerbot\.QuestsWithPlayer = 0$", re.MULTILINE))

    def test_bot_engine_drains_and_clears_reward_credit(self):
        engine = read("forever/src/host/TbEngineBrain.cpp")
        self.assertIn("tbhost::quests_with_player::Update(brain->ai);", engine)
        destroy = engine.split("void Destroy(Brain* brain)", 1)[1].split("namespace", 1)[0]
        self.assertIn("tbhost::quests_with_player::ForgetBot(brain->bot->GetGUID());", destroy)

    def test_reward_credit_checks_owner_and_quest_before_completion(self):
        host = ROOT / "forever/src/host/TbHostQuestsWithPlayer.cpp"
        self.assertTrue(host.is_file())
        source = host.read_text(encoding="utf-8")
        capture, apply = source.split("void Update(PlayerbotAI* ai)", 1)
        self.assertIn("pendingRewards[guid].emplace(owner, questId);", capture)
        self.assertNotIn("->CompleteQuest(", capture)
        self.assertIn("mgr.AddingOwnerBnetOf(guid) == ownerAccount", source)
        self.assertIn("mgr.MasterOf(guid) == owner->GetGUID()", source)
        self.assertIn("!altbots::IsAutonomous(guid)", source)
        self.assertIn("ShouldCompletePlayerCopy(StatusOf(commander, questId), true)", apply)
        self.assertIn("commander->CompleteQuest(questId);", apply)
        self.assertNotIn("WorldPacket", source)

    def test_repeatable_reward_is_recognized_after_the_core_call(self):
        helpers = read("forever/src/host/TbQuestHelpers.h")
        reward = helpers.split("inline bool RewardDirect(", 1)[1].split("inline void PushToParty(", 1)[0]
        before, after = reward.split("bot->RewardQuest(", 1)
        self.assertNotIn("quests_with_player::OnBotRewarded(", before)
        self.assertIn("quest->IsRepeatable() && previous == QUEST_STATUS_COMPLETE && status == QUEST_STATUS_NONE", after)
        self.assertIn("quests_with_player::OnBotRewarded(bot, questId);", after)


if __name__ == "__main__":
    unittest.main()
