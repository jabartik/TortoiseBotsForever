#pragma once

#include "PartyRaisePolicy.h"
#include "PartyWayPolicy.h"

// Coming back together in a party led by a real player (design 24 Dec, R2/R3).
// A bot revived by a release waits at the entrance until the player is alive
// and the way to him is free, or joins the walk to raise him. A living bot never follows a dead player through
// a pack. The mark clears within 30 yd of the player, on any movement order,
// on death, on leaving the map or when the scope ends. The ghost outdoors is
// PartyGhostPolicy.h.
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
    inline constexpr float kRaiseCompanyStopYd = 7.5f;
    inline constexpr float kRaiseCompanyFollowYd = 10.0f;
    inline constexpr float kHealerWakeReserveYd = 10.0f;
    inline constexpr float kLeftEntranceYd = 10.0f;

    class HealerReturnAttempt
    {
    public:
        struct Route
        {
            std::uint64_t group = 0;
            std::uint64_t leader = 0;
            std::uint32_t map = 0;
            std::uint32_t instance = 0;

            bool operator==(Route const&) const = default;
        };

        void Begin(Route const& route)
        {
            if (route != route_)
            {
                *this = {};
                route_ = route;
            }
        }

        bool IsFor(Route const& route) const { return route.group && route == route_; }
        void AtEntrance(partyraise::WayPoint const& spot)
        {
            if (!Parked() && entrance_ && partyraise::WayDistance(*entrance_, spot) > kLeftEntranceYd)
            {
                deaths_ = 0;
                toldEnemies_ = false;
            }
            entrance_ = spot;
        }

        bool Parked() const { return deaths_ >= 2; }
        void Died()
        {
            if (!Parked())
                ++deaths_;
        }

        bool TakeNotice()
        {
            bool& told = Parked() ? toldParked_ : toldEnemies_;
            if (told)
                return false;
            told = true;
            return true;
        }

    private:
        Route route_{};
        std::optional<partyraise::WayPoint> entrance_;
        unsigned deaths_ = 0;
        bool toldEnemies_ = false;
        bool toldParked_ = false;
    };

    template <class Sees>
    bool HealerRouteWakes(std::vector<ai::StandPullWalkPoint> const& route, ai::StandPullIdlePack pack,
        std::optional<ai::StandPullWalkPoint> const& stealthSpawn, Sees sees)
    {
        if (pack.radius <= 0.0f)
            return false;
        pack.radius += kHealerWakeReserveYd;
        if (partyraise::RaiseRouteWakes(route, pack, sees))
            return true;
        if (!stealthSpawn)
            return false;
        pack.x = stealthSpawn->x;
        pack.y = stealthSpawn->y;
        pack.z = stealthSpawn->z;
        return partyraise::RaiseRouteWakes(route, pack, [](auto const&) { return true; });
    }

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

    inline constexpr char kHealerBlockedLine[] = "Enemies are between me and the party. I will wait for the way to clear.";
    inline constexpr char kHealerParkedLine[] = "I died twice on the way back. I will wait at the entrance.";
}
}
