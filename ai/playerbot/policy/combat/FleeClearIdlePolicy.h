#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "MoveOutCollisionPolicy.h"
#include "StandPullLeashPolicy.h"

// Pure policy for TortoiseBots.Run.HoldClearOfIdle flee and blink-back choices: which way of a table is tried first,
// the 2 s stand-and-cast wait after every way was refused, and the directions a kite Blink tries before it stays put.
namespace ai
{
    // After every way of a flee was refused by the sleeping-pack guard the bot stands to cast (or use its instant
    // spells) before another flee order is tried.
    constexpr std::uint32_t kFleeClearRetryMs = 2000;

    inline bool FleeClearBackedOff(std::uint32_t refusedMs, std::uint32_t nowMs)
    {
        return refusedMs != 0 && std::uint32_t(nowMs - refusedMs) < kFleeClearRetryMs;
    }

    // The first way of the table the guard did not refuse; -1 when every way was refused.
    inline int IdleClearFirstAllowed(bool const* refused, int count)
    {
        if (!refused || count <= 0)
            return -1;
        for (int i = 0; i < count; ++i)
            if (!refused[i])
                return i;
        return -1;
    }

    // A mage's blink back: straight away from the target, then 45, -45 and 90 degrees off. Each must land at least
    // kBlinkBackAwayGainYd farther from the target than the mage stands now.
    constexpr int kBlinkBackDirectionCount = 4;
    constexpr float kBlinkBackAwayGainYd = 5.0f;

    inline void BlinkBackDirectionOffsets(float out[kBlinkBackDirectionCount])
    {
        out[0] = 0.0f;
        out[1] = 0.7853981634f;   // +45 degrees
        out[2] = -0.7853981634f;  // -45 degrees
        out[3] = 1.5707963268f;   // 90 degrees
    }

    inline bool BlinkBackAwayEnough(float bx, float by, float bz, float tx, float ty, float tz,
        float lx, float ly, float lz)
    {
        return StandPullLeashDistance(lx, ly, lz, tx, ty, tz) >=
            StandPullLeashDistance(bx, by, bz, tx, ty, tz) + kBlinkBackAwayGainYd;
    }

    // Whether the straight jump from the mage to its landing wakes an idle pack: the landing itself or the line to it
    // enters the waking range (plus the route margin).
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
            if (StandPullLeashDistance(lx, ly, lz, wide.x, wide.y, wide.z) <= wide.radius ||
                StandPullSupportWalkPassesIdlePack(route, 2, wide))
                return true;
        }
        return false;
    }
}
