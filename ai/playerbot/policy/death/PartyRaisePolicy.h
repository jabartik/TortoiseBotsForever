#pragma once

// A dead party member in a party led by a real player (design 24 Dec, R1).
// Inside a five-man dungeon a healer goes to a body farther than SightDistance
// when nobody on the map is fighting; outdoors the same rule stops at
// ReactDistance. The player is raised before a nearer bot, a body whose way
// wakes an idle pack is passed over for 10 s, and a raiser below the spell's
// mana does not walk (its follow stands down for at most 60 s per body so
// drinking can happen).
//
// Pure and core-free: forever/tools/test_party_res_policy.cpp includes it.
// The glue owns the world reads (master, group, map, spells, packs).

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace partyraise
{
    enum class RaiseScope : std::uint8_t
    {
        None,
        Dungeon,
        Outdoors,
    };

    inline constexpr std::uint32_t kBlockedMs = 10000;
    inline constexpr std::uint32_t kManaHoldMs = 60000;
    inline constexpr std::uint32_t kDeadBoundMs = 300000;
    // A creature wakes on a member from up to ~45-50 yd (attack distance cap plus both bodies' reaches).
    inline constexpr float kMaxWakeYd = 52.0f;
    inline constexpr float kMinLegYd = 5.0f;

    inline RaiseScope RaiseScopeFor(bool realPlayerMaster, bool masterInGroup, bool inFiveManDungeon,
        bool inRaid, bool inBattleground, bool inLiveRun)
    {
        if (!realPlayerMaster || !masterInGroup || inRaid || inBattleground || inLiveRun)
            return RaiseScope::None;
        return inFiveManDungeon ? RaiseScope::Dungeon : RaiseScope::Outdoors;
    }

    struct RaiseCandidate
    {
        std::uint64_t bodyKey = 0;
        bool isPlayer = false;
        float distanceYd = 0.0f;
        bool deadUnreleased = false;
        bool skipped = false;
        bool sameInstanceCopy = false;
    };

    struct RaiseFacts
    {
        RaiseScope scope = RaiseScope::None;
        bool botInCombat = false;
        bool livingMemberFighting = false;
        float sightYd = 60.0f;
        float outdoorYd = 150.0f;
    };

    inline bool RaiseRuleActive(RaiseScope scope, bool botInCombat)
    {
        return scope != RaiseScope::None && !botInCombat;
    }

    inline float RaiseLimitYd(RaiseFacts const& f)
    {
        if (f.scope == RaiseScope::None || f.botInCombat || f.livingMemberFighting)
            return f.sightYd;
        if (f.scope == RaiseScope::Outdoors)
            return f.outdoorYd;
        return std::numeric_limits<float>::infinity();
    }

    // The player master first, then the nearest; 0 when no candidate is left.
    inline std::uint64_t PickRaiseTarget(RaiseFacts const& f, std::vector<RaiseCandidate> const& candidates)
    {
        if (!RaiseRuleActive(f.scope, f.botInCombat))
            return 0;
        float const limit = RaiseLimitYd(f);
        std::uint64_t player = 0, nearest = 0;
        float playerDist = 0.0f, nearestDist = 0.0f;
        for (RaiseCandidate const& c : candidates)
        {
            if (!c.bodyKey || !c.deadUnreleased || !c.sameInstanceCopy || c.skipped || c.distanceYd > limit)
                continue;
            if (c.isPlayer)
            {
                if (!player || c.distanceYd < playerDist)
                {
                    player = c.bodyKey;
                    playerDist = c.distanceYd;
                }
            }
            else if (!nearest || c.distanceYd < nearestDist)
            {
                nearest = c.bodyKey;
                nearestDist = c.distanceYd;
            }
        }
        return player ? player : nearest;
    }

    inline bool RaiseSkipActive(std::uint32_t nowMs, std::uint32_t untilMs)
    {
        return untilMs != 0 && static_cast<std::int32_t>(untilMs - nowMs) > 0;
    }

    inline bool RaiseManaShort(int mana, int cost)
    {
        return cost > 0 && mana < cost;
    }

    inline bool RaiseManaHoldActive(bool belowCost, std::uint32_t nowMs, bool latched, std::uint32_t sinceMs)
    {
        return belowCost && latched && static_cast<std::uint32_t>(nowMs - sinceMs) < kManaHoldMs;
    }

    // A walk leg stays short enough that every pack the leg could wake is
    // already inside the idle-pack scan's read (the scan radius is SightDistance).
    inline float RaiseWalkLegYd(float scanRadiusYd)
    {
        float const leg = scanRadiusYd - kMaxWakeYd;
        return leg < kMinLegYd ? kMinLegYd : leg;
    }

    inline std::string RaiseManaLine(std::string const& bodyName)
    {
        return "I need mana first, then I raise " + bodyName + ".";
    }

    inline std::string RaiseEnemiesLine(std::string const& bodyName)
    {
        return "I cannot reach " + bodyName + ", there are enemies in between.";
    }
}
}
