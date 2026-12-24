#pragma once

#include <cstdint>

// The paladin's Hammer of Justice as a cast stopper, and the emergency stun
// the protection paladin keeps while a mana user attacks.
// Pure functions (tools/test_paladin_stun_policy.cpp).

namespace TortoiseBots
{

inline bool PaladinEmergencyStun(std::uint32_t selfHealthPct, std::uint32_t selfManaPct, std::uint32_t lowHealthPct)
{
    return selfHealthPct < lowHealthPct && selfManaPct > 10;
}

// Whose cast is his business: his own target's, and for a tank also another enemy's cast at a party member. Never a
// creature that is not in combat yet: its ambient channel is no threat, and the stun would open the pull.
// There is no mana floor beside the price itself: the stun costs less than one threat spell (a Judgement).
inline bool PaladinStunConsiders(bool isCurrentTarget, bool isTank, bool castsAtMember, bool engaged)
{
    return engaged && (isCurrentTarget || (isTank && castsAtMember));
}

}  // namespace TortoiseBots
