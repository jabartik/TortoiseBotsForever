#pragma once

#include <cstdint>
#include <ctime>

namespace ai
{
    // The area-spell clock of a mage (Blizzard, Flamestrike): one clock per
    // fight. It starts at the first engage and stays while the same fight goes
    // on. "Same fight" = less than kMageFightGapSeconds without combat since
    // the last tick in combat. Pull orders and combat re-entries inside a fight
    // only touch the last-seen time; a new fight (a longer gap) starts the
    // clock again. The shared "combat start time" value is left alone: stuck
    // guards and the pull window read it and need its restarts.
    //
    // Pure state, no core includes; exercised by tools/test_mage_fight_clock_policy.cpp.
    constexpr unsigned kMageFightGapSeconds = 5;
    constexpr unsigned kMageAreaSpellOpenerSeconds = 10; // tank gets the pack first (unchanged)
    constexpr unsigned kFrostBlizzardPackTargets = 5;    // frost: Blizzard above Flamestrike from this many targets

    struct MageFightClock
    {
        std::time_t start = 0;    // 0: no fight seen yet
        std::time_t lastSeen = 0; // last tick in combat (or engage)

        // Call on every tick in combat state and on every engage/re-entry.
        void Touch(std::time_t now)
        {
            if (!start || now < lastSeen || (now - lastSeen) >= static_cast<std::time_t>(kMageFightGapSeconds))
                start = now;
            lastSeen = now;
        }

        unsigned Elapsed(std::time_t now) const
        {
            return (start && now >= start) ? static_cast<unsigned>(now - start) : 0;
        }

        // The area-spell gate: the fight is old enough for the opener to be over.
        bool OpenerOver(std::time_t now) const
        {
            return start && Elapsed(now) > kMageAreaSpellOpenerSeconds;
        }
    };

    // Frost: Blizzard outranks Flamestrike on a pack of kFrostBlizzardPackTargets or more.
    inline bool FrostBlizzardOutranksFlamestrike(unsigned targets)
    {
        return targets >= kFrostBlizzardPackTargets;
    }
}
