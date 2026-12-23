#pragma once

#include "Creature.h"
#include "playerbot/DungeonPlanMgr.h"
#include "playerbot/DungeonPlanPolicy.h"

// Whether a creature is a boss of its instance.
//
// Creature::IsDungeonBoss() cannot say: it answers false for every creature. The world data sets the dungeon-boss flag
// in creature_template.flags_extra, and the core strips it again at load (CREATURE_FLAG_EXTRA_DB_ALLOWED leaves it
// out). What we know instead: the boss rank (world and raid bosses), and our own boss list, the `ai_dungeon_boss` rows
// plus the boss steps of the dungeon plans. A boss in neither reads as no boss.
namespace ai
{
    inline bool IsInstanceBoss(Creature const* creature)
    {
        return creature && (creature->isWorldBoss() ||
            DungeonPlanSnapshot()->IsBossEntry(creature->GetMapId(), creature->GetEntry()));
    }
}
