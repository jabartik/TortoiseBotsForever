#include "host/TbCoreGlue.h"
#include "host/TbHostQuestsWithPlayer.h"
#include "host/TbHostAltBots.h"
#include "host/text/TbBotTexts.h"
#include "TbBotMgr.h"
#include "ScriptedEscortAI.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/strategy/actions/AcceptQuestAction.h"
#include "runtime/WorldThreadQueue.h"

#include <deque>
#include <map>

namespace tbhost::quests_with_player
{
namespace
{
struct Click
{
    ObjectGuid player, giver;
    uint32 questId, captured, mapId, instanceId;
};
constexpr unsigned MaxClicks = 8;
TortoiseBots::WorldThreadQueue<Click> playerClicks{MaxClicks};
std::map<ObjectGuid, std::deque<Click>> botClicks; // World thread only.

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
    if (!giver || !giver->IsInWorld() || !giver->InSamePhase(bot))
        return false;
    if (Creature* npc = giver->ToCreature())
    {
        auto* escort = dynamic_cast<EscortAI*>(npc->AI());
        return npc->IsAlive() && npc->HasNpcFlag(UNIT_NPC_FLAG_QUESTGIVER) && !npc->IsHostileTo(bot) &&
            !npc->HasUnitFlag(UNIT_FLAG_UNINTERACTIBLE) && !(escort && escort->HasEscortState(STATE_ESCORT_ESCORTING));
    }
    GameObject* object = giver->ToGameObject();
    return object && object->isSpawned() && !object->HasFlag(GO_FLAG_NOT_SELECTABLE);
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
        return "I do not meet the quest requirements";
    if (!bot->SatisfyQuestLog(false))
        return "my quest log is full";
    if (!bot->CanAddQuest(quest, false))
        return "I cannot carry the quest items";
    if (!::ai::AcceptAllQuestsAction::WouldAcceptQuest(ai, bot, quest, giver))
        return "the quest is excluded for bots";
    bot->AddQuestAndCheckCompletion(quest, giver);
    return nullptr;
}
}

void OnPacket(WorldSession* session, WorldPacket const& packet) try
{
    if (packet.GetOpcode() != CMSG_QUEST_GIVER_ACCEPT_QUEST || !sPlayerbotAIConfig.questsWithPlayer ||
        !session || session->IsBot())
        return;
    Player* owner = session->GetPlayer();
    if (!owner || !owner->IsInWorld())
        return;
    WorldPacket copy(packet);
    Click click{owner->GetGUID(), {}, 0, uint32(GameTime::GetGameTimeMS()), owner->GetMapId(), owner->GetInstanceId()};
    copy >> click.giver >> click.questId;
    copy.ReadBit();
    if ((click.giver.IsAnyTypeCreature() || click.giver.IsGameObject()) && click.questId &&
        owner->GetQuestStatus(click.questId) == QUEST_STATUS_NONE)
        playerClicks.Enqueue(click.player.GetCounter(), click);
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
    if (batch.empty())
        return;
    for (Click const& click : batch.mapped())
    {
        Player* owner = ObjectAccessor::FindPlayer(click.player);
        if (ClickExpired(click.captured, GameTime::GetGameTimeMS()) || !CanQuestTogether(owner, bot) ||
            bot->GetMapId() != click.mapId || bot->GetInstanceId() != click.instanceId)
            continue;
        Quest const* quest = sObjectMgr->GetQuestTemplate(click.questId);
        if (!quest || !SuccessfulClick(quest->IsRepeatable(), owner->IsActiveQuest(click.questId),
                          owner->GetQuestStatus(click.questId) == QUEST_STATUS_REWARDED))
            continue;
        char const* reason = Accept(ai, bot, quest, ObjectAccessor::GetWorldObject(*bot, click.giver));
        if (!reason)
            continue;
        bool const partyChat = sConfigMgr->GetBoolDefault("TortoiseBots.PartyChat.Enable", false, true);
        if (partyChat || TortoiseBots::bottexts::Enabled())
            ai->TellPlayerNoFacing(owner, "I could not take " + quest->GetLogTitle() + ": " + reason + ".",
                PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, !partyChat);
    }
}

void ForgetBot(ObjectGuid const& bot) { botClicks.erase(bot); }
}
