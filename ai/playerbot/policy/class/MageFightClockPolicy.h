#pragma once

#include <cstddef>
#include <cstdint>
#include <ctime>

namespace ai
{
    // The area-spell clock of a mage (Blizzard, Flamestrike): one clock per
    // fight. It starts at the first engage and stays while the same fight goes
    // on. "Same fight" = less than kMageFightGapSeconds without combat since
    // the last tick in combat. Pull orders and combat re-entries inside a fight
    // only touch the last-seen time; a new fight (a longer gap) starts the
    // clock again. The clock runs on the group's fight (MageFightObserved). The shared "combat start time" value is left alone: stuck
    // guards and the pull window read it and need its restarts.
    //
    // Pure state, no core includes; exercised by tools/test_mage_fight_clock_policy.cpp.
    constexpr unsigned kMageFightGapSeconds = 5;
    constexpr unsigned kMageAreaSpellOpenerSeconds = 10; // tank gets the pack first (unchanged)
    constexpr unsigned kFrostBlizzardPackTargets = 5;    // frost: Blizzard above Flamestrike from this many targets

    struct MageFightClock
    {
        std::time_t start = 0;    // 0: no fight seen yet
        std::time_t lastSeen = 0; // last tick in combat (or engage)

        // Call on every tick in combat state and on every engage/re-entry.
        void Touch(std::time_t now)
        {
            if (!start || now < lastSeen || (now - lastSeen) >= static_cast<std::time_t>(kMageFightGapSeconds))
                start = now;
            lastSeen = now;
        }

        unsigned Elapsed(std::time_t now) const
        {
            return (start && now >= start) ? static_cast<unsigned>(now - start) : 0;
        }

        // The fight is still going on: seen less than the gap ago.
        bool Running(std::time_t now) const
        {
            return start && (now < lastSeen || (now - lastSeen) < static_cast<std::time_t>(kMageFightGapSeconds));
        }

        // The area-spell gate: the fight is old enough for the opener to be over. A fight that ended is no longer open: a
        // new pack that has not been observed yet (it hits only a pet, or the next observation is due) waits for its own clock.
        bool OpenerOver(std::time_t now) const
        {
            return Running(now) && Elapsed(now) > kMageAreaSpellOpenerSeconds;
        }
    };

    // What the observer reads about one other group member (PlayerbotAI::ObserveMageFightClock).
    constexpr float kMageFightMemberRange = 60.0f;
    constexpr unsigned kMageFightObserveMs = 250;

    struct MageFightMemberFacts
    {
        bool alive = false;
        bool sameMap = false;           // same map and same instance
        bool inCombat = false;
        bool enemyAttacksMember = false; // a living enemy attacks a group member (the member's attackers, or its victim attacks it)
        float distance = 0.0f;
    };

    inline bool MemberFightCounts(MageFightMemberFacts const& m)
    {
        return m.alive && m.sameMap && m.inCombat && m.enemyAttacksMember && m.distance <= kMageFightMemberRange;
    }

    // The clock runs on the GROUP's fight: the mage in combat, or a member near him fighting an enemy that attacks a member.
    // A pull order alone (nobody hit yet) is no fight: the tank must have the enemy on him first.
    inline bool MageFightObserved(bool botInCombat, MageFightMemberFacts const* members, std::size_t count)
    {
        if (botInCombat)
            return true;
        for (std::size_t i = 0; i < count; ++i)
            if (MemberFightCounts(members[i]))
                return true;
        return false;
    }

    // At most one observation per kMageFightObserveMs (group members' flags are read, no list is built).
    struct MageFightObserveGate
    {
        bool seen = false;
        std::uint32_t lastMs = 0;
        bool Due(std::uint32_t nowMs)
        {
            if (seen && static_cast<std::uint32_t>(nowMs - lastMs) < kMageFightObserveMs)
                return false;
            seen = true;
            lastMs = nowMs;
            return true;
        }
    };
}
