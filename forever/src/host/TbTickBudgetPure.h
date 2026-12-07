#pragma once

// Scheduling rules of the per-tick bot-update budget (BotMgr::Update, the
// AiPlayerbot.PoolTickBudgetUs/CombatTickBudgetUs cut-off).
//
// The pool runs TB's turn queue (runtime/BotTurnScheduler.h): every due bot
// is ordered by how late it is relative to its situation's tolerance, so a bot
// the budget did not reach keeps its old due time, is later than every bot
// that ran, and sorts first next pass.
//
// Core-free: the tests drive it with plain integers (forever/tools/test_tick_budget.cpp).

#include <cstdint>

namespace TortoiseBots
{
namespace tickbudget
{
// Whether this pass may cut the pool: a budget is set (0 = off) and the
// previous world tick is over the gate (0 = every tick).
inline bool PassIsBudgeted(uint64_t budgetUs, uint32_t gateMs, uint32_t tickMs)
{
    return budgetUs > 0 && (gateMs == 0 || tickMs > gateMs);
}
} // namespace tickbudget
} // namespace TortoiseBots
