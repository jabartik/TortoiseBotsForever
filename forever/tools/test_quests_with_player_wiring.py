#!/usr/bin/env python3
"""Wiring checks for taking and handing in quests with a player's own bots."""

import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
HOST = "forever/src/host/TbHostQuestsWithPlayer.cpp"
TALK = "ai/playerbot/strategy/actions/TalkToQuestGiverAction.cpp"
HELPERS = "forever/src/host/TbQuestHelpers.h"
ACCEPT = "Accept(PlayerbotAI* ai, Player* bot, Quest const* quest, WorldObject* giver)"


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def body(path, signature):
    _, found, remainder = read(path).partition(signature)
    if not found:
        raise AssertionError(f"Missing {signature} in {path}")
    return remainder.split("\n}", 1)[0]


class QuestsWithPlayer(unittest.TestCase):
    def test_disabled_in_code_and_shipped_config(self):
        self.assertIn('GetBoolDefault("AiPlayerbot.QuestsWithPlayer", false)', read("ai/playerbot/PlayerbotAIConfig.cpp"))
        self.assertRegex(read("forever/conf/aiplayerbot.conf.dist"), r"(?m)^AiPlayerbot\.QuestsWithPlayer = 0$")

    def test_bot_engine_drains_and_clears_accept_clicks(self):
        engine = read("forever/src/host/TbEngineBrain.cpp")
        self.assertIn("tbhost::quests_with_player::Update(brain->ai);", engine)
        destroy = engine.split("void Destroy(Brain* brain)", 1)[1].split("namespace", 1)[0]
        self.assertIn("tbhost::quests_with_player::ForgetBot(brain->bot->GetGUID());", destroy)
        self.assertIn("botClicks.extract(bot->GetGUID())", read(HOST))
        self.assertIn("botClicks.erase(bot)", read(HOST))

    def test_only_nearby_owned_bots_under_the_players_command_are_eligible(self):
        source = read(HOST)
        for check in ("mgr.IsOwnedBot(guid)", "mgr.AddingOwnerBnetOf(guid) == ownerAccount",
                      "mgr.OwnerBnetOf(guid) == ownerAccount", "mgr.MasterOf(guid) == owner->GetGUID()",
                      "!altbots::IsAutonomous(guid)", "!bot->IsInMap(owner)", "!bot->InSamePhase(owner)",
                      "!bot->IsInSameRaidWith(owner)", "!bot->IsAlive()", "InQuestShareRange(bot->GetDistance(owner))"):
            self.assertIn(check, source)

    def test_packet_hook_reads_quest_clicks_from_a_real_player(self):
        self.assertIn("tbhost::quests_with_player::OnPacket(session, packet);", read("forever/src/TbScripts.cpp"))
        source = read(HOST)
        self.assertIn("TortoiseBots::WorldThreadQueue<Click> playerClicks{MaxClicks};", source)
        packet = source.split("void OnPacket(", 1)[1].split("\nvoid ", 1)[0]
        for check in ("WorldPacket const& packet", "WorldPacket copy(packet);", "copy.ReadBit()",
                      "CMSG_QUEST_GIVER_ACCEPT_QUEST", "session->IsBot()", "click.giver.IsAnyTypeCreature()",
                      "click.giver.IsGameObject()", "owner->GetQuestStatus(click.questId) == QUEST_STATUS_NONE",
                      "playerClicks.Enqueue(click.player.GetCounter(), click)"):
            self.assertIn(check, packet)
        self.assertRegex(packet, r"copy\s*>>\s*click\.giver\s*>>\s*click\.questId")
        self.assertNotIn("packet.rpos(", packet)
        self.assertNotRegex(packet, r"\b(?:GetGroup|BotMgr|CanQuestTogether|LiveGroupMembers|AddQuestAndCheckCompletion)")

    def test_world_thread_distributes_clicks_before_updating_bots(self):
        manager = read("forever/src/TbBotMgr.cpp").split("void BotMgr::Update(uint32 diff)", 1)[1]
        self.assertLess(manager.index("quests_with_player::DistributeClicks();"), manager.index("auto updateOne"))
        distribute = read(HOST).split("void DistributeClicks()", 1)[1].split("\nvoid ", 1)[0]
        for check in ("playerClicks.Drain(", "LiveGroupMembers(owner->GetGroup())", "CanQuestTogether(owner, bot)",
                      "botClicks[bot->GetGUID()]", "notes.push_back(click)"):
            self.assertIn(check, distribute)

    def test_refused_owner_click_is_not_queued(self):
        packet = read(HOST).split("void OnPacket(", 1)[1].split("\nvoid ", 1)[0]
        self.assertRegex(packet, r"if \(click\.giver\.IsAnyTypeCreature\(\)\)\s+giver = "
                                r"owner->GetNPCIfCanInteractWith\(click\.giver, UNIT_NPC_FLAG_QUESTGIVER,")
        self.assertRegex(packet, r"else if \(click\.giver\.IsGameObject\(\)\)\s+giver = "
                                r"owner->GetGameObjectIfCanInteractWith\(click\.giver\);")
        self.assertRegex(packet, r"if \(!reward && giver && quest && giver->hasQuest\(click\.questId\) &&[^;]+"
                                r"owner->CanTakeQuest\(quest, false\) && owner->CanAddQuest\(quest, false\)\)\s+"
                                r"playerClicks\.Enqueue\(")

    def test_accept_checks_core_eligibility_and_keeps_the_core_party_offer(self):
        take = body(HOST, ACCEPT)
        for check in ("quest->IsPushedToPartyOnAccept()", "bot->IsActiveQuest(questId)",
                      "bot->GetSharedQuestID() == questId", "giver->hasQuest(questId)",
                      "bot->CanTakeQuest(quest, false)", "bot->SatisfyQuestLog(false)",
                      "bot->CanAddQuest(quest, false)", "AcceptAllQuestsAction::WouldAcceptQuest"):
            self.assertLess(take.index(check), take.index("bot->AddQuestAndCheckCompletion(quest, giver);"))

    def test_accept_rechecks_that_the_giver_is_usable(self):
        available = read(HOST).split("bool GiverAvailable(", 1)[1].split("\n}", 1)[0]
        for check in ("giver->IsInWorld()", "giver->InSamePhase(bot)", "bot->IsInFlight()", "npc->IsAlive()",
                      "npc->HasNpcFlag(UNIT_NPC_FLAG_QUESTGIVER)", "npc->GetReactionTo(bot) >= REP_NEUTRAL",
                      "!npc->IsInCombat()", "!npc->IsCharmed()", "!npc->HasUnitFlag(UNIT_FLAG_UNINTERACTIBLE)",
                      "escort->HasEscortState(STATE_ESCORT_ESCORTING)", "object->isSpawned()",
                      "!object->HasFlag(GO_FLAG_NOT_SELECTABLE)"):
            with self.subTest(check=check):
                self.assertIn(check, available)
        self.assertNotRegex(available, r"Distance|GetNPCIfCanInteractWith|GetGameObjectIfCanInteractWith")
        take = body(HOST, ACCEPT)
        self.assertLess(take.index("!GiverAvailable(giver, bot)"), take.index("bot->AddQuestAndCheckCompletion("))

    def test_fast_turn_in_still_counts_as_an_accept(self):
        policy = read("forever/src/host/TbHostQuestsWithPlayer.h")
        self.assertIn("(inLog || rewarded)", policy)
        update = read(HOST).split("void Update(PlayerbotAI* ai)", 1)[1]
        self.assertIn("SuccessfulClick(quest->IsRepeatable(), owner->IsActiveQuest(click.questId),", update)
        self.assertIn("owner->GetQuestStatus(click.questId) == QUEST_STATUS_REWARDED", update)

    def test_update_uses_only_fresh_clicks_from_the_same_instance(self):
        update = read(HOST).split("void Update(PlayerbotAI* ai)", 1)[1]
        for check in ("ClickExpired(click.captured,", "CanQuestTogether(owner, bot)",
                      "bot->GetMapId() != click.mapId", "bot->GetInstanceId() != click.instanceId"):
            self.assertLess(update.index(check), update.index("Accept(ai, bot, quest,"))

    def test_unfinished_or_rewarded_copy_cannot_be_handed_in(self):
        hand_in = body(HOST, "void HandIn(")
        self.assertRegex(hand_in, r"if \(bot->GetQuestStatus\(questId\) != QUEST_STATUS_COMPLETE[^;]+return;")
        self.assertIn("RewardFinishedQuest(ai, quest, giver)", hand_in)
        self.assertNotIn("CompleteQuest(", hand_in)
        turn_in = body(TALK, "bool TalkToQuestGiverAction::TurnInQuest(")
        self.assertLess(turn_in.index("bot->GetQuestRewardStatus(questID)"), turn_in.index("RewardNoItem("))

    def test_hand_in_exclusions_are_named_and_explained(self):
        source = read(HOST)
        self.assertRegex(source, r"constexpr uint32 (?:k)?ChallengeQuestId = 80388;")
        self.assertRegex(source, r"constexpr uint32 (?:k)?MysteriousStrangerEntry = 81030;")
        self.assertRegex(source, r"constexpr uint32 (?:k)?EchoEntry = 62609;")
        self.assertIn("Challenge quests (Hardcore mode, etc.)", source)
        hand_in = body(HOST, "void HandIn(")
        for number in ("80388", "81030", "62609"):
            self.assertNotIn(number, hand_in)

    def test_full_bags_refuse_the_bots_own_reward(self):
        self.assertIn("RewardFinishedQuest(ai, quest, giver)", body(HOST, "void HandIn("))
        self.assertIn("action.TurnInQuest(", body(TALK, "bool TalkToQuestGiverAction::RewardFinishedQuest("))
        choice = body(TALK, "bool TalkToQuestGiverAction::RewardMultipleItem(")
        self.assertLess(choice.index("BestRewards(quest)"), choice.index("PayReward(quest, rewardIndex,"))
        self.assertIn("tbhost::quest::RewardDirect(", body(TALK, "bool TalkToQuestGiverAction::PayReward("))
        reward = body(HELPERS, "inline bool RewardDirect(")
        self.assertRegex(reward, r"if \(!CanStoreReward\(bot, quest, rewardIndex, false\)\)[\s\S]+?return false;")
        self.assertLess(reward.index("CanStoreReward("), reward.index("bot->RewardQuest("))

    def test_cancelled_or_refused_player_reward_does_not_reach_bots(self):
        receive = body(HOST, "void OnPacket(")
        self.assertIn("CMSG_QUEST_GIVER_CHOOSE_REWARD", receive)
        self.assertRegex(receive, r"if \(reward && giver && quest && giver->hasInvolvedQuest\(click\.questId\)\)\s*"
                                  r"rewardClick = click;\s*else if \(!reward &&")
        self.assertIn("rewardClick.reset()", receive)
        send = body(HOST, "void OnPacketSent(")
        self.assertIn("quests_with_player::OnPacketSent(session, packet);", read("forever/src/TbScripts.cpp"))
        for check in ("SMSG_QUEST_GIVER_QUEST_COMPLETE", "rewardClick->player", "rewardClick->questId"):
            self.assertLess(send.index(check), send.index("playerClicks.Enqueue("))
        self.assertGreater(send.index("rewardClick.reset()"), send.index("playerClicks.Enqueue("))

    def test_one_confirmed_click_reaches_each_eligible_bot(self):
        self.assertIn("playerClicks.Enqueue(", body(HOST, "void OnPacketSent("))
        distribute = body(HOST, "void DistributeClicks()")
        self.assertRegex(distribute, r"for \(Player\* bot : LiveGroupMembers\(owner->GetGroup\(\)\)\)\s*"
                                     r"if \(CanQuestTogether\(owner, bot\)\)[\s\S]+?notes\.push_back\(click\);")
        update = body(HOST, "void Update(PlayerbotAI* ai)")
        self.assertLess(update.index("botClicks.extract(bot->GetGUID())"), update.index("HandIn(ai, bot, quest,"))

    def test_hand_in_requires_owner_and_giver_in_range(self):
        update = body(HOST, "void Update(PlayerbotAI* ai)")
        for check in ("CanQuestTogether(owner, bot)", "bot->GetMapId() != click.mapId",
                      "bot->GetInstanceId() != click.instanceId"):
            self.assertLess(update.index(check), update.index("HandIn(ai, bot, quest,"))
        hand_in = body(HOST, "void HandIn(")
        for check in ("GiverAvailable(giver, bot)", "InQuestShareRange(bot->GetDistance(giver))",
                      "giver->hasInvolvedQuest(questId)"):
            self.assertLess(hand_in.index(check), hand_in.index("RewardFinishedQuest("))

    def test_switch_off_blocks_pending_reward_clicks(self):
        send = body(HOST, "void OnPacketSent(")
        self.assertLess(send.index("!sPlayerbotAIConfig.questsWithPlayer"), send.index("playerClicks.Enqueue("))
        update = body(HOST, "void Update(PlayerbotAI* ai)")
        self.assertLess(update.index("!sPlayerbotAIConfig.questsWithPlayer"), update.index("HandIn(ai, bot, quest,"))

    def test_bot_whispers_refusal_to_owner_when_bot_texts_or_party_chat_are_enabled(self):
        update = read(HOST).split("void Update(PlayerbotAI* ai)", 1)[1]
        self.assertLess(update.index("partyChat || TortoiseBots::bottexts::Enabled()"),
                        update.index("bot->Whisper("))
        self.assertRegex(update, r'bot->Whisper\("I could not take [^;]+, LANG_UNIVERSAL, owner\);')
        self.assertNotRegex(update, r"TellPlayer|SayToParty|SayToRaid")

    def test_refusal_uses_the_core_check_for_a_specific_reason(self):
        source = read(HOST)
        for check, reason in (
            ("bot->SatisfyQuestStatus(quest, false)", "I have already done it"),
            ("bot->SatisfyQuestClass(quest, false)", "my class cannot take it"),
            ("bot->SatisfyQuestRace(quest, false)", "my race or faction cannot take it"),
            ("bot->SatisfyQuestMinLevel(quest, false)", "I need level "),
            ("bot->SatisfyQuestReputation(quest, false)", "my reputation does not fit this quest"),
            ("bot->SatisfyQuestPreviousQuest(quest, false)", "a quest before it is missing"),
            ("bot->SatisfyQuestDependentPreviousQuests(quest, false)", "a quest before it is missing"),
        ):
            with self.subTest(check=check):
                self.assertIn(check, source)
                self.assertIn(reason, source)
        self.assertIn("bot->GetQuestMinLevel(quest)", source)
        self.assertIn('return "I do not meet the quest requirements";', source)

    def test_refusal_is_silent_when_already_holding_the_quest_and_whispered_once_per_quest(self):
        take = body(HOST, ACCEPT)
        self.assertRegex(take, r"(?s)bot->IsActiveQuest\(questId\).*?return nullptr;")
        source = read(HOST)
        self.assertIn('I have already done it" : nullptr;', source)
        self.assertIn("refusalTold[bot->GetGUID()].insert(click.questId).second", source)
        self.assertIn("refusalTold.erase(bot)", source)

    def test_accept_records_one_event_after_receiving_quest(self):
        take = body(HOST, ACCEPT)
        after_add = take.split("bot->AddQuestAndCheckCompletion(quest, giver);", 1)[1]
        self.assertRegex(after_add, r"if \(bot->IsActiveQuest\(questId\) \|\| "
                                    r"bot->GetQuestStatus\(questId\) == QUEST_STATUS_REWARDED\)\s+"
                                    r'sPlayerbotAIConfig\.logEvent\(ai, "AcceptQuestAction", '
                                    r"quest->GetLogTitle\(\), std::to_string\(questId\)\);")
        self.assertEqual(read(HOST).count('logEvent(ai, "AcceptQuestAction",'), 1)


if __name__ == "__main__":
    unittest.main()
