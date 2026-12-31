#!/usr/bin/env python3
"""Wiring checks for taking and handing in quests with a player's own bots."""

import re
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
HOST = "forever/src/host/TbHostQuestsWithPlayer.cpp"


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
        source = read(HOST)
        capture, apply = source.split("void Update(PlayerbotAI* ai)", 1)
        self.assertIn("ShouldCompletePlayerCopy(StatusOf(commander, questId), true)", capture)
        self.assertIn("mgr.AddingOwnerBnetOf(guid) == ownerAccount", source)
        self.assertIn("mgr.OwnerBnetOf(guid) == ownerAccount", source)
        self.assertIn("mgr.MasterOf(guid) == owner->GetGUID()", source)
        self.assertIn("!altbots::IsAutonomous(guid)", source)
        self.assertIn("ShouldCompletePlayerCopy(StatusOf(owner, questId), sPlayerbotAIConfig.syncQuestForPlayer)", apply)
        self.assertIn("owner->CompleteQuest(questId);", apply)

    def test_packet_hook_captures_without_reading_group_or_bot_state(self):
        self.assertIn("tbhost::quests_with_player::OnPacket(session, packet);", read("forever/src/TbScripts.cpp"))
        packet = read(HOST).split("void OnPacket(", 1)[1].split("\nvoid ", 1)[0]
        self.assertIn("WorldPacket const& packet", packet)
        self.assertIn("WorldPacket copy(packet);", packet)
        self.assertRegex(packet, r"copy\s*>>\s*giver\s*>>\s*questId")
        self.assertIn("CMSG_QUEST_GIVER_ACCEPT_QUEST", packet)
        self.assertIn("CMSG_QUEST_GIVER_CHOOSE_REWARD", packet)
        self.assertIn("playerClicks.Push(owner->GetGUID()", packet)
        self.assertIn("before != CopyStatus::Missing", packet)
        self.assertNotRegex(packet, r"packet\.rpos\(|\b(?:GetGroup|BotMgr|CanQuestTogether|LiveGroupMembers|CompleteQuest)")

    def test_world_thread_distributes_clicks_before_updating_bots(self):
        manager = read("forever/src/TbBotMgr.cpp").split("void BotMgr::Update(uint32 diff)", 1)[1]
        self.assertLess(manager.index("quests_with_player::DistributeClicks();"), manager.index("auto updateOne"))
        distribute = read(HOST).split("void DistributeClicks()", 1)[1].split("\nvoid ", 1)[0]
        self.assertIn("playerClicks.Drain()", distribute)
        self.assertIn("LiveGroupMembers(group)", distribute)
        self.assertIn("CanQuestTogether(owner, bot)", distribute)
        self.assertIn("pendingClicks.Push(bot->GetGUID(), click);", distribute)

    def test_accept_checks_core_eligibility_and_keeps_the_core_party_offer(self):
        source = read(HOST)
        self.assertIn("void Accept(", source)
        take = source.split("void Accept(", 1)[1].split("\n}", 1)[0]
        for check in ("quest->IsPushedToPartyOnAccept()", "bot->GetSharedQuestID() == questId",
                      "giver->hasQuest(questId)", "bot->CanTakeQuest(quest, false)", "bot->SatisfyQuestLog(false)",
                      "bot->CanAddQuest(quest, false)", "AcceptAllQuestsAction::WouldAcceptQuest"):
            self.assertIn(check, take)
            self.assertLess(take.index(check), take.index("bot->AddQuestAndCheckCompletion(quest, giver);"))

    def test_update_consumes_fresh_notes_and_rechecks_the_player_result(self):
        update = read(HOST).split("void Update(PlayerbotAI* ai)", 1)[1]
        self.assertIn("ClickExpired(", update)
        self.assertIn("CanQuestTogether(owner, bot)", update)
        self.assertIn("SuccessfulClick(quest->IsRepeatable()", update)
        self.assertIn("pendingClicks.Take(bot->GetGUID())", update)
        self.assertIn("pendingClicks.Erase(bot);", update)

    def test_hand_in_uses_completed_copy_and_delivers_the_choice_prompt(self):
        host = read(HOST)
        self.assertIn("void HandIn(", host)
        reward = host.split("void HandIn(", 1)[1].split("\n}", 1)[0]
        self.assertIn("giver->hasInvolvedQuest(questId)", reward)
        self.assertIn("ShouldCompletePlayerCopy(StatusOf(bot, questId), sPlayerbotAIConfig.syncQuestWithPlayer)", reward)
        checks = ("bot->GetQuestStatus(questId) != QUEST_STATUS_COMPLETE", "ClearRewardChoice(quest)",
                  "CanStoreReward(bot, quest, index, false)", "decision == HandInDecision::Reward",
                  "RewardDirect(bot, quest, *choice, giver, true)")
        for check in checks:
            self.assertIn(check, reward)
        positions = [reward.index(check) for check in checks]
        self.assertEqual(positions, sorted(positions))
        self.assertLess(reward.index(".emplace(giver->GetGUID(), questId).second"), reward.index("bot->Whisper("))
        self.assertIn("whisper talk", reward)
        self.assertIn("Make room", reward)
        self.assertIn("LANG_UNIVERSAL, owner", reward)
        self.assertNotRegex(reward, r"BOT_TEXT|bottexts::Enabled")

    def test_repeatable_reward_does_not_sync_credit_to_the_owner(self):
        helpers = read("forever/src/host/TbQuestHelpers.h")
        reward = helpers.split("inline bool RewardDirect(", 1)[1].split("inline void PushToParty(", 1)[0]
        before, after = reward.split("bot->RewardQuest(", 1)
        self.assertNotIn("quests_with_player::OnBotRewarded(", before)
        self.assertIn("!quest->IsRepeatable()", after)
        self.assertIn("quests_with_player::OnBotRewarded(bot, questId);", after)


if __name__ == "__main__":
    unittest.main()
