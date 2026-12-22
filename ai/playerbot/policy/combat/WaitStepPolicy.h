#pragma once

#include "StandPullLeashPolicy.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// The walk a member makes while the party waits after a pull (WaitForAttackKeepSafeDistanceAction): a point at casting
// distance from the target. It never ends, or passes, where it wakes an enemy that is not in the fight.
namespace ai
{
    // The walk's end point keeps this much past an idle enemy's waking range (its route too).
    constexpr float kWaitStepPackMarginYd = 3.0f;
    // One search per member per second.
    constexpr std::uint32_t kWaitStepSearchGapMs = 1000;
    // The ring round the target is read every 10 degrees.
    constexpr float kWaitStepAngleStepRad = 3.14159265f / 18.0f;

    // One idle enemy: its waking range round its spot, and the height gap across which the core still lets it wake.
    struct WaitStepPack
    {
        StandPullIdlePack circle;
        float floorYd = 0.0f;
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

    // Nothing to do where the member stands: not the target's victim, outside its melee reach, and no idle enemy's reach on it.
    inline bool WaitStepSafeHere(bool isVictim, float enemyDistanceYd, float meleeReachYd, StandPullWalkPoint const& here,
        std::vector<WaitStepPack> const& packs)
    {
        return !isVictim && enemyDistanceYd > meleeReachYd && !WaitStepAnyPackHolds(here, packs, 0.0f);
    }

    inline bool WaitStepSearchDue(std::uint32_t lastMs, std::uint32_t nowMs)
    {
        return !lastMs || nowMs - lastMs >= kWaitStepSearchGapMs;
    }

    // The point the member walks to: the ring is read from the party's side outwards, alternating left and right, so a point
    // on the side the party came from wins over any other. false: no point is safe, the member stays where it is.
    // pointAt(angle, point): the ring's standable point at that angle (false: none). routeTo(point, route): the walk to it,
    // the member's own spot first (false: no way there).
    template <class PointAt, class RouteTo>
    bool ChooseWaitStep(float partyAngle, std::vector<WaitStepPack> const& packs, PointAt&& pointAt, RouteTo&& routeTo,
        StandPullWalkPoint& out)
    {
        std::vector<StandPullWalkPoint> route;
        int const half = static_cast<int>(3.14159265f / kWaitStepAngleStepRad + 0.5f);
        for (int n = 0; n < half * 2; ++n)
        {
            int const step = (n + 1) / 2;
            float const angle = partyAngle + (n % 2 ? 1.0f : -1.0f) * step * kWaitStepAngleStepRad;
            StandPullWalkPoint point;
            if (!pointAt(angle, point) || WaitStepAnyPackHolds(point, packs, kWaitStepPackMarginYd))
                continue;
            route.clear();
            if (!routeTo(point, route) || route.size() < 2)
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
