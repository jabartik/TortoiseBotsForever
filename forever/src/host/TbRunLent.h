// A dungeon run's lent item (runtime/RunGivenItemRegistry.h) is never spent or converted by a bot's upkeep or crafting:
// what that would make is an ordinary item the bot keeps. Every cast the module chooses asks here first. Using a lent
// item itself (a potion, a plan's quest item) is what it is lent for and is not asked here.
#pragma once

#include "runtime/RunGivenItemRegistry.h"

#include "Item.h"
#include "Player.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

namespace TortoiseBots
{
// True: the cast would work on a lent item (`target`, for a spell cast on an item), or would take as a reagent an entry
// the bot holds lent (the core takes reagents by entry, so it could take the lent stack).
inline bool SpendsLentItem(Player* bot, std::uint32_t spellId, Item const* target)
{
    if (RunGivenItems::All().empty() || !bot)
        return false;
    SpellInfo const* spell = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (!spell)
        return false;
    if (target && (spell->Targets & TARGET_FLAG_ITEM) && RunGivenItems::Has(target->GetGUID().GetCounter()))
        return true;
    for (std::uint32_t i = 0; i < MAX_SPELL_REAGENTS; ++i)
        if (spell->Reagent[i] > 0 && RunGivenItems::HoldsEntry(bot->GetGUID().GetCounter(), std::uint32_t(spell->Reagent[i])))
            return true;
    return false;
}
} // namespace TortoiseBots
