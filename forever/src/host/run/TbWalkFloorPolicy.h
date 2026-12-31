#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ai
{
struct WalkFloorPoint
{
    float x = 0, y = 0, z = 0;
};

struct WalkFloorClimb
{
    WalkFloorPoint start, end;
};

constexpr float kWalkFloorRise = 2.5f;
constexpr unsigned kWalkFloorMaxReads = 60;

template <typename At, typename Floor>
bool JudgeWalkFloor(std::size_t count, At const& at, Floor const& floorUnder, WalkFloorClimb& climb)
{
    unsigned reads = 0;
    auto const read = [&](WalkFloorPoint point, float ceiling, float& floor)
    {
        if (reads == kWalkFloorMaxReads)
            return false;
        ++reads;
        return floorUnder(point, ceiling, floor);
    };
    auto const ledge = [&](std::size_t first, std::size_t last)
    {
        WalkFloorPoint const start = at(first);
        float floor = 0.0f;
        if (!read(start, start.z + 0.5f, floor) || start.z - floor > kWalkFloorRise)
            return false;
        float const startGap = std::max(0.0f, start.z - floor);
        floor = std::min(floor, start.z);
        bool insufficientRise = false;
        for (std::size_t i = first + 1; i <= last; ++i)
        {
            WalkFloorPoint const a = at(i - 1), b = at(i);
            float const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
            float const length = std::max(std::hypot(dx, dy), dz);
            float const needed = std::max(1.0f, std::ceil(length / 0.5f));
            if (needed > kWalkFloorMaxReads - reads)
                return false;
            unsigned const samples = static_cast<unsigned>(needed);
            for (unsigned j = 1; j <= samples; ++j)
            {
                float const t = float(j) / float(samples);
                WalkFloorPoint const point{a.x + t * dx, a.y + t * dy, a.z + t * dz};
                // A ray from the upper slab can see its top before the bot could step onto it.
                float const ceiling = std::min(point.z + 0.5f, floor + 2.0f);
                if (!read(point, ceiling, floor))
                    return false;
                floor = std::min(floor, point.z);
                insufficientRise |= point.z - floor - startGap > kWalkFloorRise;
            }
        }
        if (insufficientRise)
            climb = {start, at(last)};
        return insufficientRise;
    };

    for (std::size_t i = 1; i < count && reads < kWalkFloorMaxReads;)
    {
        if (at(i).z <= at(i - 1).z)
        {
            ++i;
            continue;
        }
        std::size_t const first = i - 1;
        std::size_t last = i++;
        for (; i < count && at(i).z >= at(i - 1).z; ++i)
            if (at(i).z > at(i - 1).z)
                last = i;
        if (at(last).z - at(first).z > kWalkFloorRise && ledge(first, last))
            return true;
    }
    return false;
}

struct WalkFloorGoal
{
    std::uint32_t run = 0;
    std::uint64_t target = 0;
    WalkFloorPoint point;
};

struct WalkFloorHold
{
    WalkFloorGoal goal;
    std::uint32_t since = 0;
};

inline bool WalkFloorSameGoal(WalkFloorGoal const& a, WalkFloorGoal const& b)
{
    float const dx = a.point.x - b.point.x, dy = a.point.y - b.point.y, dz = a.point.z - b.point.z;
    float const radius = a.target ? 3.0f : 0.5f;
    return a.run && a.run == b.run && a.target == b.target && dx * dx + dy * dy + dz * dz <= radius * radius;
}

inline bool WalkFloorWaiting(WalkFloorHold const& hold, WalkFloorGoal const& goal, std::uint32_t now)
{
    return WalkFloorSameGoal(hold.goal, goal) && now - hold.since < 6000;
}

inline bool WalkFloorEnabled(int mode, bool inCombat)
{
    return mode != 0 && !inCombat;
}

enum class WalkFloorDecision { Walk, Log, Hold, Release };

inline WalkFloorDecision DecideWalkFloor(int mode, bool ledge, WalkFloorHold& hold, WalkFloorGoal const& goal,
    std::uint32_t now)
{
    if (mode == 0 || !goal.run)
        return WalkFloorDecision::Walk;
    if (mode == 1)
        return ledge ? WalkFloorDecision::Log : WalkFloorDecision::Walk;
    if (WalkFloorSameGoal(hold.goal, goal) && !WalkFloorWaiting(hold, goal, now))
    {
        hold = {};
        return WalkFloorDecision::Release;
    }
    if (!ledge)
    {
        hold = {};
        return WalkFloorDecision::Walk;
    }
    if (!WalkFloorSameGoal(hold.goal, goal))
        hold = {goal, now};
    return WalkFloorDecision::Hold;
}
} // namespace ai
