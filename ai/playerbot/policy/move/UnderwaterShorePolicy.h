#pragma once

#include <cstdint>

namespace ai
{
    // A follower under water whose dry way to the player (or the nearest dry member) is short, while the floor path
    // is much longer, swims up and out to a walkable edge instead.
    inline constexpr float kUnderwaterShortcutMaxStraightYd = 40.0f, kUnderwaterShortcutPathRatio = 3.0f,
        kUnderwaterShortcutEdgeAboveYd = 2.0f;
    inline constexpr std::uint32_t kUnderwaterShortcutProbeMs = 2000;

    inline bool UnderwaterShortcutWanted(bool real, bool wet, bool fight, bool botLed, float straight, float path)
    {
        return real && wet && !fight && !botLed && straight > 0.0f &&
            straight < kUnderwaterShortcutMaxStraightYd && path > kUnderwaterShortcutPathRatio * straight;
    }

    inline bool UnderwaterEdgeInBand(float ground, float surface)
    {
        return ground >= surface && ground <= surface + kUnderwaterShortcutEdgeAboveYd;
    }
}
