#include "host/TbCoreGlue.h"
#include "host/TbHostQuestsWithPlayer.h"
#include "host/TbHostAltBots.h"
#include "host/TbLiveKeys.h"
#include "host/text/TbBotTexts.h"
#include "TbBotMgr.h"
#include "ScriptedEscortAI.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/strategy/actions/AcceptQuestAction.h"
#include "playerbot/strategy/actions/TalkToQuestGiverAction.h"
#include "runtime/WorldThreadQueue.h"

#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>

namespace tbhost::quests_with_player
{
namespace
{
struct Click
{
    ObjectGuid player, giver;
    uint32 questId, captured, mapId, instanceId;
    bool reward;
};
// The reward reply is sent on the packet handler's thread, even for repeatable quests.
thread_local std::optional<Click> rewardClick;
constexpr unsigned MaxClicks = 8;
constexpr uint32 ChallengeQuestId = 80388;
constexpr uint32 MysteriousStrangerEntry = 81030;
constexpr uint32 EchoEntry = 62609;
TortoiseBots::WorldThreadQueue<Click> playerClicks{MaxClicks};
std::map<ObjectGuid, std::deque<Click>> botClicks; // World thread only.
std::map<ObjectGuid, std::set<uint32>> refusalTold; // World thread only.

bool CanQuestTogether(Player* owner, Player* bot)
{
    if (!owner || !owner->IsInWorld() || !owner->GetSession() || owner->GetSession()->IsBot() ||
        !bot->IsInWorld() || !bot->IsAlive() || bot->IsBeingTeleported() || owner->IsBeingTeleported() ||
        !bot->IsInMap(owner) || !bot->InSamePhase(owner) || !bot->IsInSameRaidWith(owner))
        return false;
    auto& mgr = TortoiseBots::BotMgr::Instance();
    ObjectGuid const guid = bot->GetGUID();
    uint32 const ownerAccount = owner->GetSession()->GetBattlenetAccountId();
    return mgr.IsOwnedBot(guid) && ownerAccount && mgr.OwnerBnetOf(guid) == ownerAccount &&
        mgr.AddingOwnerBnetOf(guid) == ownerAccount && mgr.MasterOf(guid) == owner->GetGUID() &&
        mgr.HasBrain(guid) && !mgr.LogoutRequested(guid) && !altbots::IsAutonomous(guid) &&
        InQuestShareRange(bot->GetDistance(owner));
}

bool GiverAvailable(WorldObject* giver, Player* bot)
{
    if (!giver || !giver->IsInWorld() || !giver->InSamePhase(bot) || bot->IsInFlight())
        return false;
    if (Creature* npc = giver->ToCreature())
    {
        auto* escort = dynamic_cast<EscortAI*>(npc->AI());
        return npc->IsAlive() && npc->HasNpcFlag(UNIT_NPC_FLAG_QUESTGIVER) && npc->GetReactionTo(bot) >= REP_NEUTRAL &&
            !npc->IsInCombat() && !npc->IsCharmed() &&
            !npc->HasUnitFlag(UNIT_FLAG_UNINTERACTIBLE) && !(escort && escort->HasEscortState(STATE_ESCORT_ESCORTING));
    }
    GameObject* object = giver->ToGameObject();
    return object && object->isSpawned() && !object->HasFlag(GO_FLAG_NOT_SELECTABLE);
}

void HandIn(PlayerbotAI* ai, Player* bot, Quest const* quest, WorldObject* giver)
{
    uint32 const questId = quest->GetQuestId();
    // Challenge quests (Hardcore mode, etc.) at the Mysterious Stranger variants are never handed in by bots.
    if (bot->GetQuestStatus(questId) != QUEST_STATUS_COMPLETE || !GiverAvailable(giver, bot) ||
        !InQuestShareRange(bot->GetDistance(giver)) || !giver->hasInvolvedQuest(questId) ||
        questId == ChallengeQuestId || giver->GetEntry() == MysteriousStrangerEntry ||
        giver->GetEntry() == EchoEntry)
        return;
    ::ai::TalkToQuestGiverAction::RewardFinishedQuest(ai, quest, giver);
}

char const* RefusalReason(Player* bot, Quest const* quest)
{
    thread_local std::string level;
    if (!bot->SatisfyQuestStatus(quest, false))
        return bot->GetQuestStatus(quest->GetQuestId()) == QUEST_STATUS_REWARDED ? "I have already done it" : nullptr;
    if (!bot->SatisfyQuestClass(quest, false)) return "my class cannot take it";
    if (!bot->SatisfyQuestRace(quest, false)) return "my race or faction cannot take it";
    if (!bot->SatisfyQuestMinLevel(quest, false))
        return (level = "I need level " + std::to_string(bot->GetQuestMinLevel(quest))).c_str();
    if (!bot->SatisfyQuestReputation(quest, false)) return "my reputation does not fit this quest";
    if (!bot->SatisfyQuestPreviousQuest(quest, false) || !bot->SatisfyQuestDependentPreviousQuests(quest, false))
        return "a quest before it is missing";
    return "I do not meet the quest requirements";
}

char const* Accept(PlayerbotAI* ai, Player* bot, Quest const* quest, WorldObject* giver)
{
    uint32 const questId = quest->GetQuestId();
    if (quest->IsPushedToPartyOnAccept() || bot->IsActiveQuest(questId) ||
        (!bot->GetPlayerSharingQuest().IsEmpty() && bot->GetSharedQuestID() == questId))
        return nullptr;
    if (!GiverAvailable(giver, bot) || !giver->hasQuest(questId))
        return "the quest giver is unavailable";
    if (!bot->CanTakeQuest(quest, false))
        return RefusalReason(bot, quest);
    if (!bot->SatisfyQuestLog(false))
        return "my quest log is full";
    if (!bot->CanAddQuest(quest, false))
        return "I cannot carry the quest items";
    if (!::ai::AcceptAllQuestsAction::WouldAcceptQuest(ai, bot, quest, giver))
        return "the quest is excluded for bots";
    bot->AddQuestAndCheckCompletion(quest, giver);
    if (bot->IsActiveQuest(questId) || bot->GetQuestStatus(questId) == QUEST_STATUS_REWARDED)
        sPlayerbotAIConfig.logEvent(ai, "AcceptQuestAction", quest->GetLogTitle(), std::to_string(questId));
    return nullptr;
}
}

void OnPacket(WorldSession* session, WorldPacket const& packet) try
{
    rewardClick.reset();
    bool const reward = packet.GetOpcode() == CMSG_QUEST_GIVER_CHOOSE_REWARD;
    if ((!reward && packet.GetOpcode() != CMSG_QUEST_GIVER_ACCEPT_QUEST) || !sPlayerbotAIConfig.questsWithPlayer ||
        !session || session->IsBot())
        return;
    Player* owner = session->GetPlayer();
    if (!owner || !owner->IsInWorld())
        return;
    WorldPacket copy(packet);
    Click click{owner->GetGUID(), {}, 0, uint32(GameTime::GetGameTimeMS()),
        owner->GetMapId(), owner->GetInstanceId(), reward};
    copy >> click.giver >> click.questId;
    if (!reward)
        copy.ReadBit();
    WorldObject* giver = nullptr;
    if (click.giver.IsAnyTypeCreature())
        giver = owner->GetNPCIfCanInteractWith(click.giver, UNIT_NPC_FLAG_QUESTGIVER, UNIT_NPC_FLAG_2_NONE);
    else if (click.giver.IsGameObject())
        giver = owner->GetGameObjectIfCanInteractWith(click.giver);
    Quest const* quest = sObjectMgr->GetQuestTemplate(click.questId);
    if (reward && giver && quest && giver->hasInvolvedQuest(click.questId))
        rewardClick = click;
    else if (!reward && giver && quest && giver->hasQuest(click.questId) &&
        owner->GetQuestStatus(click.questId) == QUEST_STATUS_NONE &&
        owner->CanTakeQuest(quest, false) && owner->CanAddQuest(quest, false))
        playerClicks.Enqueue(click.player.GetCounter(), click);
}
catch (ByteBufferException const&) {}

void OnPacketSent(WorldSession* session, WorldPacket const& packet) try
{
    if (!rewardClick || packet.GetOpcode() != SMSG_QUEST_GIVER_QUEST_COMPLETE || !sPlayerbotAIConfig.questsWithPlayer ||
        !session || !session->GetPlayer() || session->GetPlayer()->GetGUID() != rewardClick->player)
        return;
    WorldPacket copy(packet);
    if (copy.read<uint32>() != rewardClick->questId)
        return;
    playerClicks.Enqueue(rewardClick->player.GetCounter(), *rewardClick);
    rewardClick.reset();
}
catch (ByteBufferException const&) {}

void DistributeClicks()
{
    if (!sPlayerbotAIConfig.questsWithPlayer)
        return;
    playerClicks.Drain([](uint64, Click const& click)
    {
        if (Player* owner = ObjectAccessor::FindPlayer(click.player); owner && owner->IsInWorld())
            for (Player* bot : LiveGroupMembers(owner->GetGroup()))
                if (CanQuestTogether(owner, bot))
                {
                    auto& notes = botClicks[bot->GetGUID()];
                    if (notes.size() == MaxClicks)
                        notes.pop_front();
                    notes.push_back(click);
                }
    });
}

void Update(PlayerbotAI* ai)
{
    Player* bot = ai->GetBot();
    auto batch = botClicks.extract(bot->GetGUID());
    if (batch.empty() || !sPlayerbotAIConfig.questsWithPlayer)
        return;
    for (Click const& click : batch.mapped())
    {
        Player* owner = ObjectAccessor::FindPlayer(click.player);
        if (ClickExpired(click.captured, GameTime::GetGameTimeMS()) || !CanQuestTogether(owner, bot) ||
            bot->GetMapId() != click.mapId || bot->GetInstanceId() != click.instanceId)
            continue;
        Quest const* quest = sObjectMgr->GetQuestTemplate(click.questId);
        if (click.reward)
        {
            if (quest)
                HandIn(ai, bot, quest, ObjectAccessor::GetWorldObject(*bot, click.giver));
            continue;
        }
        if (!quest || !SuccessfulClick(quest->IsRepeatable(), owner->IsActiveQuest(click.questId),
                          owner->GetQuestStatus(click.questId) == QUEST_STATUS_REWARDED))
            continue;
        char const* reason = Accept(ai, bot, quest, ObjectAccessor::GetWorldObject(*bot, click.giver));
        if (!reason)
            continue;
        bool const partyChat = livekeys::Get().partyChat;
        if ((partyChat || TortoiseBots::bottexts::Enabled()) && !ai->HasStrategy("silent", BotState::BOT_STATE_NON_COMBAT) &&
            refusalTold[bot->GetGUID()].insert(click.questId).second)
            bot->Whisper("I could not take " + quest->GetLogTitle() + ": " + reason + ".", LANG_UNIVERSAL, owner);
    }
}

void ForgetBot(ObjectGuid const& bot) { botClicks.erase(bot); refusalTold.erase(bot); }
}
