// Standalone test of the between-runs vendor policy (ai/playerbot/policy/gear/BetweenRunsVendorPolicy.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_between_runs_vendor_policy.cpp -o /tmp/test_between_runs_vendor_policy && /tmp/test_between_runs_vendor_policy
#include "ai/playerbot/policy/gear/BetweenRunsVendorPolicy.h"

#include <cstdio>

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static void TestTriggerGate()
{
    CHECK(ai::kBetweenRunsVendorFreeSlotsFloor == 12);
    CHECK(ai::ShouldVendorBetweenRuns(true, true, false, false, false, false, false, 11, true, false));
    CHECK(ai::ShouldVendorBetweenRuns(true, true, false, false, false, false, false, 0, true, false));

    // At or above the 12-slot floor, no vendor sell needed.
    CHECK(!ai::ShouldVendorBetweenRuns(true, true, false, false, false, false, false, 12, true, false));
    // Requires a vendor in reach, alive, in world, out of combat, not in BG, not in active run.
    CHECK(!ai::ShouldVendorBetweenRuns(true, true, false, false, false, false, false, 11, false, false));
    CHECK(!ai::ShouldVendorBetweenRuns(false, true, false, false, false, false, false, 11, true, false));
    CHECK(!ai::ShouldVendorBetweenRuns(true, false, false, false, false, false, false, 11, true, false));
    CHECK(!ai::ShouldVendorBetweenRuns(true, true, true, false, false, false, false, 11, true, false));
    CHECK(!ai::ShouldVendorBetweenRuns(true, true, false, true, false, false, false, 11, true, false));
    CHECK(!ai::ShouldVendorBetweenRuns(true, true, false, false, false, false, true, 11, true, false));
    // Player-mastered, hired, or on cooldown: do not auto-vendor.
    CHECK(!ai::ShouldVendorBetweenRuns(true, true, false, false, true, false, false, 11, true, false));
    CHECK(!ai::ShouldVendorBetweenRuns(true, true, false, false, false, true, false, 11, true, false));
    CHECK(!ai::ShouldVendorBetweenRuns(true, true, false, false, false, false, false, 11, true, true));
}

static void TestItemFilter()
{
    // Grey junk and non-soulbound unneeded whites/greens/blues sell.
    CHECK(ai::IsBetweenRunsVendorItem(0, 5, false, false, false, false, false));
    CHECK(ai::IsBetweenRunsVendorItem(1, 5, false, false, false, false, false));
    CHECK(ai::IsBetweenRunsVendorItem(2, 50, false, false, false, false, false));
    CHECK(ai::IsBetweenRunsVendorItem(3, 500, false, false, false, false, false));

    // Epics+ never auto-sold.
    CHECK(!ai::IsBetweenRunsVendorItem(4, 5000, false, false, false, false, false));
    // Soulbound non-grey items never auto-sold; zero sell price / open trade / run-given / order stock skipped.
    CHECK(!ai::IsBetweenRunsVendorItem(1, 5, true, false, false, false, false));
    CHECK(!ai::IsBetweenRunsVendorItem(2, 50, true, false, false, false, false));
    CHECK(!ai::IsBetweenRunsVendorItem(3, 500, true, false, false, false, false));
    CHECK(!ai::IsBetweenRunsVendorItem(0, 0, false, false, false, false, false));
    CHECK(!ai::IsBetweenRunsVendorItem(2, 50, false, true, false, false, false));
    CHECK(!ai::IsBetweenRunsVendorItem(2, 50, false, false, true, false, false));
    CHECK(!ai::IsBetweenRunsVendorItem(2, 50, false, false, false, true, false));

    // Regression: a pool hunter's level-eligible mail upgrade, refused for now (it learns mail at 40), is kept,
    // while the cheaper grey junk around it is still sold.
    CHECK(!ai::IsBetweenRunsVendorItem(2, 500, false, false, false, false, true));
    CHECK(ai::IsBetweenRunsVendorItem(0, 5, false, false, false, false, false));
}

static void TestVendorUsage()
{
    // a fresh verdict decides the sale: vendor, auction, or none on a piece the vendor buys
    CHECK(ai::IsVendorUsageToSell(12, 0));
    CHECK(ai::IsVendorUsageToSell(9, 100));
    CHECK(ai::IsVendorUsageToSell(10, 100));
    CHECK(ai::IsVendorUsageToSell(0, 5));
    CHECK(!ai::IsVendorUsageToSell(0, 0));
    // regression: a cached VENDOR or AH verdict on a piece that became an upgrade after a level-up. The fresh verdict is
    // EQUIP (1), so the piece is kept; BAD_EQUIP (2) is not a vendor verdict either
    CHECK(!ai::IsVendorUsageToSell(1, 500));
    CHECK(!ai::IsVendorUsageToSell(2, 500));
}

static void TestLevelGate()
{
    // a placeholder requirement of 1 hides a real level 60 (the pool top-up gate's effective level): gated at level 20
    CHECK(ai::LevelGatedFor(1, 60, 20));
    // the instance's own higher requirement is honored even when the gate is off (effective 0)
    CHECK(ai::LevelGatedFor(45, 0, 20));
    // a level the bot reaches gates nothing, on either count
    CHECK(!ai::LevelGatedFor(10, 12, 20));
    CHECK(!ai::LevelGatedFor(0, 0, 20));
}

static void TestStepGate()
{
    // AiPlayerbot.DungeonRunBetweenRunsVendor defaults to 0: the step is never allowed, whatever the other rules say
    CHECK(!ai::BetweenRunsVendorStepAllowed(false));
    CHECK(ai::BetweenRunsVendorStepAllowed(true));
}

static void TestFutureUse()
{
    // equippable green or blue gear whose only blocker is its level stays out of the automatic vendor
    CHECK(ai::IsKeptForFutureUse(false, false, true, 2, true));
    CHECK(ai::IsKeptForFutureUse(false, false, true, 3, true));
    // a recoverable refusal stays, whatever the gear
    CHECK(ai::IsKeptForFutureUse(true, false, false, 0, false));
    // a permanent refusal is sold, the level does not save it
    CHECK(!ai::IsKeptForFutureUse(false, true, true, 2, true));
    // gear the level does not hold back is not kept for a level alone
    CHECK(!ai::IsKeptForFutureUse(false, false, true, 2, false));
    // grey, white and epic gear, and non-gear, are not kept for a level alone
    CHECK(!ai::IsKeptForFutureUse(false, false, true, 1, true));
    CHECK(!ai::IsKeptForFutureUse(false, false, true, 4, true));
    CHECK(!ai::IsKeptForFutureUse(false, false, false, 2, true));
}

int main()
{
    TestTriggerGate();
    TestItemFilter();
    TestFutureUse();
    TestVendorUsage();
    TestLevelGate();
    TestStepGate();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
