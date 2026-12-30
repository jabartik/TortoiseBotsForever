// Standalone regression test for runtime/policy/class/WarlockPartyStonesPolicy.h:
// Healthstone upkeep and shard reserve, the hand-over to party bots, the shard
// keep band, and what a warlock does when a player opens a trade.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_warlock_party_stones_policy.cpp -o /tmp/test_warlock_party_stones
//   /tmp/test_warlock_party_stones

#include "../runtime/policy/class/WarlockPartyStonesPolicy.h"

#include <cstdio>
#include <cstdlib>

using namespace TortoiseBots;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

static void TestShardKeep()
{
    CHECK(WarlockShardKeep(true, 1) == 5);
    CHECK(WarlockShardKeep(true, 2) == 5);
    CHECK(WarlockShardKeep(true, 5) == 6);
    CHECK(WarlockShardKeep(true, 40) == 8);
    CHECK(WarlockShardKeep(false, 5) == 5);
}

static void TestCreate()
{
    HealthstoneUpkeepFacts f;
    f.soulShards = 0;
    CHECK(!ShouldCreateHealthstone(f));
    f.soulShards = 1;
    CHECK(ShouldCreateHealthstone(f));
    f.soulstoneWanted = true;
    CHECK(!ShouldCreateHealthstone(f));
    f.soulShards = 2;
    CHECK(ShouldCreateHealthstone(f));
    f.healthstonesHeld = 1;
    CHECK(!ShouldCreateHealthstone(f));
    f.healthstonesHeld = 0;
    f.inCombat = true;
    CHECK(!ShouldCreateHealthstone(f));
    f.inCombat = false;
    f.soulShards = 0;
    f.createNeedsShard = false;
    CHECK(ShouldCreateHealthstone(f));
}

static void TestHandout()
{
    HealthstoneHandoutFacts f;
    f.inGroup = true;
    f.healthstonesHeld = 1;
    f.recipientWaiting = true;
    f.soulShards = 1;
    CHECK(ShouldHandOutHealthstone(f));
    f.soulShards = 0;
    CHECK(!ShouldHandOutHealthstone(f));
    f.soulShards = 1;
    f.soulstoneWanted = true;
    CHECK(!ShouldHandOutHealthstone(f));
    f.soulstoneWanted = false;
    f.healthstonesHeld = 0;
    CHECK(!ShouldHandOutHealthstone(f));
    f.healthstonesHeld = 1;
    f.recipientWaiting = false;
    CHECK(!ShouldHandOutHealthstone(f));
    f.recipientWaiting = true;
    f.inCombat = true;
    CHECK(!ShouldHandOutHealthstone(f));
    f.inCombat = false;
    f.enabled = false;
    CHECK(!ShouldHandOutHealthstone(f));
    f.enabled = true;
    f.inGroup = false;
    CHECK(!ShouldHandOutHealthstone(f));
}

static void TestRecipient()
{
    HealthstoneRecipientFacts r;
    r.isBot = true;
    r.inGroup = true;
    r.distance = 20.0f;
    CHECK(IsHealthstoneRecipient(r));
    HealthstoneRecipientFacts x = r;
    x.isBot = false;
    CHECK(!IsHealthstoneRecipient(x));
    CHECK(OptionalStoneMayUseShard(false, 1));
    CHECK(!OptionalStoneMayUseShard(true, 2));
    CHECK(OptionalStoneMayUseShard(true, 3));
    x = r; x.isWarlock = true;
    CHECK(!IsHealthstoneRecipient(x));
    x = r; x.holdsHealthstone = true;
    CHECK(!IsHealthstoneRecipient(x));
    x = r; x.canUseStone = false;
    CHECK(!IsHealthstoneRecipient(x));
    x = r; x.distance = 60.0f;
    CHECK(!IsHealthstoneRecipient(x));
    x = r; x.sameMap = false;
    CHECK(!IsHealthstoneRecipient(x));
    x = r; x.inCombat = true;
    CHECK(!IsHealthstoneRecipient(x));
    x = r; x.alive = false;
    CHECK(!IsHealthstoneRecipient(x));
}

static void TestTrade()
{
    TradeHealthstoneFacts f;
    f.heldUsable = true;
    CHECK(DecideTradeHealthstone(f) == TradeHealthstoneStep::PlaceHeld);
    f.traderHasHealthstone = true;
    CHECK(DecideTradeHealthstone(f) == TradeHealthstoneStep::None);

    TradeHealthstoneFacts m;
    m.canMake = true;
    m.soulShards = 1;
    CHECK(DecideTradeHealthstone(m) == TradeHealthstoneStep::Make);
    m.soulShards = 0;
    CHECK(DecideTradeHealthstone(m) == TradeHealthstoneStep::SayNone);
    m.soulShards = 1;
    m.inCombat = true;
    CHECK(DecideTradeHealthstone(m) == TradeHealthstoneStep::SayNone);
    m.inCombat = false;
    m.canMake = false;
    CHECK(DecideTradeHealthstone(m) == TradeHealthstoneStep::SayNone);
    m.canMake = true;
    m.makeStarted = true;
    m.waitedMs = 1000;
    CHECK(DecideTradeHealthstone(m) == TradeHealthstoneStep::Wait);
    m.waitedMs = WARLOCK_TRADE_MAKE_WAIT_MS;
    CHECK(DecideTradeHealthstone(m) == TradeHealthstoneStep::SayNone);
    m.heldUsable = true;
    CHECK(DecideTradeHealthstone(m) == TradeHealthstoneStep::PlaceHeld);
}

static void TestTradeSoulstone()
{
    TradeSoulstoneFacts f;
    f.holdsStone = true;
    f.distance = 10.0f;
    CHECK(ShouldStoneTrader(f));
    TradeSoulstoneFacts x = f;
    x.traderHasAura = true;
    CHECK(!ShouldStoneTrader(x));
    x = f; x.ownStoneActive = true;
    CHECK(!ShouldStoneTrader(x));
    x = f; x.holdsStone = false;
    CHECK(!ShouldStoneTrader(x));
    x = f; x.distance = 45.0f;
    CHECK(!ShouldStoneTrader(x));
    x = f; x.inCombat = true;
    CHECK(!ShouldStoneTrader(x));
    x = f; x.inLineOfSight = false;
    CHECK(!ShouldStoneTrader(x));
}

int main()
{
    TestShardKeep();
    TestCreate();
    TestHandout();
    TestRecipient();
    TestTrade();
    TestTradeSoulstone();
    std::printf("test_warlock_party_stones_policy: %d checks passed\n", checks);
    return 0;
}
