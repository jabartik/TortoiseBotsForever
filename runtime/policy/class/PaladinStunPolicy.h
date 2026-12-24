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

// The stun must leave the threat floor (AiPlayerbot.LowMana, where Hammer of the Righteous stops too).
inline bool PaladinStunAffordable(std::uint32_t mana, std::uint32_t maxMana, std::uint32_t cost, std::uint32_t floorPct)
{
    return std::uint64_t(mana) >= std::uint64_t(cost) + std::uint64_t(maxMana) * floorPct / 100;
}

// Whose cast is his business: his own target's, and for a tank also another enemy's cast at a party member.
inline bool PaladinStunConsiders(bool isCurrentTarget, bool isTank, bool castsAtMember)
{
    return isCurrentTarget || (isTank && castsAtMember);
}

}  // namespace TortoiseBots
