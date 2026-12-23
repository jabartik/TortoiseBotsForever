#pragma once

#include <cstdint>

// A rogue's own-accord Stealth against the party's fight. A stealthed bot casts only openers and does not swing, and
// an opener can be held back (a mob the tank has not touched reads full threat), so a Stealth taken or kept while the
// party is attacked can leave the rogue idle for the whole fight. Pure values, tested on their own
// (tools/test_rogue_stealth_policy.cpp).

namespace TortoiseBots
{

// How long an own-accord Stealth may sit through a party fight: the openers get this long first.
inline constexpr std::uint32_t kRogueStealthPartyFightMs = 1500;

inline bool AutoStealthAllowed(bool selfInCombat, bool partyFighting)
{
    return !selfInCombat && !partyFighting;
}

// `ownAccord`: the bot stealthed by its own row, not on a player's order.
inline bool LeaveStealthForPartyFight(bool ownAccord, bool partyFighting, std::uint32_t fightingForMs)
{
    return ownAccord && partyFighting && fightingForMs >= kRogueStealthPartyFightMs;
}

} // namespace TortoiseBots
