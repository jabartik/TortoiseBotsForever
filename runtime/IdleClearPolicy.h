#pragma once

// TortoiseBots.Run.HoldClearOfIdle (default off): after a stand pull's hold lets the tank go, the stand's fight does not walk
// into a pack nobody has pulled. Scholomance step 223: released, the tank and the priest ended 13.7 yd from the next pack,
// which woke and killed the tank. Pure; tools/test_idle_clear_policy.cpp.

#include "../ai/playerbot/policy/combat/StandPullLeashPolicy.h"

#include <cmath>
#include <cstdint>
#include <vector>

namespace ai
{
constexpr float kIdleClearSlackYd = 2.0f;           // over the pack's waking range (the glue's StandPullIdlePackRadius)
constexpr std::uint32_t kIdleClearCallMs = 5000;    // at most one call-back walk per member in this time

inline bool IdleClearInside(StandPullWalkPoint const& p, StandPullIdlePack const& pack)
{
    return StandPullLeashDistance(p.x, p.y, p.z, pack.x, pack.y, pack.z) < pack.radius + kIdleClearSlackYd;
}

inline bool IdleClearSpotSafe(StandPullWalkPoint const& p, std::vector<StandPullIdlePack> const& packs)
{
    for (StandPullIdlePack const& pack : packs)
        if (IdleClearInside(p, pack))
            return false;
    return true;
}

// Whether the walk along `route` (the member first) is refused: it enters the range of a pack the member stands outside of.
// A range he already stands inside refuses nothing (he has to be able to leave it). The healer comes first (`hurtsHealer`:
// the target has a healer of the party as its victim) and a player's order always runs.
inline bool IdleClearRouteHeld(std::vector<StandPullWalkPoint> const& route, std::vector<StandPullIdlePack> const& packs,
    bool hurtsHealer, bool playerOrdered)
{
    if (hurtsHealer || playerOrdered || route.size() < 2)
        return false;
    for (StandPullIdlePack const& pack : packs)
    {
        if (IdleClearInside(route.front(), pack))
            continue;
        StandPullIdlePack range = pack;
        range.radius += kIdleClearSlackYd;
        if (StandPullSupportWalkEntersIdlePack(route.data(), route.size(), &range, 1))
            return true;
    }
    return false;
}

// Where a walk at `to` ends: `stopYd` short of it (melee or spell range), at `from` when that is reached already.
inline StandPullWalkPoint IdleClearWalkEnd(StandPullWalkPoint const& from, StandPullWalkPoint const& to, float stopYd)
{
    float const yd = StandPullLeashDistance(from.x, from.y, from.z, to.x, to.y, to.z);
    if (yd <= stopYd)
        return from;
    float const t = (yd - stopYd) / yd;
    return StandPullWalkPoint{from.x + t * (to.x - from.x), from.y + t * (to.y - from.y), from.z + t * (to.z - from.z)};
}

// A member's place in the rule (LastMovement::idleClear).
struct IdleClearMemory
{
    std::uint64_t fight = 0;        // the released stand fight the rest is of (the run and its hold)
    bool safeKnown = false;         // a tank: `safe` is his last spot of this fight outside every range
    StandPullWalkPoint safe;
    bool called = false;            // he was called back, at callMs
    std::uint32_t callMs = 0;
    std::uint32_t engageMs = 0;     // the last look for an enemy in his reach
    std::uint64_t loggedFight = 0;  // the fight whose "no safe spot" line is written
};

// A member standing inside an idle pack's range is walked to the tank's last safe spot.
struct IdleClearCall
{
    bool inside = false;
    bool casting = false;
    bool healer = false;
    bool criticalPatient = false;   // somebody of the party is below the critical health
    bool hurtsHealer = false;       // what he fights has a healer of the party as its victim
    bool playerOrdered = false;
    bool called = false;            // he was called back before, sinceCallMs ago
    std::uint32_t sinceCallMs = 0;
};

inline bool IdleClearCallsBack(IdleClearCall const& c)
{
    return c.inside && !c.casting && !(c.healer && c.criticalPatient) && !c.hurtsHealer && !c.playerOrdered &&
        (!c.called || c.sinceCallMs >= kIdleClearCallMs);
}

} // namespace ai
