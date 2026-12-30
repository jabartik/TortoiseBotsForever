#pragma once
#include <cmath>
#include <cstddef>

#include "StandPullLeashPolicy.h"

// Pure policy for a mage's Blink in a dungeon run (TortoiseBots.Run.BlinkIdleGuard).
//
// Blink is a fixed 20 yd jump along the caster's facing. In a run it must not be cast when the landing point is inside an idle
// pack's pull-aggro waking range: the jump would wake the pack and drag the party into a second fight.
namespace ai
{
    constexpr float kBlinkIdleJumpYd = 20.0f; // Blink's fixed jump along the facing

    // The landing point: `jumpYd` along `heading`, at the ground height under it.
    inline void BlinkIdleLandingPoint(float bx, float by, float heading, float jumpYd, float groundZ,
        float& x, float& y, float& z)
    {
        x = bx + std::cos(heading) * jumpYd;
        y = by + std::sin(heading) * jumpYd;
        z = groundZ;
    }

    // Whether the landing point (lx, ly, lz) is at least each idle pack's waking range away from it, in 3D like the core's reach.
    // A pack with no waking range vetoes nothing; every pack of the read is asked.
    inline bool BlinkIdleLandingClear(float lx, float ly, float lz, StandPullIdlePack const* packs, std::size_t count)
    {
        for (std::size_t p = 0; p < count; ++p)
        {
            if (packs[p].radius <= 0.0f)
                continue;
            if (StandPullLeashDistance(lx, ly, lz, packs[p].x, packs[p].y, packs[p].z) <= packs[p].radius)
                return false;
        }
        return true;
    }
}
