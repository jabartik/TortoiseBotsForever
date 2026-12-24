#pragma once

#include <cstdint>

// The protection paladin's Hammer of Justice while a mana user attacks: the
// stun waits for a cast on the current target, but the old emergency stun at
// low health stays. Pure function (tools/test_paladin_stun_policy.cpp).

namespace TortoiseBots
{

inline bool PaladinKeptStunFires(bool castOnTarget, std::uint32_t selfHealthPct, std::uint32_t selfManaPct,
    std::uint32_t lowHealthPct)
{
    return castOnTarget || (selfHealthPct < lowHealthPct && selfManaPct > 10);
}

}  // namespace TortoiseBots
