// The Warsong Gulch midfield point. WsgObjectivePolicy computes the middle of the two flag stands; their height is the flag
// rooms' height, not the field's, so the host looks up the real ground under that point once per match. Core Map::GetHeight
// searches 50 yd by default; the field lies about 41 yd below the averaged stands, so kWsgMidfieldGroundSearchYd leaves margin.
// No ground (invalid, zero, too far, or above the stands) never becomes a walk: the caller holds the bot where it stands.
#pragma once

#include <cmath>

#include "ai/playerbot/policy/bg/BgLimits.h"
#include "ai/playerbot/policy/bg/WsgObjectivePolicy.h"

#include "Map.h"
#include "Player.h"

namespace TortoiseBots
{
namespace bg
{

struct WsgMidfieldCache
{
    bool resolved = false;
    bool onGround = false;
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
                cache.z = groundZ;
                cache.onGround = true;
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
        return { midpoint.x, midpoint.y, cache.z };
    return botPosition;
}

} // namespace bg
} // namespace TortoiseBots
