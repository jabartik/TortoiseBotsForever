// The Warsong Gulch midfield point. WsgObjectivePolicy computes the middle of the two flag stands; their height is the flag
// rooms' height, not the field's, so the host looks up the real ground under that point once per match. Core Map::GetHeight
// searches 50 yd by default; the field lies about 41 yd below the averaged stands, so kWsgMidfieldGroundSearchYd leaves margin.
// The exact averaged point can lie on a disconnected navmesh polygon (WSG centre); when a route to it stops within
// kWsgMidfieldPathSnapYd on the connected field, that reachable end is used instead. If no direct route works, a small ring
// of ground-height-checked points around the midpoint is tried for the first complete route. No ground (invalid, zero, too
// far, or above the stands) never becomes a walk: the caller holds the bot where it stands.
#pragma once

#include <cmath>
#include <cstdint>

#include "ai/playerbot/policy/bg/BgLimits.h"
#include "ai/playerbot/policy/bg/WsgObjectivePolicy.h"

#include "Map.h"
#include "PathGenerator.h"
#include "Player.h"
#include "Timer.h"

namespace TortoiseBots
{
namespace bg
{

struct WsgMidfieldCache
{
    bool resolved = false;
    bool onGround = false;
    bool pointResolved = false;
    bool pathTried = false;
    float x = 0;
    float y = 0;
    float z = 0;
    std::uint32_t lastPathMs = 0;
};

inline bool WsgMidfieldGroundHeight(Map* map, Player* sample, float x, float y, float standZ, float& groundZ)
{
    float const candidate = map->GetHeight(sample->GetPhaseShift(), x, y, standZ, true, kWsgMidfieldGroundSearchYd);
    if (!std::isfinite(candidate) || candidate <= INVALID_HEIGHT || candidate > standZ ||
        standZ - candidate > kWsgMidfieldGroundSearchYd)
        return false;
    groundZ = candidate;
    return true;
}

inline bool WsgMidfieldGround(Player* sample, Map* map, WsgPoint const& midpoint, WsgMidfieldCache& cache)
{
    if (!cache.resolved)
    {
        cache.resolved = true;
        if (sample && map)
        {
            float groundZ = 0;
            if (WsgMidfieldGroundHeight(map, sample, midpoint.x, midpoint.y, midpoint.z, groundZ))
            {
                cache.x = midpoint.x;
                cache.y = midpoint.y;
                cache.z = groundZ;
                cache.onGround = true;
            }
        }
    }

    // The averaged x/y can sit on a disconnected polygon near the field centre. PathGenerator still returns the
    // connected field end for an incomplete route; accept it only when it is within the snap limit. If that fails, try a
    // small ring of ground-height-checked points and take the first point with a complete route. A failed search is not
    // cached for the match: keep the ground midpoint now and retry at most every five seconds with the next asker.
    if (cache.onGround && !cache.pointResolved && sample && map)
    {
        std::uint32_t const now = getMSTime();
        if (!cache.pathTried || getMSTimeDiff(cache.lastPathMs, now) >= kWsgMidfieldPathRetryMs)
        {
            cache.pathTried = true;
            cache.lastPathMs = now;
            bool resolved = false;
            PathGenerator path(sample);
            if (path.CalculatePath(cache.x, cache.y, cache.z, false))
            {
                PathType const type = path.GetPathType();
                if (type == PATHFIND_NORMAL)
                    resolved = true;
                else if (type & PATHFIND_INCOMPLETE)
                {
                    G3D::Vector3 const end = path.GetActualEndPosition();
                    float const dx = end.x - cache.x;
                    float const dy = end.y - cache.y;
                    float const dz = end.z - cache.z;
                    if (std::isfinite(end.x) && std::isfinite(end.y) && std::isfinite(end.z) &&
                        dx * dx + dy * dy + dz * dz <= kWsgMidfieldPathSnapYd * kWsgMidfieldPathSnapYd)
                    {
                        cache.x = end.x;
                        cache.y = end.y;
                        cache.z = end.z;
                        resolved = true;
                    }
                }
            }
            if (!resolved)
            {
                for (std::uint32_t i = 0; i < kWsgMidfieldRingPoints && !resolved; ++i)
                {
                    float const angle = 2 * kWsgMidfieldRingPi * static_cast<float>(i) /
                        static_cast<float>(kWsgMidfieldRingPoints);
                    float const dirX = std::cos(angle);
                    float const dirY = std::sin(angle);
                    for (int ring = 0; ring < 2 && !resolved; ++ring)
                    {
                        float const radius = ring == 0 ? kWsgMidfieldRingNearYd : kWsgMidfieldRingFarYd;
                        float const x = midpoint.x + dirX * radius;
                        float const y = midpoint.y + dirY * radius;
                        float groundZ = 0;
                        if (!WsgMidfieldGroundHeight(map, sample, x, y, midpoint.z, groundZ))
                            continue;
                        PathGenerator ringPath(sample);
                        if (ringPath.CalculatePath(x, y, groundZ, false) &&
                            ringPath.GetPathType() == PATHFIND_NORMAL)
                        {
                            cache.x = x;
                            cache.y = y;
                            cache.z = groundZ;
                            resolved = true;
                        }
                    }
                }
            }
            if (resolved)
                cache.pointResolved = true;
        }
    }
    return cache.onGround;
}

// `midpoint` for the real field height, else `botPosition` so the caller holds the bot instead of walking to air or zero.
inline WsgPoint WsgMidfieldStepPoint(Player* sample, Map* map, WsgPoint const& midpoint, WsgPoint const& botPosition,
    WsgMidfieldCache& cache)
{
    if (WsgMidfieldGround(sample, map, midpoint, cache))
        return { cache.x, cache.y, cache.z };
    return botPosition;
}

} // namespace bg
} // namespace TortoiseBots
