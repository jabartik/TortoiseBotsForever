#pragma once

// TortoiseBots.Run.HoldClearOfIdle and TortoiseBots.Run.RestChaseClear (both default off): no start of a chase that ends inside
// the waking range of a pack nobody has pulled. HoldClearOfIdle: after a stand pull's hold lets the tank go, the tank and the
// melee members (Scholomance step 223: released, the tank and the priest ended 13.7 yd from the next pack, which woke and killed
// the tank). RestChaseClear: while the run rests or gathers, every member, ranged and healers included (Scholomance 103/125: the
// party ran from its rest spot into a sleeping pack). Pure; tools/test_idle_clear_policy.cpp, tools/test_rest_chase_clear_policy.cpp.

#include "../ai/playerbot/policy/combat/StandPullLeashPolicy.h"
#include "../ai/playerbot/policy/combat/RangedApproachPolicy.h"

#include <cstdint>
#include <vector>

namespace ai
{
constexpr float kIdleClearSlackYd = 2.0f;           // over the pack's waking range (the glue's StandPullIdlePackRadius)
constexpr std::uint32_t kIdleClearStallMs = 6000;   // nothing in reach this long while the party takes damage: the rule is off
constexpr std::uint32_t kIdleClearGapMs = 2000;     // no walk held for this long: the clock starts again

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

// A member's memory of the rule (LastMovement::idleClear). The fight and its way out are kept on the run's lead bot.
struct IdleClearMemory
{
    std::uint64_t fight = 0;        // the released stand fight `stall` is of (the run and its hold)
    IdleClearStall stall;
    std::uint32_t engageMs = 0;     // the last look for an enemy in the tank's reach
};

} // namespace ai
