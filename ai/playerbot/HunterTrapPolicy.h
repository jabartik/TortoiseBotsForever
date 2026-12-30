#pragma once

#include "HunterTrapPolicyPure.h"
#include "Map.h"
#include "Player.h"

namespace ai
{
    inline bool ExplosiveTrapHeld(Player const* bot, uint32 spellId)
    {
        bool const grouped = bot->GetGroup() != nullptr;
        Map const* const map = grouped && IsExplosiveTrapRank(spellId) ? bot->FindMap() : nullptr;
        return ExplosiveTrapHeld(spellId, grouped, map && map->IsDungeon(), map && map->IsRaid());
    }
}
