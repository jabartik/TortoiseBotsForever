#include "host/TbHireLootTurn.h"
class PlayerbotAI;
#include "playerbot/PlayerbotAIConfig.h"
#include "runtime/HireLifecycle.h"
#include "runtime/WorldThreadQueue.h"
#include <tuple>

static TortoiseBots::WorldThreadQueue<std::tuple<uint32, uint32, ObjectGuid>> hireLootTurns{SIZE_MAX};
void tbhost::loot::QueueHireLootTurn(Creature const* corpse)
{
    if (corpse && !corpse->GetTapList().empty())
        hireLootTurns.Enqueue(0, {corpse->GetMapId(), corpse->GetInstanceId(), corpse->GetGUID()});
}
void tbhost::loot::ReleaseHireLootTurns()
{
    hireLootTurns.Drain([](uint64, auto const& source) {
        auto const& [mapId, instanceId, guid] = source;
        Map* map = sMapMgr->FindMap(mapId, instanceId);
        Creature* corpse = map ? map->GetCreature(guid) : nullptr;
        if (!corpse || corpse->IsAlive() || sPlayerbotAIConfig.hireLoot)
            return;
        for (ObjectGuid const& tapperGuid : corpse->GetTapList())
        {
            Player* tapper = ObjectAccessor::GetPlayer(*corpse, tapperGuid);
            Loot* loot = tapper ? corpse->GetLootForPlayer(tapper) : nullptr;
            if (!loot || loot->loot_type != LOOT_CORPSE || loot->GetLootMethod() != GROUP_LOOT ||
                loot->isLooted() || loot->roundRobinPlayer.IsEmpty())
                continue;
            Player* looter = ObjectAccessor::GetPlayer(*corpse, loot->roundRobinPlayer);
            if (looter && looter->GetSession() && TortoiseBots::HireLifecycle::Instance().IsHired(looter->GetGUID()))
                looter->GetSession()->DoLootRelease(loot);
            break;
        }
    });
}
