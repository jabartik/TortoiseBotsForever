#pragma once

#include <algorithm>
#include <cstdint>

// Warlock Healthstone upkeep for a party: when the warlock makes one, when it
// hands its own to a party bot, how many Soul Shards it keeps for that, and what
// it puts in a trade a real player opens. Pure decisions over durable facts,
// unit-tested in tools/test_warlock_party_stones_policy.cpp; the triggers and
// actions in strategy/warlock and the trade tick in host/TbAddonTrade.cpp wire
// them to the live bags.
//
// Item facts of this core (the live item data): every Healthstone rank and
// every Soulstone rank is a one-item stack with a carry limit of 1, so a warlock
// holds one stone of a rank at a time. A party gets its stones one after the
// other: make, hand over, make again. The Healthstones carry no binding and
// trade; the Soulstones are bound on pickup and cannot be traded, so a player
// gets the Soulstone as the 30 minute buff cast on them, never as an item.
//
// Shards: Create Soulstone takes a Soul Shard, and Create Healthstone does where
// its spell data lists one (the caller reads that from the spell, createNeedsShard).
// The Soulstone comes first when the warlock has none (it outranks the
// Healthstone row), so with one shard the Healthstone waits.

namespace TortoiseBots
{

// The shard keep band of a solo warlock (ClassConsumablePolicy.h
// SOUL_SHARD_KEEP_COUNT); a party raises it so every member's Healthstone and
// the Soulstone can be paid for.
inline constexpr std::uint32_t WARLOCK_SHARD_BASE_KEEP = 5;
inline constexpr std::uint32_t WARLOCK_SHARD_MAX_KEEP = 8;

// Out-of-combat distance within which a warlock hands a Healthstone to a bot.
inline constexpr float WARLOCK_HEALTHSTONE_HANDOUT_RANGE = 40.0f;

// Shards to keep: one for the Soulstone plus one Healthstone per member of the
// group, never fewer than the solo band and never more than the max.
inline std::uint32_t WarlockShardKeep(bool partyStones, std::uint32_t groupSize)
{
    if (!partyStones || groupSize < 2)
        return WARLOCK_SHARD_BASE_KEEP;
    return std::clamp<std::uint32_t>(1 + groupSize, WARLOCK_SHARD_BASE_KEEP, WARLOCK_SHARD_MAX_KEEP);
}

// In a party the last two shards belong to the Healthstones and the Soulstone that is up; a stone nobody waits for takes a
// shard only above that.
inline bool OptionalStoneMayUseShard(bool partyStones, std::uint32_t soulShards)
{
    return !partyStones || soulShards > 2;
}

struct HealthstoneUpkeepFacts
{
    bool inCombat = false;
    std::uint32_t healthstonesHeld = 0;
    std::uint32_t soulShards = 0;
    bool createNeedsShard = true;
    // A Soulstone is due as well: it takes the first shard.
    bool soulstoneWanted = false;
};

// Make a Healthstone: none held, out of combat, and the shards to pay for it
// without taking the one the Soulstone is waiting for.
inline bool ShouldCreateHealthstone(HealthstoneUpkeepFacts const& facts)
{
    if (facts.inCombat || facts.healthstonesHeld > 0)
        return false;
    if (!facts.createNeedsShard)
        return true;
    std::uint32_t const needed = 1 + (facts.soulstoneWanted ? 1 : 0);
    return facts.soulShards >= needed;
}

struct HealthstoneHandoutFacts
{
    bool enabled = true;
    bool inGroup = false;
    bool inCombat = false;
    bool alive = true;
    std::uint32_t healthstonesHeld = 0;
    bool recipientWaiting = false;
    std::uint32_t soulShards = 0;
    bool createNeedsShard = true;
    bool soulstoneWanted = false;
};

// Hand the Healthstone to a bot that has none. The warlock keeps no spare
// (one per rank), so it gives only when it can make its own again afterwards.
inline bool ShouldHandOutHealthstone(HealthstoneHandoutFacts const& facts)
{
    if (!facts.enabled || !facts.inGroup || !facts.alive || facts.inCombat)
        return false;
    if (facts.healthstonesHeld == 0 || !facts.recipientWaiting)
        return false;
    if (!facts.createNeedsShard)
        return true;
    std::uint32_t const needed = 1 + (facts.soulstoneWanted ? 1 : 0);
    return facts.soulShards >= needed;
}

struct HealthstoneRecipientFacts
{
    bool isBot = false;
    bool isWarlock = false;
    bool alive = true;
    bool inCombat = false;
    bool inGroup = false;
    bool sameMap = true;
    bool holdsHealthstone = false;
    bool canUseStone = true;
    float distance = 0.0f;
};

// Bot to bot only: a real player gets a Healthstone by trade. Another warlock
// makes its own, and a bot that cannot use the stone (level) would be offered
// it again every pass.
inline bool IsHealthstoneRecipient(HealthstoneRecipientFacts const& facts)
{
    if (!facts.isBot || facts.isWarlock || !facts.alive || facts.inCombat)
        return false;
    if (!facts.inGroup || !facts.sameMap)
        return false;
    if (facts.holdsHealthstone || !facts.canUseStone)
        return false;
    return facts.distance <= WARLOCK_HEALTHSTONE_HANDOUT_RANGE;
}

// ---- A trade a real player opens with the warlock ----

// How long a window waits for the Healthstone the warlock cast for it.
inline constexpr std::uint32_t WARLOCK_TRADE_MAKE_WAIT_MS = 8000;
// Range of the Soulstone buff cast on the player (Soulstone Resurrection, 30 yards).
inline constexpr float WARLOCK_TRADE_SOULSTONE_RANGE = 30.0f;

enum class TradeHealthstoneStep
{
    None,      // nothing to do (the player carries one, or the wait ended with the word said)
    PlaceHeld, // put the held Healthstone in the window
    Make,      // cast Create Healthstone now
    Wait,      // the cast is running: look again next tick
    SayNone,   // no Healthstone and no way to make one: say so once
};

struct TradeHealthstoneFacts
{
    bool traderHasHealthstone = false;
    bool heldUsable = false;   // the warlock holds one the player can use
    bool canMake = false;      // it knows a Create Healthstone rank the player can use
    bool createNeedsShard = true;
    std::uint32_t soulShards = 0;
    bool inCombat = false;
    bool makeStarted = false;  // a cast was started for this window
    std::uint32_t waitedMs = 0;
};

inline TradeHealthstoneStep DecideTradeHealthstone(TradeHealthstoneFacts const& facts)
{
    if (facts.traderHasHealthstone)
        return TradeHealthstoneStep::None;
    if (facts.heldUsable)
        return TradeHealthstoneStep::PlaceHeld;
    if (facts.makeStarted)
        return facts.waitedMs < WARLOCK_TRADE_MAKE_WAIT_MS ? TradeHealthstoneStep::Wait : TradeHealthstoneStep::SayNone;
    if (!facts.inCombat && facts.canMake && (!facts.createNeedsShard || facts.soulShards >= 1))
        return TradeHealthstoneStep::Make;
    return TradeHealthstoneStep::SayNone;
}

struct TradeSoulstoneFacts
{
    bool inCombat = false;
    bool holdsStone = false;
    // The warlock's own stone is already up on someone: one at a time.
    bool ownStoneActive = false;
    bool traderHasAura = false;
    bool traderAlive = true;
    bool inLineOfSight = true;
    float distance = 0.0f;
};

// The Soulstone for the player who opened the trade, when the player has none.
inline bool ShouldStoneTrader(TradeSoulstoneFacts const& facts)
{
    if (facts.inCombat || !facts.holdsStone || facts.ownStoneActive)
        return false;
    if (facts.traderHasAura || !facts.traderAlive || !facts.inLineOfSight)
        return false;
    return facts.distance <= WARLOCK_TRADE_SOULSTONE_RANGE;
}

} // namespace TortoiseBots
