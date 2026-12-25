#pragma once

#include <cstdint>

// Value rules of druid rotation rows, free of core types so they are tested on their own.

namespace ai
{
    // Demoralizing Roar and Demoralizing Shout do not add up: the stronger attack power reduction stays, so a roar under
    // a shout at least as strong never sticks. Both values are the (negative) attack power change; 0 is no shout.
    inline bool ShoutCoversRoar(std::int32_t shoutAmount, std::int32_t roarAmount)
    {
        return shoutAmount < 0 && shoutAmount <= roarAmount;
    }

    // Cat's Ferocious Bite at five points when Rip is absent (a bleed-immune target). With a 12 s Rip the cat reaches
    // five points only about a second before Rip expires, so a timed bite while Rip has 4 s or more left never happens;
    // when Rip is missing and castable, Rip is the better finisher and outranks the bite. Dying targets use the execute
    // bite instead.
    inline bool ShouldBiteWithoutRip(bool hasRip) { return !hasRip; }

    // Shifting Power gives 40 energy: used at 50 or less.
    constexpr std::uint32_t kCatShiftingPowerMaxEnergy = 50;
    inline bool ShouldShiftForEnergy(std::uint32_t energy) { return energy <= kCatShiftingPowerMaxEnergy; }
}
