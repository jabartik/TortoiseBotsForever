#pragma once

// Dungeon-run hunter ammo refill: fills the matching ammo bag (or four full
// stacks in the bags when none can be equipped) with the best vendor/crafted
// ammunition for the hunter's level at run start and at out-of-combat rest and
// step boundaries, at most once per 60 s per bot (AiPlayerbot.DungeonRunAmmoRefill).

#include <cstdint>

namespace TortoiseBots
{
namespace run
{
struct RunRec;

void RefillRunAmmo(RunRec& rec, std::uint32_t nowMs);
}
}
