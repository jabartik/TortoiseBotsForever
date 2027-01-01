// The Warsong Gulch midfield point. WsgObjectivePolicy computes the middle of the two flag stands; their height is the flag
// rooms' height, not the field's, so the host looks up the real ground under that point once per match. Core Map::GetHeight
// searches 50 yd by default; the field lies about 41 yd below the averaged stands, so kWsgMidfieldGroundSearchYd leaves margin.
// The exact averaged point can lie on a disconnected navmesh polygon (WSG centre); when a route to it stops within
// kWsgMidfieldPathSnapYd on the connected field, that reachable end is used instead. No ground (invalid, zero, too far, or
// above the stands) never becomes a walk: the caller holds the bot where it stands.
#pragma once

#include <cmath>

#include "ai/playerbot/policy/bg/BgLimits.h"
#include "ai/playerbot/policy/bg/WsgObjectivePolicy.h"

#include "Map.h"
#include "PathGenerator.h"
#include "Player.h"

namespace TortoiseBots
{
namespace bg
{

struct WsgMidfieldCache
{
    bool resolved = false;
    bool onGround = false;
    float x = 0;
    float y = 0;
    float z = 0;
};

inline bool WsgMidfieldGround(Player* sample, Map* map, WsgPoint const& midpoint, WsgMidfieldCache& cache)
{
    if (!cache.resolved)
    {
        cache.resolved = true;
        if (sample && map)
        {
            float const groundZ = map->GetHeight(sample->GetPhaseShift(), midpoint.x, midpoint.y, midpoint.z, true,
                kWsgMidfieldGroundSearchYd);
            if (std::isfinite(groundZ) && groundZ > INVALID_HEIGHT && groundZ <= midpoint.z &&
                midpoint.z - groundZ <= kWsgMidfieldGroundSearchYd)
            {
                cache.x = midpoint.x;
                cache.y = midpoint.y;
                cache.z = groundZ;
                cache.onGround = true;

                // The averaged x/y can sit on a disconnected polygon near the field centre. PathGenerator still returns
                // the connected field end for an incomplete route; accept it only when it is close to the point.
                PathGenerator path(sample);
                if (path.CalculatePath(midpoint.x, midpoint.y, groundZ, false) &&
                    (path.GetPathType() & PATHFIND_INCOMPLETE))
                {
                    G3D::Vector3 const end = path.GetActualEndPosition();
                    float const dx = end.x - midpoint.x;
                    float const dy = end.y - midpoint.y;
                    float const dz = end.z - groundZ;
                    if (std::isfinite(end.x) && std::isfinite(end.y) && std::isfinite(end.z) &&
                        dx * dx + dy * dy + dz * dz <= kWsgMidfieldPathSnapYd * kWsgMidfieldPathSnapYd)
                    {
                        cache.x = end.x;
                        cache.y = end.y;
                        cache.z = end.z;
                    }
                }
            }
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
