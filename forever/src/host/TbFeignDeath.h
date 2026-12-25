#pragma once

// The core facts behind the one Feign Death check
// (runtime/policy/class/HunterFeignDeathPolicy.h).

#include "Creature.h"
#include "Player.h"
#include "ThreatManager.h"
#include "runtime/policy/class/HunterFeignDeathPolicy.h"

#include <vector>

namespace TortoiseBots
{

// Whether `hunter` may feign death without ending a fight: every enemy that has
// him on its threat list keeps a living member of his group, or a pet of one or
// of his own, on it.
inline bool FeignDeathKeepsFight(Player* hunter)
{
    std::vector<uint32_t> holders;
    for (auto const& [guid, mine] : hunter->GetThreatManager().GetThreatenedByMeList())
    {
        // An offline entry of his, or an enemy that sees through the feign: it changes nothing there.
        Creature* const enemy = mine->GetOwner();
        if (!mine->IsAvailable() || !enemy->IsAlive() || enemy->IsIgnoringFeignDeath())
            continue;
        std::vector<FeignThreatEntry> list;
        for (ThreatReference const* ref : enemy->GetThreatManager().GetUnsortedThreatList())
        {
            Unit* const unit = ref->GetVictim();
            Player* const owner = unit->GetCharmerOrOwnerPlayerOrPlayerItself();
            FeignThreatEntry entry;
            entry.self = unit == hunter;
            entry.partySide = owner && !unit->IsTotem() && hunter->IsInSameRaidWith(owner);
            entry.alive = unit->IsAlive();
            entry.available = ref->IsAvailable();
            entry.feigning = unit->HasAuraType(SPELL_AURA_FEIGN_DEATH);
            list.push_back(entry);
        }
        holders.push_back(HunterFeignHolders(list));
    }
    return HunterFeignDeathAllowed(holders);
}

} // namespace TortoiseBots
