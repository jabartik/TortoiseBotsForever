#pragma once

// Coming back together in a party led by a real player (design 24 Dec, R2/R3).
// A bot revived by a release waits at the entrance until the player is alive
// and the way to him is free; a living bot never follows a dead player through
// a pack. The mark clears within 30 yd of the player, on any movement order,
// on death, on leaving the map or when the scope ends. Outdoors a ghost waits
// at most 60 s beside a pack and never takes the spirit healer.
//
// Pure and core-free: forever/tools/test_party_res_policy.cpp includes it.

#include <cstdint>
#include <string>

namespace TortoiseBots
{
namespace partyreturn
{
    inline constexpr float kClearYd = 30.0f;
    inline constexpr std::uint32_t kMessageMs = 120000;
    inline constexpr std::uint32_t kWipeWaitMs = 60000;
    inline constexpr std::uint32_t kOutdoorReviveWaitMs = 60000;

    inline bool Hold(bool marked, bool playerAlive, bool wayFree)
    {
        return marked && !(playerAlive && wayFree);
    }

    inline bool Clears(bool marked, bool withinPlayerYd, bool ordered, bool dead, bool leftMap, bool scopeEnded)
    {
        return marked && (withinPlayerYd || ordered || dead || leftMap || scopeEnded);
    }

    inline bool MayFollowDeadPlayer(bool marked, bool targetDead, bool wayWakesPack)
    {
        if (marked)
            return false;
        return !(targetDead && wayWakesPack);
    }

    inline bool PullAllowed(bool marked, bool playerAlive, bool playerSameMap)
    {
        return !marked && playerAlive && playerSameMap;
    }

    inline bool JoinAllowed(bool marked)
    {
        return !marked;
    }

    // Once the way was free the bot walks off; a pack that then stops it must not hear "at the entrance".
    inline constexpr float kLeftEntranceYd = 10.0f;
    inline std::string EntranceLine();

    inline std::string ReturnWaitLine(float movedYd)
    {
        return movedYd > kLeftEntranceYd ? "I stopped on the way, enemies are between us. Come here or use .bot summon."
            : EntranceLine();
    }

    inline bool MessageDue(std::uint32_t nowMs, std::uint32_t toldMs)
    {
        return toldMs == 0 || static_cast<std::uint32_t>(nowMs - toldMs) >= kMessageMs;
    }

    inline std::string EntranceLine()
    {
        return "I am at the entrance, enemies are between us. Come here or use .bot summon.";
    }

    inline bool OutdoorReviveWaitExpired(bool unsafe, std::uint32_t sinceMs, std::uint32_t nowMs)
    {
        return unsafe && static_cast<std::uint32_t>(nowMs - sinceMs) >= kOutdoorReviveWaitMs;
    }
}
}
