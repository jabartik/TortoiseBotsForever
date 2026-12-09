#pragma once

// Delivery rule for guild orders: what happens after the bot worked the
// amount (or its bags filled up). Header-only and free of core/database
// types on purpose: exercised standalone in tools/test_guild_order_delivery_policy.cpp.
// The bank/mail code feeds this header plain counters it already keeps.
#include <cstddef>
#include <cstdint>
#include "GuildOrderContract.h"

namespace TortoiseBots
{
namespace GuildOrders
{

// ForeverCore numbers guild bank tabs from 0 (`SwapItemsWithInventory` refuses
// tabId >= the purchased tab count) and allows up to GUILD_BANK_MAX_TABS (8).
// The drain tried the first five (Turtle's count), so a guild's sixth to
// eighth tabs were never tried.
inline constexpr uint8_t kDeliveryFirstTab = 0;
inline constexpr uint8_t kDeliveryTabCount = 8;

// A save running on the bank refuses everything for a moment. The drain
// runs one pass per world tick and counts consecutive passes that moved
// nothing; only after that many passes is the bank treated as refused
// and the leftovers mailed.
inline constexpr uint32_t kDeliveryBankRetries = 3;

// Tab indices the deposit loop tries, in order.
inline uint8_t DeliveryTabAt(size_t index) { return uint8_t(kDeliveryFirstTab + index); }

// Consecutive no-move passes before the bank counts as refused.
inline bool BankRefused(uint32_t emptyPasses) { return emptyPasses >= kDeliveryBankRetries; }

// What the order still needs. The drain moves whole stacks until delivered
// reaches amount, smallest stacks first, then stops; overshoot is at most
// one stack and surplus stacks past the quota stay in the bags.
inline uint32_t DeliveryNeeded(uint32_t delivered, uint32_t amount)
{
    return delivered >= amount ? 0 : amount - delivered;
}

// Whether another whole stack may move: only while the quota is unmet.
inline bool DeliveryMovesOn(uint32_t delivered, uint32_t amount)
{
    return delivered < amount;
}

// Index of the smallest stack (first wins ties), or count when empty.
inline size_t SmallestStackAt(uint32_t const* counts, size_t stackCount)
{
    size_t best = stackCount;
    for (size_t i = 0; i < stackCount; ++i)
        if (best == stackCount || counts[i] < counts[best])
            best = i;
    return best;
}

// State the order lands in after a delivery attempt. The bank may take a
// few more than ordered (a partial stack fills up in the bank), a partial
// (bags-full) delivery sends the bot back to its farm zone, and an order
// nothing could move at all (no bank, no receiver) ends stuck.
enum class DeliveryOutcome : uint8_t
{
    Done,        // amount reached, everything in the bank
    Mailed,      // amount reached, at least one stack mailed
    BackToWork,  // partial delivery: keep working
    Stuck,       // nothing moved and nothing can: cant / stuck
};

// Whether the delivery ends after this pass: the quota is reached, the
// bank refused after retries, or the bot holds no more of the order item.
// Empty bags end it at once: the bank action only re-queues while the bot
// carries the item, so waiting for refused passes would idle instead.
inline bool DeliveryFinished(uint32_t emptyPasses, uint32_t carried, uint32_t delivered, uint32_t amount)
{
    return delivered >= amount || BankRefused(emptyPasses) || carried == 0;
}

// movedThisDelivery covers the whole delivery, not just this pass: the
// last stack may have moved in an earlier pass.
inline DeliveryOutcome ClassifyDelivery(uint32_t delivered, uint32_t amount, bool mailedAny, bool movedThisDelivery)
{
    if (delivered >= amount)
        return mailedAny ? DeliveryOutcome::Mailed : DeliveryOutcome::Done;
    if (!movedThisDelivery)
        return DeliveryOutcome::Stuck;
    return DeliveryOutcome::BackToWork;
}

// The delivery walk is the engine's travel target, and that clock is twice
// the straight-line walk. Fights, deaths and the flight-master staging make a
// real trip take longer, so a target that runs out mid-walk is not a failed
// point: the leg re-arms its own point. Only a point the engine dropped after
// its failed-move budget proved it cannot walk is spent and the next
// candidate taken.
enum class DeliveryTripAction : uint8_t
{
    Keep,    // the target is still ours and walking
    ReArm,   // set the same point again, a fresh travel clock
    Spend,   // the point is done: take the next candidate
};

// Whether the current delivery point is being walked, re-armed or spent.
// `samePoint`: the travel target still holds the leg's own destination.
// `targetActive`: its status is ready, travelling or working (not expired,
// cooling down, preparing or none).
// `nullDestination`: the engine cleared the target (its failed-move budget).
inline DeliveryTripAction DeliveryTripStep(bool samePoint, bool targetActive, bool nullDestination)
{
    // Our own point stays the walk while the bot is on the order: a stop for
    // a fight, a death or a stray errand only ran the clock out, and taking
    // another candidate there walks the bot away from the nearest point.
    if (samePoint)
        return targetActive ? DeliveryTripAction::Keep : DeliveryTripAction::ReArm;
    // A target the engine cleared after its failed-move budget is a point it
    // proved it cannot walk: spend it.
    if (!targetActive && nullDestination)
        return DeliveryTripAction::Spend;
    // Another purpose's pick holds the engine target: take ours back.
    return DeliveryTripAction::ReArm;
}

// A delivery walk that keeps fighting or dying at the same place never
// reaches the box: after this long WITHOUT getting closer to the current
// point the leg stops walking and hands the stock over from where the bot
// stands (instant mail needs no mailbox). A normal delivery walk closes the
// distance well inside it, even when a fight or a death interrupts it.
inline constexpr uint32_t kDeliveryWalkStallSeconds = 8 * 60;

// How much closer a tick must bring the bot before the walk clock restarts.
// The donor's hand-in trip uses the same shape (HandInTripProgressed): a walk
// that is fighting its way across a zone still arrives, and only a bot that
// stops closing the gap falls back.
inline constexpr float kDeliveryProgressYd = 10.0f;

// True when this tick is the first measurement or closed the gap by at least
// kDeliveryProgressYd. `bestDistanceYd` is the closest this walk has come.
inline bool DeliveryWalkProgressed(float& bestDistanceYd, float nowDistanceYd)
{
    if (bestDistanceYd < 0.0f)
    {
        bestDistanceYd = nowDistanceYd;
        return true;
    }
    if (nowDistanceYd + kDeliveryProgressYd >= bestDistanceYd)
        return false;
    bestDistanceYd = nowDistanceYd;
    return true;
}

inline bool DeliveryWalkStalled(uint32_t secondsWithoutProgress)
{
    return secondsWithoutProgress >= kDeliveryWalkStallSeconds;
}

// The no-progress clock restarts on every stretch that closes the gap, so a
// bot that keeps fighting or reviving around one point never reaches the
// stall bound. The whole walk is bounded too: a delivery that has taken this
// long has failed whatever the per-point clock says, and the stock is mailed
// from where the bot stands (instant mail needs no mailbox).
inline constexpr uint32_t kDeliveryWalkCapSeconds = 15 * 60;

inline bool DeliveryWalkExpired(uint32_t walkedSeconds)
{
    return walkedSeconds >= kDeliveryWalkCapSeconds;
}

// While the walk runs, the row is touched at this interval: the trip itself
// keeps no per-tick row write, so the order row would otherwise look dead to
// the order window and a restart for the whole walk.
inline constexpr uint32_t kDeliveryRowWriteSeconds = 60;

inline bool DeliveryRowWriteDue(uint32_t lastWriteMs, uint32_t nowMs)
{
    return !lastWriteMs || nowMs - lastWriteMs >= kDeliveryRowWriteSeconds * 1000;
}

// A delivery walk that keeps dying on the road is the farm approach rule on
// the delivery leg: a death since the walk last changed is a verdict on the
// way it travels, not on the mailbox. The first verdict forces a flight (and
// the death spot stays avoided); the next death after that flight says the
// road failed too, so the leg stops walking and mails the stock from where
// the bot stands. Instant mail needs no mailbox, so the order never loses it.
// Three-then-three was too slow: Sylvaril died three times in forty minutes
// and the flight it rerouted to had no plan, so it walked again and died
// again before the cap.
enum class DeliveryDeathMove : uint8_t
{
    None = 0,
    Reroute = 1,
    HandOver = 2,
};

inline constexpr uint32_t kDeliveryDeathRerouteDeaths = 1;
inline constexpr uint32_t kDeliveryDeathHandOverDeaths = 2;

inline DeliveryDeathMove DeliveryDeathMoveFor(uint32_t deathsAtPlace, bool reroutedBefore)
{
    if (deathsAtPlace < kDeliveryDeathRerouteDeaths)
        return DeliveryDeathMove::None;
    // The reroute resets the count, so one more death after it is the second
    // verdict on the same road. A count that was never reset (a restart left
    // the watch in place) still hands over at the second death.
    if (reroutedBefore || deathsAtPlace >= kDeliveryDeathHandOverDeaths)
        return DeliveryDeathMove::HandOver;
    return DeliveryDeathMove::Reroute;
}

// Which endpoint the leg plans first. The guild bank is the primary hand-off
// (owner rule); the nearest mailbox wins only when the guild has no usable
// tab, when no banker can be named, or when the mailbox is much closer than
// the banker (a field mailbox beats a capital walk). The other kind stays in
// the candidate list as the fallback.
inline constexpr float kDeliveryMailMuchCloserFactor = 2.0f;

inline bool DeliveryPrefersMail(bool bankUsable, float bankYd, float mailYd)
{
    if (!bankUsable)
        return true;
    if (mailYd < 0.0f)
        return false;
    if (bankYd < 0.0f)
        return true;
    return mailYd * kDeliveryMailMuchCloserFactor < bankYd;
}

// A timed-out (or gain-stalled) delivery never goes back to work: the farm
// time is spent or the watchdog bit, so whatever reached the guild is the
// final count and the order ends with the reason kept.
inline bool DeliveryTimeoutEnds(OrderReason reason, DeliveryOutcome outcome)
{
    return (reason == OrderReason::Timeout || reason == OrderReason::NoProgress) &&
        (outcome == DeliveryOutcome::BackToWork || outcome == DeliveryOutcome::Stuck);
}
// A delivering bot whose banker search keeps coming back empty walks to a
// mailbox and mails the guild master instead: the items still reach the
// guild, and the bot never parks on an unreachable banker.
inline constexpr uint32_t kDeliveryNoBankerMails = 3;

// Whether the empty-banker-search count flips the delivery to the mail
// leg. Counts only consecutive failures: a banker search that offers
// anything resets it.
inline bool DeliveryMailsAfterNoBanker(uint32_t noBankerSearches)
{
    return noBankerSearches >= kDeliveryNoBankerMails;
}

// A guild with no bank tabs at all has nowhere to deposit: the delivery
// skips the banker search and mails the order instead.
inline bool DeliverySkipsBanker(uint32_t bankTabCount)
{
    return bankTabCount == 0;
}

// One stack per mail; the server takes a single item per mail.
inline uint32_t DeliveryMailCount(size_t stacksLeft) { return uint32_t(stacksLeft); }

// One material's share of the giver-surplus split: what still sits in the
// bags up to the giver's unattributed remaining share goes back to the
// giver by mail; everything past that keeps today's path (guild bank, then
// mail to the guild master). The giver's share was spent first, so the row
// only names what the bot did not already use.
struct GiverSurplusSplit
{
    uint32_t itemId = 0;
    uint32_t giverReturn = 0; // by mail to the giver
    uint32_t bankRemainder = 0; // through the existing bank/mail path
};

inline GiverSurplusSplit SplitGiverSurplus(uint32_t itemId, uint32_t inBags, uint32_t giverRemaining)
{
    GiverSurplusSplit split;
    split.itemId = itemId;
    split.giverReturn = inBags < giverRemaining ? inBags : giverRemaining;
    split.bankRemainder = inBags - split.giverReturn;
    return split;
}

// One order's spent reagents, plain counts the callers already keep: the
// giver's share goes first, then the order-caused gain ledger. The row only
// names what the bot did not already use at the end, so consumption narrows
// both legs the same way.
struct GiverSpendShare
{
    uint32_t giverSpent = 0;
    uint32_t gainSpent = 0;
};

inline GiverSpendShare SplitGiverSpend(uint32_t count, uint32_t giverRemaining, uint32_t gainRemaining)
{
    GiverSpendShare share;
    share.giverSpent = count < giverRemaining ? count : giverRemaining;
    uint32_t left = count - share.giverSpent;
    share.gainSpent = left < gainRemaining ? left : gainRemaining;
    return share;
}

} // namespace GuildOrders
} // namespace TortoiseBots
