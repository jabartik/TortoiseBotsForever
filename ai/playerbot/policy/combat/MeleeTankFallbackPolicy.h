#pragma once

#include <cstdint>

// A melee damage dealer whose own target cannot be reached or seen for more than kMeleeTankFallbackMs takes the enemy the
// tank fights (DpsTargetValue). Pure; tools/test_melee_tank_fallback_policy.cpp.

namespace ai
{
    constexpr std::uint32_t kMeleeTankFallbackMs = 5000;

    struct MeleeTankFallbackFacts
    {
        bool meleeDamageDealer = false;
        bool hasOwnTarget = false;
        bool ownTargetStuck = false;   // out of reach, unseen, or held off it this tick
        bool tankTargetUsable = false; // the tank fights a living hostile on this map
        bool tankTargetIsOwn = false;  // the enemy the tank fights is already this bot's target
        std::uint32_t stuckMs = 0;     // how long the own target has been stuck (0: not read yet)
    };

    inline bool MeleeTakesTankTarget(MeleeTankFallbackFacts const& f)
    {
        return f.meleeDamageDealer && f.hasOwnTarget && f.ownTargetStuck && f.tankTargetUsable &&
            !f.tankTargetIsOwn && f.stuckMs >= kMeleeTankFallbackMs;
    }
}
