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
    // Rounding room for "no nearer to the target's centre".
    constexpr float kWaitStepTargetRoundingYd = 0.05f;
    // A member starting this close to the centre leaves only through the half the target does not face.
    constexpr float kWaitStepTargetCentreYd = 2.0f;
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

    // Where the leg a-b, starting within reachYd of the centre and ending outside it, leaves that reach.
    inline StandPullWalkPoint WaitStepLeavesReach(StandPullWalkPoint const& a, StandPullWalkPoint const& b,
        StandPullWalkPoint const& centre, float reachYd)
    {
        float const ux = a.x - centre.x, uy = a.y - centre.y, uz = a.z - centre.z;
        float const vx = b.x - a.x, vy = b.y - a.y, vz = b.z - a.z;
        float const vv = vx * vx + vy * vy + vz * vz;
        if (vv <= 0.0f)
            return b;
        float const uv = ux * vx + uy * vy + uz * vz;
        float const under = uv * uv - vv * (ux * ux + uy * uy + uz * uz - reachYd * reachYd);
        float const t = under > 0.0f ? (std::sqrt(under) - uv) / vv : 1.0f;
        return StandPullWalkPoint{a.x + t * vx, a.y + t * vy, a.z + t * vz};
    }

    // From outside the target's melee reach the walk never enters it. From inside, it only leads out: until it is outside,
    // no leg comes nearer to the target's centre than the farthest reached so far, and a member that starts next to the
    // centre leaves the reach on the side the target does not face.
    inline bool WaitStepRouteCrossesTarget(std::vector<StandPullWalkPoint> const& route, WaitStepTarget const& target)
    {
        if (route.empty())
            return false;
        float const start = StandPullLeashDistance(route[0].x, route[0].y, route[0].z, target.at.x, target.at.y, target.at.z);
        float farthest = start;
        for (std::size_t i = 1; i < route.size(); ++i)
        {
            bool const inside = farthest < target.meleeReachYd;
            float const limit = inside ? farthest - kWaitStepTargetRoundingYd : target.meleeReachYd;
            if (StandPullSegmentDistanceYd(route[i - 1], route[i], target.at) < limit)
                return true;
            float const end = StandPullLeashDistance(route[i].x, route[i].y, route[i].z, target.at.x, target.at.y, target.at.z);
            farthest = end > farthest ? end : farthest;
            if (inside && farthest >= target.meleeReachYd && start < kWaitStepTargetCentreYd)
            {
                StandPullWalkPoint const out = WaitStepLeavesReach(route[i - 1], route[i], target.at, target.meleeReachYd);
                if ((out.x - target.at.x) * target.faceX + (out.y - target.at.y) * target.faceY > 0.0f)
                    return true;
            }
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
        unsigned searches = 0, failed = 0;
        // From the third failed search on a failure skips ahead, so that the eight of them reach far round the half turn, not
        // 40 degrees of it; the first ways still read every 5 degrees.
        float const skip = kWaitStepPiRad / kWaitStepMaxRouteSearches - kWaitStepAngleStepRad;
        for (float tryAngle = kWaitStepAngleStepRad; tryAngle < kWaitStepPiRad; tryAngle += kWaitStepAngleStepRad)
        {
            StandPullWalkPoint point;
            if (!pointAt(startAngle - tryAngle * startDir, point) ||
                WaitStepAnyPackHolds(point, packs, kWaitStepPackMarginYd))
                continue;
            if (searches++ == kWaitStepMaxRouteSearches)
                break;
            route.clear();
            bool refused = !routeTo(point, route) || route.size() < 2 || WaitStepRouteCrossesTarget(route, target);
            for (WaitStepPack const& pack : packs)
                if (!refused && WaitStepRouteWakes(route, pack))
                {
                    refused = true;
                    break;
                }
            if (refused)
            {
                if (++failed >= 3)
                    tryAngle += skip;
                continue;
            }
            out = point;
            return true;
        }
        return false;
    }
}
