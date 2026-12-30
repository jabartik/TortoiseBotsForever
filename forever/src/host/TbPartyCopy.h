// The copy of the dungeon a party stands in, written down where the core does not: Group::Create takes the leader's copy over
// (TrySetOwningGroup) but records no recent instance, so a member of a party formed inside (bots added again after a relog, a
// friend invited) who walks out and in again is given a new copy while the others stay in the old one.
#pragma once

#include "host/TbEngineMapPure.h"

#include "Group.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "WorldSession.h"

namespace TortoiseBots
{
// `inside`: the member whose copy is the party's (the leader, or a run's lead bot). Only a copy this party owns, only for a party
// with a real player online (a bot party with a parked commander is left as it was). The core's own call on the same record
// (MapManager::CreateMap); a reset erases it as before. World thread.
inline void RememberPartyCopy(Group* group, Player* inside)
{
    if (!group || group->isBGGroup() || group->isBFGroup() || !inside || !inside->IsInWorld() || inside->GetGroup() != group)
        return;
    InstanceMap* const map = inside->GetMap()->ToInstanceMap();
    if (!map)
        return;
    bool hasPlayer = false;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* const member = ObjectAccessor::FindConnectedPlayer(slot.guid);
        hasPlayer = hasPlayer || (member && !member->GetSession()->IsBot());
    }
    if (!RemembersCopy(hasPlayer, map->GetOwningGroup() == group, map->GetInstanceId(), group->GetRecentInstanceId(map->GetId())))
        return;
    group->SetRecentInstance(map->GetId(), group->GetRecentInstanceOwner(map->GetId()), map->GetInstanceId());
}
}
