// Standalone test of the tick budget's core-free half: the feedback controller
// (runtime/AdaptiveBudget.h, the self-tuning cut-off) and the pass gate
// (forever/src/host/TbTickBudgetPure.h). The pool's turn order is TB's queue,
// tested in tools/test_bot_turn_scheduler.cpp.
//
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_tick_budget.cpp -o /tmp/test_tick_budget && /tmp/test_tick_budget
#include "forever/src/host/TbTickBudgetPure.h"
#include "runtime/AdaptiveBudget.h"

#include <cstdint>
#include <cstdio>

using namespace TortoiseBots;

static int g_checks = 0;
static int g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

// Drive the controller at a fixed measured tick, all of it pool turns.
static void Drive(AdaptiveBudget& budget, uint32_t tickMs, int n)
{
    for (int i = 0; i < n; ++i)
        budget.Update(tickMs, tickMs);
}

static void TestBudgetGate()
{
    // 0 in either ceiling or a previous tick under the gate means no cut.
    CHECK(tickbudget::PassIsBudgeted(37000, 0, 1));
    CHECK(tickbudget::PassIsBudgeted(37000, 150, 200));
    CHECK(!tickbudget::PassIsBudgeted(37000, 150, 150));
    CHECK(!tickbudget::PassIsBudgeted(37000, 150, 100));
    CHECK(!tickbudget::PassIsBudgeted(0, 0, 200));
}

static void TestOffHoldsCeilings()
{
    // AiPlayerbot.TargetWorldTickMs = 0: the static path, no cut.
    AdaptiveBudget budget(0, 22000, 15000);
    Drive(budget, 500, 100);
    CHECK(budget.PoolUs() == 22000);
    CHECK(budget.CombatUs() == 15000);
    CHECK(!budget.Held());
}

static void TestPoolOverloadShrinksAndFloors()
{
    AdaptiveBudget budget(100, 22000, 15000);
    // Bot work alone keeps the tick over the line: shrink toward the floor.
    Drive(budget, 200, 100);
    CHECK(budget.PoolUs() == 2000);
    CHECK(budget.CombatUs() == 2000);
    CHECK(!budget.Held());
}

static void TestHealthyTickReclaims()
{
    // ForeverCore's world loop runs near 1 ms: a healthy pass must not pin a
    // shrunken budget, it must walk back to the operator's ceilings.
    AdaptiveBudget budget(100, 22000, 15000);
    Drive(budget, 200, 5);
    uint64_t const shrunk = budget.PoolUs();
    CHECK(shrunk < 22000);
    Drive(budget, 1, 300);
    CHECK(budget.PoolUs() == 22000);
    CHECK(budget.CombatUs() == 15000);
}

static void TestCoreBoundTickHolds()
{
    // The tick is over target but the pool turns are not what keeps it there:
    // cutting the pool cannot help, so the budgets hold.
    AdaptiveBudget budget(100, 22000, 15000);
    for (int i = 0; i < 100; ++i)
        budget.Update(140, 5);
    CHECK(budget.PoolUs() == 22000);
    CHECK(budget.CombatUs() == 15000);
    CHECK(budget.Held());
}

int main()
{
    TestBudgetGate();
    TestOffHoldsCeilings();
    TestPoolOverloadShrinksAndFloors();
    TestHealthyTickReclaims();
    TestCoreBoundTickHolds();
    std::printf("tick budget: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
