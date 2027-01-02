#include "host/TbHostSocial.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/policy/world/FreeSocialPolicy.h"
#include "runtime/AltBotService.h"
#include "runtime/BotActivityLease.h"
#include "runtime/BotManager.h"
#include "runtime/CommandedGroupQuery.h"
#include "runtime/HireLifecycle.h"
#include "runtime/PlayerbotAIStorage.h"
#include "TbBotMgr.h"

#include "Group.h"
#include "ObjectAccessor.h"
#include "PartyPackets.h"
#include "Player.h"
#include "WorldSession.h"
#include "WorldPacket.h"

#include <cstdint>
#include <unordered_map>
#include <utility>

namespace tbhost
{
namespace social
{
namespace
{
struct SeenParty
{
    ObjectGuid group;
    ObjectGuid master;
};

std::unordered_map<std::uint32_t, SeenParty>& Seen()
{
    static std::unordered_map<std::uint32_t, SeenParty> seen;
    return seen;
}

// #1154: whether the party's end gives this bot back the free life its master binding took. The host owns the facts the
// pure rule weighs: an owner's alt, a hire, a commanded bot and a dungeon crew have their own release paths.
bool GiveBackFreeLife(Player* bot, ObjectGuid guid, bool ownedBot, bool hired, bool dungeonCrew)
{
    return ai::social::ReturnsToFreeLife(TortoiseBots::BotMgr::Instance().FreeLifeEndedByMaster(guid), ownedBot, hired,
        TortoiseBots::BotCommands::IsInCommandedGroup(bot), dungeonCrew);
}

// The same cleanup the engine's LeaveGroupAction runs for a free bot: forget the durable master, drop the fill role and
// rebuild the leisure kit from a clean slate (LeaveGroupNow leaves through the core handler first). A bot whose binding
// ended its free life gets that free life back, rebuilt as the free kit.
void ForgetMasterNow(Player* bot, bool backToFree)
{
    PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot);
    // The fill role was the party's: it goes before any rebuild, or ResetStrategies would add the role strategy again.
    if (ai)
        ai->SetForcedRole(0);

    if (backToFree)
    {
        if (ai)
            ai->Reset(true);
        TortoiseBots::BotMgr::Instance().ReturnToFreeKit(bot->GetGUID());
        if (ai)
            ai->Reset();
    }
    else
    {
        TortoiseBots::BotManager::Instance().ClearBotMaster(bot->GetGUID());
        if (ai)
        {
            ai->Reset(true);
            ai->ResetStrategies();
            ai->Reset();
        }
    }
    bot->StopMoving();
}

void LeaveGroupNow(Player* bot, bool backToFree)
{
    WorldPacket raw(CMSG_LEAVE_GROUP);
    WorldPackets::Party::LeaveGroup packet(std::move(raw));
    bot->GetSession()->HandleLeaveGroupOpcode(packet);
    ForgetMasterNow(bot, backToFree);
}
} // namespace

uint32_t PartyMasterOwnerAccount(Player* bot, Group const& group)
{
    auto const& bots = TortoiseBots::BotMgr::Instance();
    ObjectGuid const guid = bot->GetGUID();
    return !bots.IsOwnedBot(guid) || bots.IsFreeBot(guid) || group.IsLeader(guid) || bot->InBattleground() ||
        TortoiseBots::HireLifecycle::Instance().IsHired(guid) || TortoiseBots::BotCommands::IsInCommandedGroup(bot) ||
        !TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot).IsEmpty() ? 0 : bots.OwnerBnetOf(guid);
}
void Tick(Player* bot, bool ownedBot)
{
    if (!bot || !bot->IsInWorld())
        return;

    ObjectGuid const guid = bot->GetGUID();
    std::uint32_t const key = guid.GetCounter();

    Group* group = bot->GetGroup();
    if (!group)
    {
        // #1154: the party ended under the bot (a party of two left or disbanded): the leave above never sees it, as
        // there is no group left to compare.
        auto const it = Seen().find(key);
        bool const hadPartyWithMaster = it != Seen().end() && !it->second.master.IsEmpty();
        Seen().erase(key);
        bool const hired = TortoiseBots::HireLifecycle::Instance().IsHired(guid);
        bool const dungeonCrew = TortoiseBots::BotActivityLeaseManager::Instance().GetActivity(key) ==
            TortoiseBots::BotActivity::Dungeon;
        if (ai::social::FreeBotPartyEnded(hadPartyWithMaster, false, ownedBot, hired, dungeonCrew))
            ForgetMasterNow(bot, GiveBackFreeLife(bot, guid, ownedBot, hired, dungeonCrew));
        return;
    }

    ObjectGuid const groupGuid = group->GetGUID();
    ObjectGuid const master = TortoiseBots::BotMgr::Instance().MasterOf(guid);
    if (uint32 const ownerBnet = master.IsEmpty() && ownedBot ? TortoiseBots::BotMgr::Instance().OwnerBnetOf(guid) : 0;
        ownerBnet && !TortoiseBots::BotCommands::IsInCommandedGroup(bot))
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (Player* owner = ObjectAccessor::FindPlayer(slot.guid);
                owner && owner->IsInWorld() && HasNetworkTransportCompat(owner->GetSession()) &&
                owner->GetSession()->GetBattlenetAccountId() == ownerBnet &&
                TortoiseBots::BotManager::Instance().BindBotMaster(guid, slot.guid))
                return;

    SeenParty& record = Seen()[key];
    if (record.group != groupGuid)
    {
        record.group = groupGuid;
        record.master = master;
        return;
    }

    // The master this bot had in this party is gone from it: the bot leaves with him, not after the next member.
    bool const masterLeft = !record.master.IsEmpty() && !group->IsMember(record.master);
    bool const hired = TortoiseBots::HireLifecycle::Instance().IsHired(guid);
    bool const commanded = TortoiseBots::BotCommands::IsInCommandedGroup(bot);
    bool const dungeonCrew = TortoiseBots::BotActivityLeaseManager::Instance().GetActivity(key) ==
        TortoiseBots::BotActivity::Dungeon;

    if (ai::social::LeavesWithMaster(masterLeft, true, hired, commanded, dungeonCrew))
    {
        if (ownedBot && !TortoiseBots::AltBotService::Instance().IsAutonomous(guid))
            ForgetMasterNow(bot, false);
        else
            LeaveGroupNow(bot, GiveBackFreeLife(bot, guid, ownedBot, hired, dungeonCrew));
        Seen().erase(key);
        return;
    }

    if (!master.IsEmpty())
        record.master = master;
}

void ForgetBot(ObjectGuid guid)
{
    if (!guid.IsEmpty())
        Seen().erase(guid.GetCounter());
}

} // namespace social
} // namespace tbhost
