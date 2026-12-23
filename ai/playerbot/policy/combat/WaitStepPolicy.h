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
    // A member inside the target's melee reach may fall back this much toward its centre on the way out.
    constexpr float kWaitStepTargetSlackYd = 0.5f;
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
        float faceX = 0.0f, faceY = 0.0f;   // the way it looks; 0, 0: not known
    };

    // The core wakes an enemy only inside its height limit and, in 3D, inside its waking range.
    inline bool WaitStepPackHolds(StandPullWalkPoint const& point, WaitStepPack const& pack, float marginYd)
    {
        return std::fabs(point.z - pack.circle.z) <= pack.floorYd &&
            StandPullLeashDistance(point.x, point.y, point.z, pack.circle.x, pack.circle.y, pack.circle.z) <
                pack.circle.radius + marginYd;
    }

    inline bool WaitStepAnyPackHolds(StandPullWalkPoint const& point, std::vector<WaitStepPack> const& packs, float marginYd)
    {
        for (WaitStepPack const& pack : packs)
            if (WaitStepPackHolds(point, pack, marginYd))
                return true;
        return false;
    }

    // The part of the leg a-b inside the enemy's height limit (false: none of it).
    inline bool WaitStepLegOnFloor(StandPullWalkPoint const& a, StandPullWalkPoint const& b, WaitStepPack const& pack,
        StandPullWalkPoint& from, StandPullWalkPoint& to)
    {
        float t0 = 0.0f, t1 = 1.0f;
        float const dz = b.z - a.z;
        if (dz == 0.0f)
        {
            if (std::fabs(a.z - pack.circle.z) > pack.floorYd)
                return false;
        }
        else
        {
            float const low = (pack.circle.z - pack.floorYd - a.z) / dz;
            float const high = (pack.circle.z + pack.floorYd - a.z) / dz;
            float const enter = low < high ? low : high;
            float const leave = low < high ? high : low;
            t0 = enter > t0 ? enter : t0;
            t1 = leave < t1 ? leave : t1;
            if (t0 > t1)
                return false;
        }
        from = StandPullWalkPoint{a.x + t0 * (b.x - a.x), a.y + t0 * (b.y - a.y), a.z + t0 * dz};
        to = StandPullWalkPoint{a.x + t1 * (b.x - a.x), a.y + t1 * (b.y - a.y), a.z + t1 * dz};
        return true;
    }

    // Whether the route wakes the enemy: some part of it is inside the height limit and the waking range plus the margin. A
    // member that starts inside both may walk out, never deeper in; above or below the limit it has not started inside.
    inline bool WaitStepRouteWakes(std::vector<StandPullWalkPoint> const& route, WaitStepPack const& pack)
    {
        if (route.size() < 2)
            return false;
        StandPullWalkPoint const centre{pack.circle.x, pack.circle.y, pack.circle.z};
        float const wide = pack.circle.radius + kWaitStepPackMarginYd;
        float limit = WaitStepPackHolds(route[0], pack, kWaitStepPackMarginYd)
            ? StandPullLeashDistance(route[0].x, route[0].y, route[0].z, centre.x, centre.y, centre.z)
            : wide;
        for (std::size_t i = 1; i < route.size(); ++i)
        {
            StandPullWalkPoint from, to;
            if (WaitStepLegOnFloor(route[i - 1], route[i], pack, from, to) &&
                StandPullSegmentDistanceYd(from, to, centre) < limit)
                return true;
            if (!WaitStepPackHolds(route[i], pack, kWaitStepPackMarginYd))
                limit = wide;   // out of it: coming back is a wake like any other
        }
        return false;
    }

    // The point one yard along the route (its end when the route is shorter).
    inline StandPullWalkPoint WaitStepFirstStep(std::vector<StandPullWalkPoint> const& route)
    {
        float left = 1.0f;
        for (std::size_t i = 1; i < route.size(); ++i)
        {
            StandPullWalkPoint const& a = route[i - 1];
            StandPullWalkPoint const& b = route[i];
            float const length = StandPullLeashDistance(a.x, a.y, a.z, b.x, b.y, b.z);
            if (length >= left)
            {
                float const t = left / length;
                return StandPullWalkPoint{a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), a.z + t * (b.z - a.z)};
            }
            left -= length;
        }
        return route.back();
    }

    // From outside the target's melee reach the walk never enters it. From inside, it only leads out: until it is outside,
    // the distance to the target's centre never falls more than the slack under the farthest reached so far. A member on the
    // centre itself has no way "out" yet, so its first step must not go to the front. (The distance along a straight leg has
    // one lowest point, so that point and the leg's end say all of it.)
    inline bool WaitStepRouteCrossesTarget(std::vector<StandPullWalkPoint> const& route, WaitStepTarget const& target)
    {
        if (route.empty())
            return false;
        float farthest = StandPullLeashDistance(route[0].x, route[0].y, route[0].z, target.at.x, target.at.y, target.at.z);
        if (farthest < kWaitStepTargetSlackYd)
        {
            StandPullWalkPoint const step = WaitStepFirstStep(route);
            if ((step.x - target.at.x) * target.faceX + (step.y - target.at.y) * target.faceY > 0.0f)
                return true;
        }
        for (std::size_t i = 1; i < route.size(); ++i)
        {
            float const limit = farthest >= target.meleeReachYd ? target.meleeReachYd : farthest - kWaitStepTargetSlackYd;
            if (StandPullSegmentDistanceYd(route[i - 1], route[i], target.at) < limit)
                return true;
            float const end = StandPullLeashDistance(route[i].x, route[i].y, route[i].z, target.at.x, target.at.y, target.at.z);
            farthest = end > farthest ? end : farthest;
        }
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
