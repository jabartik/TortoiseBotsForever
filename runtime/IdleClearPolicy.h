#pragma once

// TortoiseBots.Run.HoldClearOfIdle and TortoiseBots.Run.RestChaseClear (on and off by default): no start of a chase that ends inside
// the waking range of a pack nobody has pulled. HoldClearOfIdle: after a stand pull's hold lets the tank go, the tank and the
// melee members (Scholomance step 223: released, the tank and the priest ended 13.7 yd from the next pack, which woke and killed
// the tank). RestChaseClear: while the run rests or gathers, every member, ranged and healers included (Scholomance 103/125: the
// party ran from its rest spot into a sleeping pack). Pure; tools/test_idle_clear_policy.cpp, tools/test_rest_chase_clear_policy.cpp.

#include "../ai/playerbot/policy/combat/StandPullLeashPolicy.h"
#include "../ai/playerbot/policy/combat/RangedApproachPolicy.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace ai
{
constexpr float kIdleClearSlackYd = 2.0f;           // over the pack's waking range (the glue's StandPullIdlePackRadius)
constexpr std::uint32_t kIdleClearStallMs = 6000;   // nothing in reach this long while the party takes damage: the rule is off
constexpr std::uint32_t kIdleClearGapMs = 2000;     // no walk held for this long: the clock starts again
constexpr float kIdleClearClimbHeightYd = 6.0f;     // more than this above or below the bot is another floor
constexpr float kIdleClearClimbRouteFactor = 2.0f;  // the route is longer than this times the straight line ...
constexpr float kIdleClearClimbRouteSlackYd = 10.0f; // ... plus this
constexpr std::uint32_t kIdleClearClimbMs = 8000;   // the first 8 s the target is in combat with the party
constexpr std::size_t kIdleClearClimbClocks = 32;   // targets remembered per party

constexpr float kPlayerChaseLimitYd = 20.0f;
constexpr float kPlayerRunnerReturnYd = 15.0f;
constexpr std::uint32_t kOpeningHoldMs = 6000;

inline bool PlayerChaseChecksPacks(float botYd, float endYd)
{
    return endYd > kPlayerChaseLimitYd && endYd > botYd;
}
inline bool OpeningHold(float tankYd, float playerYd, float sleeperYd, float wakeYd, bool ended, std::uint32_t ageMs) {
    return ageMs < kOpeningHoldMs && tankYd > 8.f && playerYd > 8.f && !ended && wakeYd > 0.f && sleeperYd <= wakeYd + 5.f;
}

inline bool PlayerChaseHoldsRunner(bool held, bool fleeing, float targetYd, float endYd)
{
    return targetYd > kPlayerRunnerReturnYd && (held || (fleeing && endYd > kPlayerChaseLimitYd));
}

// Only those who walk up to the enemy are held. A ranged member or a healer is left alone.
inline bool IdleClearHolds(bool tank, bool ranged, bool healer)
{
    return tank || (!ranged && !healer);
}

// The live rule a member is asked about: the released stand fight (HoldClearOfIdle: tank and melee only, never a raid) or the
// rest/gather rule (RestChaseClear: every role, raids included, only in Phase::Rest or Phase::Gather and outside a hold or
// event). False: no rule applies, and the chase goes as before.
struct IdleClearRuleFacts
{
    bool holdClearKey = false;  // TortoiseBots.Run.HoldClearOfIdle
    bool restChaseKey = false;  // TortoiseBots.Run.RestChaseClear
    bool playerLed = false;     // a player-led run: neither rule
    bool raid = false;          // the stand rule is off in raids; the rest rule runs there too
    bool phaseRest = false;
    bool phaseGather = false;
    bool holdOrEvent = false;   // a hold or a scripted event: the rest rule is off
    bool standReleased = false; // the stand hold is released for this fight (StandIdleClearNow)
};

inline bool IdleClearRuleActive(IdleClearRuleFacts const& f, bool& restRule)
{
    restRule = false;
    if (f.playerLed)
        return false;
    if (f.restChaseKey && !f.holdOrEvent && (f.phaseRest || f.phaseGather))
    {
        restRule = true;
        return true;
    }
    return f.holdClearKey && f.standReleased && !f.raid;
}

inline bool IdleClearRoleHeld(bool restRule, bool tank, bool ranged, bool healer)
{
    return restRule || IdleClearHolds(tank, ranged, healer);
}

// Whether a member's run rule applies to the fight it sees (TbRun.cpp IdleClearOfMember): the rest rule counts from the
// moment any living member of the run's party (pets too) is in combat; the stand rule only while the member or the lead
// fights, as before.
inline bool IdleClearFightGate(bool restRule, bool memberInCombat, bool leadInCombat, bool partyInCombat)
{
    return restRule ? partyInCombat : (memberInCombat || leadInCombat);
}

// Where a reach's walk really ends for the idle-clear rule (ReachTargetActions.h Execute): a melee reach ends in melee
// reach (0); a ranged reach in line of sight stops at its approach band inside the range (RangedApproachStopDistance
// less the contact distance); a hostile target out of sight is not reached where the bot stands, its walk goes on to
// get sight, so the walk is judged at its end near the target (0).
inline float IdleClearReachStopYd(float range, bool inLos, float contactDistance)
{
    if (range <= 0.0f || !inLos)
        return 0.0f;
    float const stop = RangedApproachStopDistance(range) - contactDistance;
    return stop > 0.0f ? stop : 0.0f;
}

// Whether a party member counts as reaching an attacker for the 6 s release (ReachTargetActions.cpp
// IdleClearPartyInReach): a tank or melee member within melee reach can hit it from where he stands. A ranged damage
// dealer or healer does not count, even when the attacker is on him and in his spell range and sight.
inline bool IdleClearMeleeReaches(bool tank, bool ranged, bool healer, bool withinMelee)
{
    return IdleClearHolds(tank, ranged, healer) && withinMelee;
}

inline bool IdleClearInside(StandPullWalkPoint const& p, StandPullIdlePack const& pack)
{
    return StandPullLeashDistance(p.x, p.y, p.z, pack.x, pack.y, pack.z) < pack.radius + kIdleClearSlackYd;
}

// Where a chase of `to` ends: `stopYd` short of it, at `from` when that is reached already.
inline StandPullWalkPoint IdleClearWalkEnd(StandPullWalkPoint const& from, StandPullWalkPoint const& to, float stopYd)
{
    float const yd = StandPullLeashDistance(from.x, from.y, from.z, to.x, to.y, to.z);
    if (yd <= stopYd)
        return from;
    float const t = (yd - stopYd) / yd;
    return StandPullWalkPoint{from.x + t * (to.x - from.x), from.y + t * (to.y - from.y), from.z + t * (to.z - from.z)};
}

// Whether a chase ending at `end` is refused: the place lies in the range of an idle pack that `seen` it (a pack behind a wall
// does not count), also a range the member stands in already. The healer comes first (`hurtsHealer`: the target has a healer of
// the party as its victim) and a player's order always runs.
template <class Seen>
inline bool IdleClearEndHeld(StandPullWalkPoint const& end, std::vector<StandPullIdlePack> const& packs, bool hurtsHealer,
    bool playerOrdered, Seen seen)
{
    if (hurtsHealer || playerOrdered)
        return false;
    for (StandPullIdlePack const& pack : packs)
        if (IdleClearInside(end, pack) && seen(pack))
            return true;
    return false;
}

// The way out, one per fight: a party that stands and is shot (no member has an attacker in reach for kIdleClearStallMs while
// its health falls) is held no longer.
struct IdleClearStall
{
    bool off = false;
    bool hurt = false;              // the party's health fell since startMs
    std::uint32_t startMs = 0;
    std::uint32_t lastMs = 0;       // 0: never asked
    std::uint64_t health = 0;       // the party's health at lastMs
};

// Asked while a walk is held. True once the rule is off for the fight.
inline bool IdleClearStallTick(IdleClearStall& s, bool inReach, std::uint64_t health, std::uint32_t nowMs)
{
    if (s.off)
        return true;
    if (inReach || s.lastMs == 0 || nowMs - s.lastMs > kIdleClearGapMs)
    {
        s.startMs = nowMs;
        s.hurt = false;
    }
    else if (health < s.health)
        s.hurt = true;
    s.lastMs = nowMs;
    s.health = health;
    s.off = s.hurt && nowMs - s.startMs >= kIdleClearStallMs;
    return s.off;
}

// Whether a chase of a hostile on another floor is held for the first kIdleClearClimbMs: more than 6 yd above or below
// the member and a walking route longer than twice the straight line plus 10 yd. A player's or the run's own order, a
// target attacking a healer, a target not in combat with the party, the key off and the 8 s over all free it.
inline bool IdleClearClimbHeld(bool keyOn, bool ordered, bool hurtsHealer, bool fightsParty, float heightYd, float routeYd,
    float straightYd, std::uint32_t inCombatMs)
{
    if (!keyOn || ordered || hurtsHealer || !fightsParty)
        return false;
    if (!(std::fabs(heightYd) > kIdleClearClimbHeightYd))
        return false;
    if (!(routeYd > kIdleClearClimbRouteFactor * straightYd + kIdleClearClimbRouteSlackYd))
        return false;
    return inCombatMs < kIdleClearClimbMs;
}

// One target's first-in-combat clock, keyed by party: the lead bot's memory shares it across the party, so every
// member reads the same start.
struct IdleClearClimbClock
{
    std::uint64_t target = 0;
    std::uint64_t party = 0;
    std::uint32_t sinceMs = 0;
    std::uint32_t seenMs = 0;
};

// How long (ms) `target` has been in combat with `party`, starting the clock on the first ask; 0 for a new clock or
// one not in combat (which also forgets it, so a later fight starts anew). Other parties' entries are dropped.
inline std::uint32_t IdleClearClimbElapsedMs(std::vector<IdleClearClimbClock>& clocks, std::uint64_t party,
    std::uint64_t target, bool fightsParty, std::uint32_t nowMs)
{
    clocks.erase(std::remove_if(clocks.begin(), clocks.end(), [&](IdleClearClimbClock const& c) {
        return c.party != party || (c.target == target && !fightsParty);
    }), clocks.end());
    if (!fightsParty || target == 0)
        return 0;
    for (IdleClearClimbClock& c : clocks)
        if (c.target == target)
        {
            c.seenMs = nowMs;
            return nowMs - c.sinceMs;
        }
    if (clocks.size() >= kIdleClearClimbClocks)
    {
        auto oldest = std::min_element(clocks.begin(), clocks.end(),
            [](IdleClearClimbClock const& a, IdleClearClimbClock const& b) { return a.seenMs < b.seenMs; });
        if (oldest != clocks.end())
            clocks.erase(oldest);
    }
    clocks.push_back(IdleClearClimbClock{target, party, nowMs, nowMs});
    return 0;
}

constexpr std::uint32_t kIdleClearChaseLookMs = 500;
constexpr std::uint32_t kIdleClearChaseRetryMs = 2000;

enum class IdleClearChaseVictim { None, Tank, Party, Other };
enum class IdleClearChaseRetry { Normal, Hold, Allow };

inline bool IdleClearChaseCanStop(IdleClearChaseVictim victim, bool inMelee, bool ordered)
{
    return !inMelee && !ordered && (victim == IdleClearChaseVictim::None || victim == IdleClearChaseVictim::Tank);
}

inline IdleClearChaseRetry IdleClearChaseRetryFor(IdleClearChaseVictim victim, bool inMelee, bool ordered)
{
    if (inMelee || ordered)
        return IdleClearChaseRetry::Normal;
    return victim == IdleClearChaseVictim::Party ? IdleClearChaseRetry::Allow : IdleClearChaseRetry::Hold;
}

struct IdleClearChaseStop
{
    std::uint64_t target;
    std::uint32_t ms;
};

struct IdleClearChaseMemory
{
    std::optional<std::uint32_t> lookMs;
    std::uint64_t fight = 0;
    std::vector<IdleClearChaseStop> stops;
};

inline bool IdleClearChaseLookDue(IdleClearChaseMemory& m, std::uint32_t nowMs)
{
    if (m.lookMs && nowMs - *m.lookMs < kIdleClearChaseLookMs)
        return false;
    m.lookMs = nowMs;
    return true;
}

inline void IdleClearChaseStopped(IdleClearChaseMemory& m, std::uint64_t fight, std::uint64_t target, std::uint32_t nowMs)
{
    if (m.fight != fight)
    {
        m.fight = fight;
        m.stops.clear();
    }
    m.stops.erase(std::remove_if(m.stops.begin(), m.stops.end(), [&](IdleClearChaseStop const& stop) {
        return stop.target == target || nowMs - stop.ms >= kIdleClearChaseRetryMs;
    }), m.stops.end());
    m.stops.push_back({target, nowMs});
}

inline bool IdleClearChaseRetryPending(IdleClearChaseMemory const& m, std::uint64_t fight, std::uint64_t target,
    std::uint32_t nowMs)
{
    return m.fight == fight && std::any_of(m.stops.begin(), m.stops.end(), [&](IdleClearChaseStop const& stop) {
        return stop.target == target && nowMs - stop.ms < kIdleClearChaseRetryMs;
    });
}

// A member's memory of the rule (LastMovement::idleClear). The fight and its way out are kept on the run's lead bot.
struct IdleClearMemory
{
    std::uint64_t fight = 0;        // the released stand fight `stall` is of (the run and its hold)
    IdleClearStall stall;
    std::uint32_t engageMs = 0;     // the last look for an enemy in the tank's reach
    std::vector<IdleClearClimbClock> climb; // first-in-combat clocks by target and party
    IdleClearChaseMemory chase;
};

} // namespace ai
