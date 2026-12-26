// Per-tick cache for the ground-cloud standing test (StandsInGroundCloud).
//
// Drink/Eat/Loot and the reaction hazards ask whether the bot stands in a
// damaging dynamic-object cloud or live area trigger in the same bot update.
// The scan values are cached for a second, but the cloud/trigger checks run
// again on every call; one answer per tick at the same spot is enough.
#pragma once

#include <cstdint>

namespace ai
{
    struct HazardStandMemo
    {
        bool valid = false;
        std::uint32_t tick = 0;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        bool standing = false;
    };

    // The bot stands at the same point within half a yard in the same tick.
    inline bool HazardStandMemoLookup(HazardStandMemo const& memo, std::uint32_t tick,
        float x, float y, float z, bool& out)
    {
        if (!memo.valid || memo.tick != tick)
            return false;
        float const dx = memo.x - x;
        float const dy = memo.y - y;
        float const dz = memo.z - z;
        if (dx * dx + dy * dy + dz * dz > 0.25f)
            return false;
        out = memo.standing;
        return true;
    }

    inline void HazardStandMemoStore(HazardStandMemo& memo, std::uint32_t tick,
        float x, float y, float z, bool standing)
    {
        memo.valid = true;
        memo.tick = tick;
        memo.x = x;
        memo.y = y;
        memo.z = z;
        memo.standing = standing;
    }
}
