// The boss plans a player stored (characters table `tortoise_bots_boss_plan`, key account + map + boss) and the switch
// TortoiseBots.Player.BossPlans. Plans live in memory as immutable snapshots, so the bots read them in a fight without a
// database call and from any map thread; the table is only read at startup and written behind the change. The plan itself
// (what it may hold, how it is written) is TbBossPlanPure.h.
#pragma once

#include "host/TbBossPlanPure.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>

namespace TortoiseBots
{
namespace bossplan
{
// TortoiseBots.Player.BossPlans, off by default. Off: no plan is applied, the stored ones are kept. A flip bumps Version.
void LoadConfig();
bool Enabled();
// Creates the table when the migration did not, then reads every row. World-initialised block; replaces what was in memory.
void LoadPlans();
// The switch is on and at least one plan is stored: one atomic read, any thread.
bool AnyPlan();
// Bumped by every change, by a load and by a switch flip: a bot that cached a pick or a walk asks again when it moves.
std::uint32_t Version();

// The plans of one account on one map, by fight key. Never null; ignores the switch.
using MapPlans = std::map<std::uint32_t, Plan>;
std::shared_ptr<MapPlans const> PlansOf(std::uint32_t account, std::uint32_t map);
// An empty plan deletes the row. Memory first, then the write.
void Store(std::uint32_t account, std::uint32_t map, std::uint32_t key, Plan const& plan);
// Every plan of the account in every instance; returns how many were removed.
std::size_t ClearAll(std::uint32_t account);
std::size_t CountAll(std::uint32_t account);
}
}
