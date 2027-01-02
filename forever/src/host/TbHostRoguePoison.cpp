#include "playerbot/playerbot.h"
#include "host/run/TbRunGiveItems.h"

bool PlayerbotAI::PoolPoisonSupplies() const
{
    return sRandomBotFacade.IsRandomBot(bot) && HasCheat(BotCheatMask::item);
}

bool PlayerbotAI::PoolPoisonDue(Item const* weapon) const
{
    ItemTemplate const* proto = weapon ? weapon->GetTemplate() : nullptr;
    // A ranged auto-repeat spell can still be set after combat ends.
    return proto && proto->GetClass() == ITEM_CLASS_WEAPON &&
        !bot->IsInCombat() && !bot->IsNonMeleeSpellCast(false, false, true) &&
        !weapon->GetEnchantmentId(IMBUE_ENCHANTMENT_SLOT) && !weapon->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT) &&
        (!poolPoisonFailedAt || WorldTimer::getMSTime() - poolPoisonFailedAt >= 60000);
}

Item* PlayerbotAI::StockPoolPoison(uint32 itemId, uint8 weaponSlot)
{
    if (!PoolPoisonDue(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, weaponSlot)))
        return nullptr;
    if (Item* poison = bot->GetItemByEntry(itemId, ItemSearchLocation::Inventory))
        return poison;
    using namespace TortoiseBots;
    for (uint64 guid : RunGivenItems::GuidsOfBot(bot->GetGUID().GetCounter()))
        if (RunGivenItems::All().at(guid).kind == RunGivenItems::Kind::CheatPoison)
        {
            if (Item* old = bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guid)))
                bot->DestroyItem(old->GetBagSlot(), old->GetSlot(), true);
            RunGivenItems::Remove(guid);
            break;
        }
    uint64 const guid = run::GiveRunItem(bot, itemId, 1, 0, RunGivenItems::Kind::CheatPoison);
    poolPoisonFailedAt = guid ? 0 : WorldTimer::getMSTime();
    return guid ? bot->GetItemByGuid(ObjectGuid::Create<HighGuid::Item>(guid)) : nullptr;
}
