#pragma once

#include <cstdint>

// A melee damage dealer whose own target cannot be reached or seen (an idle-pack hold included) for longer than
// kMeleeTankFallbackMs takes the enemy the tank fights, only when that enemy is allowed by every present filter.
// Pure; tools/test_melee_tank_fallback_policy.cpp.

namespace ai
{
    constexpr std::uint32_t kMeleeTankFallbackMs = 5000;

    struct MeleeTankFallbackFacts
    {
        bool meleeDamageDealer = false;
        bool hasOwnTarget = false;
        bool ownTargetStuck = false;      // out of reach, unseen, unreachable by the core or held off it by the idle pack this tick
        bool tankTargetUsable = false;    // the tank fights a living hostile on this map
        bool tankTargetAllowed = false;   // passes every DPS tank-target filter (CC/sheep, wasted, held/hold_kill, runner, wakes-pack, linked hold)
        bool tankTargetIsOwn = false;     // the enemy the tank fights is already this bot's target
        std::uint32_t stuckMs = 0;        // how long this bot + target has been stuck (same fight; reset on target, step, wipe)
    };

    inline bool MeleeTakesTankTarget(MeleeTankFallbackFacts const& f)
    {
        return f.meleeDamageDealer && f.hasOwnTarget && f.ownTargetStuck && f.tankTargetUsable &&
            f.tankTargetAllowed && !f.tankTargetIsOwn && f.stuckMs >= kMeleeTankFallbackMs;
    }
}
