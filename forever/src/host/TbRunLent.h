// A dungeon run's lent item (runtime/RunGivenItemRegistry.h) is never spent, converted or thrown out by the module: not
// by a bot's upkeep, crafting, questing or bag cleanup. Using a lent item itself (a potion, a plan's quest item) is what
// it is lent for and is not asked here. A lent stack counts as held only while it is in the bot's bags: the registry
// also keeps the record of one that is used up, until the run takes back.
#pragma once

#include "runtime/RunGivenItemRegistry.h"

#include "Item.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "QuestDef.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

#include <vector>

namespace TortoiseBots
{
// Throws out the bot's free ration stacks of `item` (they are worth nothing and are stocked again) and returns how many units went.
inline std::uint32_t DropRations(Player* bot, std::uint32_t item)
{
    std::uint32_t gone = 0;
    for (std::uint64_t guid : RunGivenItems::GuidsOf(bot->GetGUID().GetCounter(), item))
    {
        if (!RunGivenItems::IsRation(guid))
            continue;
        if (Item* stack = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guid)))
        {
            gone += stack->GetCount();
            bot->DestroyItem(stack->GetBagSlot(), stack->GetSlot(), true);
        }
        RunGivenItems::All().erase(guid);
    }
    return gone;
}

// True: `bot` has a lent stack of this item entry in its bags.
inline bool HoldsLent(Player* bot, std::uint32_t item)
{
    if (RunGivenItems::All().empty() || !bot || !item)
        return false;
    for (std::uint64_t guid : RunGivenItems::GuidsOf(bot->GetGUID().GetCounter(), item))
        if (bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guid)))
            return true;
    return false;
}

// Destroys up to `count` of `item` from the bot's own stacks, never from a lent one (the core's take by entry would
// take whichever stack comes first). Returns how many went.
inline std::uint32_t DestroyOwnItems(Player* bot, std::uint32_t item, std::uint32_t count, bool unequipCheck = false)
{
    if (!bot || !count)
        return 0;
    if (!HoldsLent(bot, item))
        return bot->DestroyItemCount(item, count, true, unequipCheck);
    std::vector<Item*> own;
    bot->ForEachItem(ItemSearchLocation::Inventory, [&](Item* stack)
    {
        if (stack && stack->GetEntry() == item && !RunGivenItems::Has(stack->GetGUID().GetCounter()))
            own.push_back(stack);
        return ItemSearchCallbackResult::Continue;
    });
    std::uint32_t left = count;
    for (Item* stack : own)
        if (left)
            bot->DestroyItemCount(stack, left, true);
    return count - left;
}

// True: rewarding or dropping this quest would take an item the bot holds lent (the core takes quest items by entry).
inline bool HandsInLent(Player* bot, Quest const* quest)
{
    if (RunGivenItems::All().empty() || !bot || !quest)
        return false;
    for (QuestObjective const& objective : quest->GetObjectives())
        if (objective.Type == QUEST_OBJECTIVE_ITEM && objective.ObjectID > 0 && HoldsLent(bot, std::uint32_t(objective.ObjectID)))
            return true;
    // Drop items too, also where the core would keep them: strict on purpose, it only waits until the loan is back.
    for (std::uint32_t i = 0; i < QUEST_ITEM_DROP_COUNT; ++i)
        if (HoldsLent(bot, quest->ItemDrop[i]))
            return true;
    return HoldsLent(bot, quest->GetSrcItemId());
}

// True: the cast would work on a lent item (`target`, for a spell cast on an item), or would take as a reagent an entry
// the bot holds lent (the core takes reagents by entry, so it could take the lent stack).
inline bool SpendsLentItem(Player* bot, std::uint32_t spellId, Item const* target)
{
    if (RunGivenItems::All().empty() || !bot)
        return false;
    SpellInfo const* spell = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (!spell)
        return false;
    // A free ration may be the target (feeding a pet): no spell makes anything of food.
    if (target && (spell->Targets & TARGET_FLAG_ITEM) && RunGivenItems::Has(target->GetGUID().GetCounter()) &&
        !RunGivenItems::IsRation(target->GetGUID().GetCounter()))
        return true;
    for (std::uint32_t i = 0; i < MAX_SPELL_REAGENTS; ++i)
        if (spell->Reagent[i] > 0 && HoldsLent(bot, std::uint32_t(spell->Reagent[i])))
            return true;
    return false;
}
} // namespace TortoiseBots
