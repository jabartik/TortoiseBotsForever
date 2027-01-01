// The Warsong Gulch midfield point. WsgObjectivePolicy computes the middle of the two flag stands; their height is the flag
// rooms' height, not the field's, so the host looks up the real ground under that point once per match. Core Map::GetHeight
// searches 50 yd by default; the field lies about 41 yd below the averaged stands, so kWsgMidfieldGroundSearchYd leaves margin.
// A complete route must actually end within kWsgMidfieldPathEndYd horizontally and kWsgMidfieldPathEndHeightYd in height
// of the point asked for, and the point takes its height from that end. The exact averaged point can lie on a disconnected
// navmesh polygon (WSG centre); an incomplete route ending within kWsgMidfieldPathSnapYd is used as that reachable endpoint.
// If no direct route works, a small ring of ground-height-checked points around the midpoint is tried for the first complete
// route; its ground must also stay within kWsgMidfieldRingLevelYd of the midpoint ground. A refused walk clears the cached
// point so a later bot can search again after the retry gate. No ground (invalid, zero, too far, or above the stands) never
// becomes a walk: the caller holds the bot where it stands.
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
    float groundX = 0;
    float groundY = 0;
    float groundZ = 0;
    std::uint32_t lastPathMs = 0;
};

// A complete route is accepted only when its actual endpoint is near the requested point; its height comes from the endpoint.
inline bool WsgMidfieldPathReached(PathGenerator& path, float x, float y, float z, float& endZ)
{
    G3D::Vector3 const end = path.GetActualEndPosition();
    if (!std::isfinite(end.x) || !std::isfinite(end.y) || !std::isfinite(end.z))
        return false;
    float const dx = end.x - x;
    float const dy = end.y - y;
    if (dx * dx + dy * dy > kWsgMidfieldPathEndYd * kWsgMidfieldPathEndYd ||
        std::fabs(end.z - z) > kWsgMidfieldPathEndHeightYd)
        return false;
    endZ = end.z;
    return true;
}

// A later bot's own walk to the cached point was refused: clear the point, restore the midpoint ground and let the usual
// retry gate start a new search. The cache stays on that midpoint until a new point is accepted.
inline void WsgMidfieldPointRefused(WsgMidfieldCache& cache)
{
    if (!cache.pointResolved || !cache.onGround)
        return;
    cache.pointResolved = false;
    cache.x = cache.groundX;
    cache.y = cache.groundY;
    cache.z = cache.groundZ;
}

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
                cache.groundX = midpoint.x;
                cache.groundY = midpoint.y;
                cache.groundZ = groundZ;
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
            float endZ = 0;
            PathGenerator path(sample);
            if (path.CalculatePath(cache.x, cache.y, cache.z, false))
            {
                PathType const type = path.GetPathType();
                if (type == PATHFIND_NORMAL)
                {
                    if (WsgMidfieldPathReached(path, cache.x, cache.y, cache.z, endZ))
                    {
                        cache.z = endZ;
                        resolved = true;
                    }
                }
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
                        if (std::fabs(groundZ - cache.groundZ) > kWsgMidfieldRingLevelYd)
                            continue;
                        PathGenerator ringPath(sample);
                        if (ringPath.CalculatePath(x, y, groundZ, false) &&
                            ringPath.GetPathType() == PATHFIND_NORMAL &&
                            WsgMidfieldPathReached(ringPath, x, y, groundZ, endZ))
                        {
                            cache.x = x;
                            cache.y = y;
                            cache.z = endZ;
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
