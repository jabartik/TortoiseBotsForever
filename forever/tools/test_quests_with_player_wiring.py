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

    def test_packet_hook_reads_only_its_copy_and_queues_for_each_owned_bot(self):
        self.assertIn("tbhost::quests_with_player::OnPacket(session, packet);", read("forever/src/TbScripts.cpp"))
        packet = read(HOST).split("void OnPacket(", 1)[1].split("\nvoid ", 1)[0]
        self.assertIn("WorldPacket const& packet", packet)
        self.assertIn("WorldPacket copy(packet);", packet)
        self.assertRegex(packet, r"copy\s*>>\s*giver\s*>>\s*questId")
        self.assertIn("CMSG_QUEST_GIVER_ACCEPT_QUEST", packet)
        self.assertIn("CMSG_QUEST_GIVER_CHOOSE_REWARD", packet)
        self.assertIn("for (Player* bot : LiveGroupMembers(group))", packet)
        self.assertIn("CanQuestTogether(owner, bot)", packet)
        self.assertIn("Queue(bot->GetGUID(), click);", packet)
        self.assertIn("before != CopyStatus::Missing", packet)
        self.assertNotRegex(packet, r"\b(?:packet\.rpos\(|AddQuest|CompleteQuest|RewardFinishedQuest)")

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
        self.assertIn("AcceptedClick(", update)
        self.assertIn("RewardedClick(", update)
        self.assertIn("pendingClicks.extract(bot->GetGUID())", update)
        self.assertIn("if (clicks.size() >= MaxClicks)", read(HOST))

    def test_hand_in_uses_completed_copy_and_delivers_the_choice_prompt(self):
        host = read(HOST)
        self.assertIn("void HandIn(", host)
        reward = host.split("void HandIn(", 1)[1].split("\n}", 1)[0]
        self.assertIn("giver->hasInvolvedQuest(questId)", reward)
        self.assertIn("ShouldCompletePlayerCopy(StatusOf(bot, questId), sPlayerbotAIConfig.syncQuestWithPlayer)", reward)
        self.assertLess(reward.index("bot->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE"),
                        reward.index("RewardFinishedQuest(ai, quest, giver, owner)"))
        action = read("ai/playerbot/strategy/actions/TalkToQuestGiverAction.cpp")
        wrapper = action.split("bool TalkToQuestGiverAction::RewardFinishedQuest(", 1)[1].split("\n}", 1)[0]
        self.assertIn("TellPlayerNoFacing(requester, out", wrapper)

    def test_repeatable_reward_is_recognized_after_the_core_call(self):
        helpers = read("forever/src/host/TbQuestHelpers.h")
        reward = helpers.split("inline bool RewardDirect(", 1)[1].split("inline void PushToParty(", 1)[0]
        before, after = reward.split("bot->RewardQuest(", 1)
        self.assertNotIn("quests_with_player::OnBotRewarded(", before)
        self.assertIn("quest->IsRepeatable() && previous == QUEST_STATUS_COMPLETE && status == QUEST_STATUS_NONE", after)
        self.assertIn("quests_with_player::OnBotRewarded(bot, questId);", after)


if __name__ == "__main__":
    unittest.main()
