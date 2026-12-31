#!/usr/bin/env python3
"""Wiring checks for accepting quests with a player's own bots."""

import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
HOST = "forever/src/host/TbHostQuestsWithPlayer.cpp"


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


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

    def test_packet_hook_only_queues_a_creature_or_object_accept_from_a_real_player(self):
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
        self.assertNotRegex(packet, r"packet\.rpos\(|CMSG_QUEST_GIVER_CHOOSE_REWARD")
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
        self.assertRegex(packet, r"if \(giver && quest && giver->hasQuest\(click\.questId\) &&[^;]+"
                                r"owner->CanTakeQuest\(quest, false\) && owner->CanAddQuest\(quest, false\)\)\s+"
                                r"playerClicks\.Enqueue\(")

    def test_accept_checks_core_eligibility_and_keeps_the_core_party_offer(self):
        take = read(HOST).split("char const* Accept(", 1)[1].split("\n}", 1)[0]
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
        take = read(HOST).split("char const* Accept(", 1)[1].split("\n}", 1)[0]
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

    def test_bot_whispers_refusal_to_owner_when_bot_texts_or_party_chat_are_enabled(self):
        update = read(HOST).split("void Update(PlayerbotAI* ai)", 1)[1]
        self.assertLess(update.index("partyChat || TortoiseBots::bottexts::Enabled()"),
                        update.index("bot->Whisper("))
        self.assertRegex(update, r'bot->Whisper\("I could not take [^;]+, LANG_UNIVERSAL, owner\);')
        self.assertNotRegex(update, r"TellPlayer|SayToParty|SayToRaid")

    def test_accept_records_one_event_after_receiving_quest(self):
        take = read(HOST).split("char const* Accept(", 1)[1].split("\n}", 1)[0]
        after_add = take.split("bot->AddQuestAndCheckCompletion(quest, giver);", 1)[1]
        self.assertRegex(after_add, r"if \(bot->IsActiveQuest\(questId\) \|\| "
                                    r"bot->GetQuestStatus\(questId\) == QUEST_STATUS_REWARDED\)\s+"
                                    r'sPlayerbotAIConfig\.logEvent\(ai, "AcceptQuestAction", '
                                    r"quest->GetLogTitle\(\), std::to_string\(questId\)\);")
        self.assertEqual(read(HOST).count('logEvent(ai, "AcceptQuestAction",'), 1)


if __name__ == "__main__":
    unittest.main()
