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

    // Cat's timed Ferocious Bite at five points: without a Rip on the target at once, with one when it has 4 s or more
    // left and the energy is there.
    constexpr std::int32_t kCatBiteMinRipLeftMs = 4000;
    constexpr std::uint32_t kCatBiteMinEnergy = 60;
    inline bool ShouldTimedBite(bool hasRip, std::int32_t ripLeftMs, std::uint32_t energy)
    {
        return !hasRip || (ripLeftMs >= kCatBiteMinRipLeftMs && energy >= kCatBiteMinEnergy);
    }

    // Shifting Power gives 40 energy: used at 50 or less.
    constexpr std::uint32_t kCatShiftingPowerMaxEnergy = 50;
    inline bool ShouldShiftForEnergy(std::uint32_t energy) { return energy <= kCatShiftingPowerMaxEnergy; }
}
