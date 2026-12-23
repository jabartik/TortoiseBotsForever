#pragma once

// Notes what a player hands a bot (runtime/PlayerGivenItemRegistry.h): call NoteTradeOffer right before the bot accepts a trade
// window and Note before it takes a mail attachment.

#include "TbBotMgr.h"
#include "host/TbBackpackSlots.h"
#include "runtime/PlayerGivenItemRegistry.h"

#include "Bag.h"
#include "Item.h"
#include "Player.h"
#include "TradeData.h"

namespace tbhost
{
namespace playergiven
{
// The item's entry for this bot and its GUID, and the GUIDs of the bot's own stacks of that entry: a given stack can merge into
// one of them, and the merged stack can then leave this bot.
inline void Note(Player* bot, Item* item)
{
    if (!bot || !item)
        return;
    uint32 const botLow = uint32(bot->GetGUID().GetCounter());
    auto add = [botLow, item](Item* stack)
    {
        TortoiseBots::PlayerGivenItems::Add(botLow, item->GetEntry(), uint32(stack->GetGUID().GetCounter()));
    };
    add(item);
    auto note = [item, &add](Item* held)
    {
        if (held && held->GetEntry() == item->GetEntry())
            add(held);
    };
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < TortoiseBots::BackpackSlotEnd(bot); ++slot)
        note(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
    for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
        if (Bag* bag = bot->GetBagByPos(bagSlot))
            for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                note(bag->GetItemByPos(slot));
}

// Every item a real player has put in the bot's open trade window.
inline void NoteTradeOffer(Player* bot)
{
    TradeData* mine = bot ? bot->GetTradeData() : nullptr;
    Player* trader = mine ? mine->GetTrader() : nullptr;
    if (!trader || TortoiseBots::BotMgr::Instance().IsBot(trader->GetGUID()))
        return;
    TradeData* theirs = trader->GetTradeData();
    if (!theirs)
        return;
    for (uint8 offered = 0; offered < TRADE_SLOT_TRADED_COUNT; ++offered)
        Note(bot, theirs->GetItem(TradeSlots(offered)));
}
}
}
