#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "MoveOutCollisionPolicy.h"
#include "StandPullLeashPolicy.h"

// Pure policy for TortoiseBots.Run.HoldClearOfIdle: the 2 s wait after every flee way was refused, and whether a
// mage's straight blink back lands in or across a sleeping pack's waking range.
namespace ai
{
    // After every way of a flee was refused by the sleeping-pack guard the bot stands to cast (or use its instant
    // spells) before another flee order is tried.
    constexpr std::uint32_t kFleeClearRetryMs = 2000;

    inline bool FleeClearBackedOff(std::uint32_t refusedMs, std::uint32_t nowMs)
    {
        return refusedMs != 0 && std::uint32_t(nowMs - refusedMs) < kFleeClearRetryMs;
    }

    // Whether the straight jump from the mage to its landing wakes an idle pack: the landing itself or the line to it
    // enters the waking range (plus the route margin). Both honour the pack's height gap (floorYd).
    inline bool BlinkBackLineWakes(float bx, float by, float bz, float lx, float ly, float lz,
        StandPullIdlePack const* packs, std::size_t count)
    {
        if (!packs || count == 0)
            return false;
        StandPullWalkPoint const route[2] = { { bx, by, bz }, { lx, ly, lz } };
        for (std::size_t p = 0; p < count; ++p)
        {
            if (packs[p].radius <= 0.0f)
                continue;
            StandPullIdlePack wide = packs[p];
            wide.radius += kMoveOutCollisionWakeMarginYd;
            bool const landingInHeight = wide.floorYd <= 0.0f || std::fabs(lz - wide.z) <= wide.floorYd;
            if ((landingInHeight &&
                    StandPullLeashDistance(lx, ly, lz, wide.x, wide.y, wide.z) <= wide.radius) ||
                StandPullSupportWalkPassesIdlePack(route, 2, wide))
                return true;
        }
        return false;
    }
}
