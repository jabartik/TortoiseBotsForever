#pragma once

#include "PartyRaisePolicy.h"

// Coming back together in a party led by a real player (design 24 Dec, R2/R3).
// A bot revived by a release waits at the entrance until the player is alive
// and the way to him is free, or joins the walk to raise him. A living bot never follows a dead player through
// a pack. The mark clears within 30 yd of the player, on any movement order,
// on death, on leaving the map or when the scope ends. The ghost outdoors is
// PartyGhostPolicy.h.
//
// Pure and core-free: forever/tools/test_party_res_policy.cpp includes it.

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace TortoiseBots
{
namespace partyreturn
{
    inline constexpr float kClearYd = 30.0f;
    inline constexpr std::uint32_t kMessageMs = 120000;
    inline constexpr std::uint32_t kWipeWaitMs = 60000;
    inline constexpr float kRaiseCompanyStopYd = 7.5f;
    inline constexpr float kRaiseCompanyFollowYd = 10.0f;

    inline bool Hold(bool marked, bool playerAlive, bool wayFree, bool withRaiser = false)
    {
        return marked && !withRaiser && !(playerAlive && wayFree);
    }

    inline bool RaiseCompanyApplies(partyraise::RaiseScope scope, bool unreleased, bool sameInstance, bool ordered,
        bool hasRaiser)
    {
        return scope == partyraise::RaiseScope::Dungeon && unreleased && sameInstance && !ordered && hasRaiser;
    }

    class RaiseCompanyWait
    {
    public:
        bool Started() const { return death_.first != 0; }
        void Reset() { death_ = {}; }

        void Start(partyraise::RaiseTargetKey const& death, std::uint32_t now)
        {
            if (death != death_)
            {
                death_ = death;
                since_ = now;
            }
        }

        bool Waiting(partyraise::RaiseTargetKey const& death, std::uint32_t now, float farthestYd)
        {
            Start(death, now);
            return farthestYd > kClearYd && now - since_ < kWipeWaitMs;
        }

    private:
        partyraise::RaiseTargetKey death_{};
        std::uint32_t since_ = 0;
    };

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

    struct HealerReturnAttempt
    {
        using Party = std::pair<std::uint64_t, std::uint64_t>;
        Party party;
        std::pair<std::uint32_t, std::uint32_t> copy;
        std::uint32_t releaseDeath = 0;
        std::optional<partyraise::RaiseSpot> entrance = std::nullopt;
        unsigned deaths = 0;
        bool landing = true, told = false;

        void Land(partyraise::RaiseSpot const& at)
        {
            landing = false;
            if (entrance && partyraise::RaiseSpotYd(*entrance, at) <= kLeftEntranceYd)
                return;
            entrance = at;
            deaths = 0;
            told = false;
        }

        void Died(std::uint32_t serial)
        {
            if (!landing && serial - releaseDeath == 1 && deaths < 2)
                ++deaths;
        }
    };

    inline constexpr char kHealerParkedLine[] = "I died twice on the way back. I will wait at the entrance. "
        "Use .bot summon to regroup.";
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
}
}
