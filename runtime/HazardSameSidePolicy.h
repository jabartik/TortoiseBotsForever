#pragma once

#include "DungeonRunPolicy.h"
#include "../ai/playerbot/AvoidAoePolicy.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace TortoiseBots::run
{
inline bool PreferHazardSameSide(std::vector<DungeonRun::HazardRestCandidate>& points, ai::AoePoint const& member,
    std::vector<ai::AoeHazardCircle> const& circles, ai::AoeHazardCircle const& cloud,
    std::optional<ai::AoePoint> const& lead)
{
    if (!lead)
        return false;

    float const dx = lead->x - cloud.x, dy = lead->y - cloud.y, dz = lead->z - cloud.z;
    float const flatSq = dx * dx + dy * dy;
    if (flatSq < 0.5f * 0.5f || std::fabs(dz) > 6.0f || flatSq + dz * dz > 25.0f * 25.0f)
        return false;

    auto const preferred = [&](DungeonRun::HazardRestCandidate const& point)
    {
        return (point.x - cloud.x) * dx + (point.y - cloud.y) * dy > 0.0f &&
            point.cloudClearYd >= DungeonRun::kHazardRestLandYd &&
            point.hostileSlackYd >= DungeonRun::kHazardRestAggroMarginYd &&
            !ai::AoeWalkCrosses(circles, member.x, member.y, member.z, point.x, point.y);
    };
    if (std::is_partitioned(points.begin(), points.end(), preferred))
        return false;
    auto const others = std::stable_partition(points.begin(), points.end(), preferred);
    if (others - points.begin() > DungeonRun::kHazardSameSideFirstReads)
        std::rotate(points.begin() + DungeonRun::kHazardSameSideFirstReads, others, points.end());
    return true;
}
}
