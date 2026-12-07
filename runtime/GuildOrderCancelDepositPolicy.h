#pragma once

// Final-deposit rule for cancelled guild orders: when a cancel (or a parent
// ending) removes a row whose bot already holds the order's items, the bot
// deposits those items through the normal delivery path instead of keeping
// them in its bags. Docs promise it for a plain parent order too ("a cancelled
// order hands over what it carries at once"), not only for a child past its
// quota. Header-only and free of core/database types on purpose: exercised
// standalone in tools/test_guild_order_cancel_deposit_policy.cpp. The store
// feeds this header the row facts it already holds under its lock.
#include <cstdint>

#include "GuildOrderContract.h"

namespace TortoiseBots
{
namespace GuildOrders
{

// Any cancelled row that still carries some of its item detaches into a final
// delivery: the stock goes out by mail from where the bot stands, so a
// cancelled farm order cannot strand what it gathered. The delivery drain
// re-checks the live bot, guild and banker before every pass, so the
// stranded-deposit edge below (and not the predicate) covers an unreachable
// banker: the state machine retries.
inline bool CancelledChildDeposits(OrderState state, OrderReason reason, uint32_t /*delivered*/,
    uint32_t bagCount, uint32_t /*mailboxCount*/, uint32_t amount)
{
    if (state == OrderState::Delivering)
        return true;
    if (state != OrderState::Working || amount == 0)
        return false;
    if (reason == OrderReason::Grouped)
        return false;
    // Mailbox items still need a pickup leg the cancelled row no longer runs,
    // so only bags count: the bank deposit cannot take them by mail.
    return bagCount != 0;
}

// A cancelled row whose stock is still being handed over is not a free bot:
// its delivery owns the work and the travel target until the bags are empty.
// The row keeps cancelled set, so the order list does not show it as a new
// order, but the tick and the pool must still let it run.
inline bool CancelledDeliveryRuns(bool cancelled, OrderState state)
{
    return cancelled && state == OrderState::Delivering;
}

// The cancelled row's final delivery is over with the items it carried: the
// cancelled quota is gone, so `delivered < amount` is never a reason to go
// back to work. The row is removed instead of parked as a finished order.
inline bool CancelledDeliveryDone(uint32_t carriedBags)
{
    return carriedBags == 0;
}

// A give refused before it created a row has nothing to show for itself: the
// bot's old terminal row (last round's cant/done) is stale and would make the
// addon paint that result against the refused give. A refund stub or a stocked
// keep watch is not stale: both still carry guild value.
inline bool RefusedGiveForgetsRow(bool cancelled, uint32_t guildGoldHeld, OrderState state)
{
    return !cancelled && guildGoldHeld == 0 && IsTerminal(state);
}

} // namespace GuildOrders
} // namespace TortoiseBots
