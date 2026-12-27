#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace TortoiseBots::MeshHole
{
struct Point
{
    float x, y, z;

    float Distance(Point const& other) const
    {
        return std::hypot(x - other.x, y - other.y, z - other.z);
    }
};

struct Hole
{
    unsigned id;
    Point low, high;
    std::size_t exitCount;
    Point exits[4];
};

inline constexpr std::uint32_t kShadowfangKeep = 33;
inline constexpr Hole kShadowfangKeepHoles[] = {
    {1, {-200.5f, 2226.0f, 79.3f}, {-195.5f, 2234.0f, 81.3f}, 4,
        {{-198.5f, 2224.5f, 79.76f}, {-202.0f, 2231.5f, 79.76f}, {-195.5f, 2225.0f, 79.75f}, {-200.5f, 2225.0f, 79.96f}}},
    {2, {-200.5f, 2226.5f, 79.3f}, {-186.5f, 2236.5f, 84.4f}, 4,
        {{-188.0f, 2225.0f, 79.76f}, {-198.5f, 2224.5f, 79.76f}, {-202.0f, 2231.5f, 79.76f}, {-195.0f, 2225.5f, 80.31f}}},
    {3, {-191.5f, 2204.5f, 79.2f}, {-185.5f, 2209.0f, 85.2f}, 2,
        {{-192.5f, 2207.0f, 79.76f}, {-190.5f, 2211.0f, 79.76f}}},
    {4, {-188.0f, 2207.5f, 79.2f}, {-177.0f, 2211.0f, 84.0f}, 2,
        {{-180.0f, 2213.0f, 79.77f}, {-184.0f, 2213.0f, 79.74f}}},
    {5, {-187.0f, 2221.0f, 79.3f}, {-177.5f, 2230.5f, 86.2f}, 3,
        {{-186.0f, 2219.0f, 79.75f}, {-188.0f, 2220.5f, 79.76f}, {-176.0f, 2220.5f, 79.76f}}},
    {6, {-184.5f, 2210.5f, 79.2f}, {-177.5f, 2212.5f, 80.9f}, 2,
        {{-185.5f, 2212.5f, 79.74f}, {-184.0f, 2214.0f, 79.74f}}},
    {7, {-176.5f, 2211.0f, 79.6f}, {-172.5f, 2213.5f, 81.1f}, 2,
        {{-175.5f, 2215.0f, 80.16f}, {-178.0f, 2214.0f, 79.98f}}},
    {8, {-176.5f, 2222.5f, 79.3f}, {-174.5f, 2224.0f, 80.3f}, 2,
        {{-176.5f, 2220.5f, 79.76f}, {-174.5f, 2221.0f, 80.12f}}},
    {9, {-173.0f, 2225.0f, 81.3f}, {-164.0f, 2234.0f, 83.7f}, 3,
        {{-174.5f, 2224.5f, 81.92f}, {-167.0f, 2223.5f, 81.03f}, {-163.0f, 2225.0f, 81.92f}}},
    {10, {-165.5f, 2229.5f, 79.3f}, {-163.0f, 2233.5f, 81.6f}, 2,
        {{-164.0f, 2227.5f, 81.10f}, {-165.5f, 2228.0f, 79.78f}}},
};

inline Hole const* FindHole(std::uint32_t map, Point const& point)
{
    if (map != kShadowfangKeep)
        return nullptr;
    for (Hole const& hole : kShadowfangKeepHoles)
    {
        if (point.x >= hole.low.x && point.x <= hole.high.x &&
            point.y >= hole.low.y && point.y <= hole.high.y &&
            point.z >= hole.low.z && point.z <= hole.high.z)
            return &hole;
    }
    return nullptr;
}

inline Point const& ExitForGoal(Hole const& hole, Point const& from, Point const& goal)
{
    Point const* best = &hole.exits[0];
    for (std::size_t i = 1; i < hole.exitCount; ++i)
    {
        Point const& exit = hole.exits[i];
        float const approach = from.Distance(exit);
        float const bestApproach = from.Distance(*best);
        if (approach < bestApproach || (approach == bestApproach && goal.Distance(exit) < goal.Distance(*best)))
            best = &exit;
    }
    return *best;
}

template <class LineClear>
Point const* ExitForBot(Hole const& hole, Point const& from, Point const& goal, LineClear&& clear)
{
    Point const* best = nullptr;
    float bestLength = std::numeric_limits<float>::infinity();
    for (std::size_t i = 0; i < hole.exitCount; ++i)
    {
        Point const& exit = hole.exits[i];
        float const length = from.Distance(exit) + exit.Distance(goal);
        if (length < bestLength && clear(exit))
        {
            best = &exit;
            bestLength = length;
        }
    }
    return best;
}
}
