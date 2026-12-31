#include "host/TbCoreGlue.h"
#include "host/TbHostQuestsWithPlayer.h"
#include "host/TbHostAltBots.h"
#include "host/TbQuestsWithPlayerPure.h"
#include "TbBotMgr.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/PlayerbotAIConfig.h"

#include <map>
#include <set>
#include <utility>

namespace tbhost::quests_with_player
{
namespace
{
using TortoiseBots::BotMgr;
using Rewards = std::set<std::pair<ObjectGuid, uint32>>;

std::map<ObjectGuid, Rewards> pendingRewards;

bool IsRealPlayer(Player* player)
{
    return player && player->IsInWorld() && player->GetSession() && !player->GetSession()->IsBot();
}

bool CanQuestTogether(Player* owner, Player* bot)
{
    if (!IsRealPlayer(owner) || !bot->IsInWorld() || bot->IsBeingTeleported() || owner->IsBeingTeleported())
        return false;

    auto& mgr = BotMgr::Instance();
    ObjectGuid const guid = bot->GetGUID();
    uint32 const ownerAccount = owner->GetSession()->GetBattlenetAccountId();
    bool const sameMap = bot->FindMap() && bot->FindMap() == owner->FindMap();
    return !mgr.LogoutRequested(guid) && !altbots::IsAutonomous(guid) &&
        IsNearbyOwnedBot(mgr.IsOwnedBot(guid) && ownerAccount != 0 && mgr.AddingOwnerBnetOf(guid) == ownerAccount,
            mgr.MasterOf(guid) == owner->GetGUID(), sameMap, bot->IsAlive(),
            sameMap ? bot->GetDistance(owner) : QuestShareRange + 1.0f);
}

CopyStatus StatusOf(Player* player, uint32 questId)
{
    switch (player->GetQuestStatus(questId))
    {
        case QUEST_STATUS_INCOMPLETE: return CopyStatus::Incomplete;
        case QUEST_STATUS_FAILED: return CopyStatus::Failed;
        case QUEST_STATUS_COMPLETE: return CopyStatus::Complete;
        default: return CopyStatus::Missing;
    }
}
}

void OnBotRewarded(Player* bot, std::uint32_t questId)
{
    if (!sPlayerbotAIConfig.questsWithPlayer || !sPlayerbotAIConfig.syncQuestForPlayer)
        return;

    ObjectGuid const guid = bot->GetGUID();
    auto& mgr = BotMgr::Instance();
    if (!mgr.IsOwnedBot(guid) || !mgr.HasBrain(guid))
        return;

    ObjectGuid const owner = mgr.MasterOf(guid);
    Player* commander = ObjectAccessor::FindPlayer(owner);
    if (CanQuestTogether(commander, bot) && ShouldCompletePlayerCopy(StatusOf(commander, questId), true))
        pendingRewards[guid].emplace(owner, questId);
}

void Update(PlayerbotAI* ai)
{
    if (!sPlayerbotAIConfig.questsWithPlayer || !sPlayerbotAIConfig.syncQuestForPlayer)
        return;

    Player* const bot = ai->GetBot();
    auto pending = pendingRewards.extract(bot->GetGUID());
    if (pending.empty())
        return;

    for (auto const& [owner, questId] : pending.mapped())
    {
        Player* commander = ObjectAccessor::FindPlayer(owner);
        if (CanQuestTogether(commander, bot) && ShouldCompletePlayerCopy(StatusOf(commander, questId), true) &&
            sObjectMgr->GetQuestTemplate(questId))
            commander->CompleteQuest(questId);
    }
}

void ForgetBot(ObjectGuid const& bot)
{
    pendingRewards.erase(bot);
}
}
