#pragma once

#include <cstdint>

namespace ai
{
struct WalkRefusalRetry
{
    static constexpr std::uint32_t kWaitMs = 2000;
    static constexpr float kMoveYd = 2.0f;

    struct Point
    {
        float x, y, z;

        bool Moved(Point other) const
        {
            float const dx = x - other.x, dy = y - other.y, dz = z - other.z;
            return dx * dx + dy * dy + dz * dz >= kMoveYd * kMoveYd;
        }
    };

    std::uint32_t refusedMs;
    Point mover, target;

    bool Due(std::uint32_t now, Point currentMover, Point currentTarget) const
    {
        return now - refusedMs >= kWaitMs || mover.Moved(currentMover) || target.Moved(currentTarget);
    }
};
}
