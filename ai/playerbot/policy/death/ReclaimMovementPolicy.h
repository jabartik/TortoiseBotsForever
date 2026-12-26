#pragma once

#include <cstdint>
#include <optional>

namespace ai
{
    struct ReclaimEscapeWalk
    {
        void Note(std::uint32_t before, std::uint32_t after, bool active)
        {
            if (active && before != after)
                spline = after;
        }

        bool Owns(std::uint32_t current, bool active) const { return active && spline == current; }

    private:
        std::optional<std::uint32_t> spline;
    };

    struct ReclaimBreathWatch
    {
        bool NeedsUpdate(bool submerged) const { return submerged || underwaterSinceMs || surfaceSinceMs || retrySinceMs; }

        ReclaimEscapeWalk walk;
        std::uint32_t underwaterSinceMs = 0;
        std::uint32_t surfaceSinceMs = 0;
        std::uint32_t retrySinceMs = 0;
    };
}
