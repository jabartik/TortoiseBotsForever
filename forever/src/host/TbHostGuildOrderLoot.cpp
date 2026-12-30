// The loot stack's bridge to the guild order store: a node or skinnable corpse
// it could not queue for lack of bag room tells the bot's Working order to hand
// in what it is already carrying. The store itself is in TbHostGuildOrders.cpp;
// this file keeps the engine header out of that translation unit.
#include "host/TbSavedCharKey.h"
#include "host/TbHostGuildOrders.h"

#include "playerbot/GuildOrderSources.h"

#include "Player.h"

using TortoiseBots::charrows::SavedKey;

namespace ai
{
void NoteGuildOrderBagsFull(Player* bot)
{
    if (!bot || !bot->GetGuildId())
        return;

    auto const key = SavedKey(bot->GetGUID().GetCounter());
    if (!key)
        return;
    uint32_t const botGuidLow = *key;
    std::optional<TortoiseBots::GuildOrders::OrderRecord> const record =
        tbhost::guild_orders::FindOrder(botGuidLow);
    if (!record || record->state != TortoiseBots::GuildOrders::OrderState::Working || !record->itemId)
        return;
    // Nothing to hand in: the order tick's own room-making pass decides what
    // to do with a full-bag bot holding none of the item.
    if (tbhost::guild_orders::BotBagItemCount(bot, record->itemId) == 0)
        return;

    tbhost::guild_orders::NoteBagsFull(botGuidLow);
}
} // namespace ai
