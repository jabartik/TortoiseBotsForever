#pragma once

#include <cstddef>
#include <cstdint>

// TortoiseBots.Run.TankTakesReachEnemy: a tank whose pick it may not walk to takes an enemy that stands in its melee
// range and attacks the party, and goes back when the pick is in range or the walk is free.
// Pure; tools/test_tank_reach_enemy_policy.cpp.

namespace ai
{
    constexpr std::uint32_t kTankReachRefusedMs = 3000;   // refused this long in a row before the switch
    constexpr std::uint32_t kTankReachStayMs = 3000;      // at least this long on the new target
    constexpr std::uint32_t kTankReachGapMs = 3000;       // not looked at for longer: not "in a row"

    struct TankReachEnemy
    {
        std::uint64_t guid = 0;
        int rank = 0;                  // higher first (tank_hold pickup, healer's attacker, member's, the tank's own)
        float distance = 0.0f;
        bool inMelee = false;
        bool attacksParty = false;
        bool crowdControlled = false;
        bool allowed = false;          // passes the tank's target filters
    };

    struct TankReachFacts
    {
        std::uint64_t pick = 0;        // the tank's normal target
        std::uint64_t fight = 0;       // run + step + pass
        bool pickStronger = false;     // player's order or mark, kill-first or tank_hold row, latched tank post
        bool pickInMelee = false;
        bool walkRefused = false;      // the tank's own walk to the pick is refused
    };

    struct TankReachState
    {
        std::uint64_t fight = 0;
        std::uint64_t standIn = 0;     // the enemy taken instead of the pick
        std::uint64_t left = 0;        // the one just given up, until the tank is off it
        std::uint32_t standInMs = 0;
        std::uint32_t refusedMs = 0;
        std::uint32_t seenMs = 0;
        bool refused = false;
    };

    inline bool TankReachEligible(TankReachEnemy const& e)
    {
        return e.attacksParty && !e.crowdControlled && e.allowed;
    }

    inline void TankReachRelease(TankReachState& s)
    {
        if (s.standIn)
            s.left = s.standIn;
        s.standIn = 0;
        s.refused = false;
    }

    // The enemy the tank takes instead of its pick this time; 0: the pick.
    inline std::uint64_t TankReachStandIn(TankReachState& s, TankReachFacts const& f, TankReachEnemy const* enemies,
        std::size_t count, std::uint32_t nowMs)
    {
        if (f.pickStronger || f.fight != s.fight)
        {
            TankReachRelease(s);
            s.fight = f.fight;
            if (f.pickStronger)
                return 0;
        }

        TankReachEnemy const* best = nullptr;   // in melee range
        TankReachEnemy const* held = nullptr;   // the current stand-in, while it may still be fought
        for (std::size_t i = 0; i < count; ++i)
        {
            TankReachEnemy const& e = enemies[i];
            if (!TankReachEligible(e))
                continue;
            if (s.standIn && e.guid == s.standIn)
                held = &e;
            if (e.inMelee && (!best || e.rank > best->rank || (e.rank == best->rank && e.distance < best->distance)))
                best = &e;
        }

        bool const stuck = !f.pickInMelee && f.walkRefused;
        if (s.standIn)
        {
            if (held && nowMs - s.standInMs < kTankReachStayMs)
                return s.standIn;
            bool const again = stuck && f.pick != s.standIn && best;
            if (again && held && held->inMelee && best->rank <= held->rank)
                return s.standIn;
            if (!again)
            {
                TankReachRelease(s);
                return 0;
            }
            // The walk is still refused: a more urgent enemy, or the next one after this one died or broke off.
            s.left = s.standIn;
            s.standIn = best->guid;
            s.standInMs = nowMs;
            return s.standIn;
        }

        if (!stuck || !best)
        {
            s.refused = false;
            return 0;
        }
        if (!s.refused || nowMs - s.seenMs > kTankReachGapMs)
        {
            s.refused = true;
            s.refusedMs = nowMs;
        }
        s.seenMs = nowMs;
        if (nowMs - s.refusedMs < kTankReachRefusedMs)
            return 0;
        s.standIn = best->guid;
        s.standInMs = nowMs;
        s.left = 0;
        return s.standIn;
    }

    // A melee damage dealer under the run's focus order, whose walk to the focus is refused too, fights the enemy a tank
    // took instead; he is back on the focus once it is reachable or the tank is off that enemy.
    constexpr std::uint32_t kTankReachFollowGapMs = 5000;   // his assist pick is asked less often than the tank's

    struct TankReachFollowFacts
    {
        std::uint64_t focus = 0;       // the dealer's ordered target
        std::uint64_t enemy = 0;       // the enemy a tank is on instead of its pick, if the dealer may fight it; 0: none
        std::uint64_t fight = 0;
        bool meleeDealer = false;      // neither tank, healer nor ranged
        bool focusInMelee = false;
        bool walkRefused = false;      // the dealer's own walk to the focus is refused
    };

    struct TankReachFollowState
    {
        std::uint64_t focus = 0;
        std::uint64_t fight = 0;
        std::uint32_t refusedMs = 0;
        std::uint32_t seenMs = 0;
        bool refused = false;
    };

    inline bool TankReachFollows(TankReachFollowState& s, TankReachFollowFacts const& f, std::uint32_t nowMs)
    {
        if (f.focus != s.focus || f.fight != s.fight)
        {
            s.focus = f.focus;
            s.fight = f.fight;
            s.refused = false;
        }
        if (!f.meleeDealer || f.focusInMelee || !f.walkRefused)
        {
            s.refused = false;
            return false;
        }
        if (!s.refused || nowMs - s.seenMs > kTankReachFollowGapMs)
        {
            s.refused = true;
            s.refusedMs = nowMs;
        }
        s.seenMs = nowMs;
        return f.enemy && f.enemy != f.focus && nowMs - s.refusedMs >= kTankReachRefusedMs;
    }

    // Whether the tank changes target from `current` to its tank target because of this rule, holding `current` or not.
    inline bool TankReachSwitches(TankReachState& s, std::uint64_t current, std::uint64_t tankTarget)
    {
        if (s.left != current)
            s.left = 0;
        if (!tankTarget || current == tankTarget)
            return false;
        return tankTarget == s.standIn || (s.left && current == s.left);
    }
}
