#pragma once

#include "Map.h"
#include "Player.h"

namespace ai
{
    inline bool ExplosiveTrapHeld(Player const* bot, uint32 spellId)
    {
        // These ranks lay the trap. Until the core is fixed, the blast cast by the trap itself can hit allies.
        if ((spellId != 13813 && spellId != 14316 && spellId != 14317) || !bot->GetGroup())
            return false;

        Map const* const map = bot->FindMap();
        return map && (map->IsDungeon() || map->IsRaid());
    }
}
