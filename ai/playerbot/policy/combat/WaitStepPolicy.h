#pragma once

#include "StandPullLeashPolicy.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// The walk a member makes while the party waits after a pull (WaitForAttackKeepSafeDistanceAction): a point at casting
// distance from the target, read round from the member's own side. The filter here drops a point that would wake an enemy
// not in the fight, or lead through the target.
namespace ai
{
    // The walk's end point and route keep this much past an idle enemy's waking range.
    constexpr float kWaitStepPackMarginYd = 3.0f;
    // One search per member per second.
    constexpr std::uint32_t kWaitStepSearchGapMs = 1000;
    // Path searches one search may ask for.
    constexpr unsigned kWaitStepMaxRouteSearches = 8;
    // The ring round the target is read every 5 degrees, over the half turn from the member's own side.
    constexpr float kWaitStepPiRad = 3.14159265f;
    constexpr float kWaitStepAngleStepRad = kWaitStepPiRad / 36.0f;

    // One idle enemy: its waking range round its spot, and the height gap across which the core still lets it wake.
    struct WaitStepPack
    {
        StandPullIdlePack circle;
        float floorYd = 0.0f;
    };

    // The enemy the party is fighting.
    struct WaitStepTarget
    {
        StandPullWalkPoint at;
        float meleeReachYd = 0.0f;
    };

    inline bool WaitStepAnyPackHolds(StandPullWalkPoint const& point, std::vector<WaitStepPack> const& packs, float marginYd)
    {
        for (WaitStepPack const& pack : packs)
            if (std::fabs(point.z - pack.circle.z) <= pack.floorYd &&
                StandPullLeashDistance(point.x, point.y, point.z, pack.circle.x, pack.circle.y, pack.circle.z) <
                    pack.circle.radius + marginYd)
                return true;
        return false;
    }

    // Whether the route passes into the enemy's waking range plus the margin (the leash's own segment read: a member the
    // range already covers may walk out, never deeper in). An enemy no leg of the route reaches the floor of does not count.
    inline bool WaitStepRouteWakes(std::vector<StandPullWalkPoint> const& route, WaitStepPack const& pack)
    {
        for (std::size_t i = 1; i < route.size(); ++i)
        {
            float const low = route[i - 1].z < route[i].z ? route[i - 1].z : route[i].z;
            float const high = route[i - 1].z < route[i].z ? route[i].z : route[i - 1].z;
            if (low > pack.circle.z + pack.floorYd || high < pack.circle.z - pack.floorYd)
                continue;
            StandPullIdlePack wide = pack.circle;
            wide.radius += kWaitStepPackMarginYd;
            return StandPullSupportWalkPassesIdlePack(route.data(), route.size(), wide);
        }
        return false;
    }

    // Whether a member that starts outside the target's melee reach would walk through it.
    inline bool WaitStepRouteCrossesTarget(std::vector<StandPullWalkPoint> const& route, WaitStepTarget const& target)
    {
        if (route.empty() || StandPullLeashDistance(route[0].x, route[0].y, route[0].z, target.at.x, target.at.y,
                target.at.z) < target.meleeReachYd)
            return false;
        for (std::size_t i = 1; i < route.size(); ++i)
            if (StandPullSegmentDistanceYd(route[i - 1], route[i], target.at) < target.meleeReachYd)
                return true;
        return false;
    }

    inline bool WaitStepSearchDue(std::uint32_t lastMs, std::uint32_t nowMs)
    {
        return !lastMs || nowMs - lastMs >= kWaitStepSearchGapMs;
    }

    // The first point of the ring, from the member's own side (startAngle) towards one hand (startDir, +1 or -1), whose end
    // and route the filter keeps. false: none, the member stays where it is. pointAt(angle, point): the ring's usable point at
    // that angle (false: none). routeTo(point, route): the walk to it, the member's own spot first (false: no way there).
    template <class PointAt, class RouteTo>
    bool ChooseWaitStep(float startAngle, float startDir, WaitStepTarget const& target,
        std::vector<WaitStepPack> const& packs, PointAt&& pointAt, RouteTo&& routeTo, StandPullWalkPoint& out)
    {
        std::vector<StandPullWalkPoint> route;
        unsigned searches = 0;
        for (float tryAngle = kWaitStepAngleStepRad; tryAngle < kWaitStepPiRad; tryAngle += kWaitStepAngleStepRad)
        {
            StandPullWalkPoint point;
            if (!pointAt(startAngle - tryAngle * startDir, point) ||
                WaitStepAnyPackHolds(point, packs, kWaitStepPackMarginYd))
                continue;
            if (searches++ == kWaitStepMaxRouteSearches)
                break;
            route.clear();
            if (!routeTo(point, route) || route.size() < 2 || WaitStepRouteCrossesTarget(route, target))
                continue;
            bool wakes = false;
            for (WaitStepPack const& pack : packs)
                if (WaitStepRouteWakes(route, pack))
                {
                    wakes = true;
                    break;
                }
            if (wakes)
                continue;
            out = point;
            return true;
        }
        return false;
    }
}
