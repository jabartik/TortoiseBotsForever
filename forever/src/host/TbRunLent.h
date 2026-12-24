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

// True: `bot` has a lent stack of this item entry in its bags. `rations` false: a run's loan only.
inline bool HoldsLent(Player* bot, std::uint32_t item, bool rations = true)
{
    if (RunGivenItems::All().empty() || !bot || !item)
        return false;
    for (std::uint64_t guid : RunGivenItems::GuidsOf(bot->GetGUID().GetCounter(), item))
        if ((rations || !RunGivenItems::IsRation(guid)) && bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guid)))
            return true;
    return false;
}

// A free ration never counts toward a craft or a quest. True: `bot` holds one of `item` and has fewer than `need` of its
// own. With enough of its own the free stacks are thrown out, so that the core's take by entry finds only the own ones.
inline bool ShortWithoutRations(Player* bot, std::uint32_t item, std::uint32_t need)
{
    std::uint32_t rations = 0;
    for (std::uint64_t guid : RunGivenItems::GuidsOf(bot->GetGUID().GetCounter(), item))
        if (RunGivenItems::IsRation(guid))
            if (Item* stack = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guid)))
                rations += stack->GetCount();
    if (!rations)
        return false;
    if (bot->GetItemCount(item, false) < rations + need)
        return true;
    DropRations(bot, item);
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

// True: rewarding or dropping this quest would take an item a run lent the bot (the core takes quest items by entry). Free
// rations are no loan here: HandsInRation judges a hand-in.
inline bool HandsInLent(Player* bot, Quest const* quest)
{
    if (RunGivenItems::All().empty() || !bot || !quest)
        return false;
    for (QuestObjective const& objective : quest->GetObjectives())
        if (objective.Type == QUEST_OBJECTIVE_ITEM && objective.ObjectID > 0 && HoldsLent(bot, std::uint32_t(objective.ObjectID), false))
            return true;
    // Drop items too, also where the core would keep them: strict on purpose, it only waits until the loan is back.
    for (std::uint32_t i = 0; i < QUEST_ITEM_DROP_COUNT; ++i)
        if (HoldsLent(bot, quest->ItemDrop[i], false))
            return true;
    return HoldsLent(bot, quest->GetSrcItemId(), false);
}

// True: handing this quest in would need a free ration the bot holds: it has too few of its own.
inline bool HandsInRation(Player* bot, Quest const* quest)
{
    if (RunGivenItems::All().empty() || !bot || !quest)
        return false;
    for (QuestObjective const& objective : quest->GetObjectives())
        if (objective.Type == QUEST_OBJECTIVE_ITEM && objective.ObjectID > 0 &&
            ShortWithoutRations(bot, std::uint32_t(objective.ObjectID), objective.Amount > 1 ? std::uint32_t(objective.Amount) : 1u))
            return true;
    return false;
}

// True: the cast would work on a lent item (`target`, for a spell cast on an item), or would take as a reagent an entry
// the bot holds lent (the core takes reagents by entry, so it could take the lent stack), or needs a free ration as one.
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
        if (spell->Reagent[i] > 0 && (HoldsLent(bot, std::uint32_t(spell->Reagent[i]), false) ||
                ShortWithoutRations(bot, std::uint32_t(spell->Reagent[i]), std::uint32_t(spell->ReagentCount[i]))))
            return true;
    return false;
}
} // namespace TortoiseBots
