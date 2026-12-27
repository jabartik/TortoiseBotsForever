#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <vector>

// Pure policy for the party around a stand-pull row's stand (issue #945).
//
// A stand-pull row (kPlanFlagStandPull with the move row of its stand right before it) holds the party at the stand
// and pulls the pack from there, so the fight comes to the stairs and the room's other packs sleep. Scholomance
// 897h (2026-12-07, stand 216.9 48.0 above the Reliquary): the tank held the stand both times, but run A's mage walked
// 14 yd ahead into the room during the 6 s patrol hold and started the fight itself, and in run B, 4 s after the
// pullback, the priest, mage, rogue and hunter stood 20-25 yd inside the room (their range/sight approach walked them
// there) and woke the south cluster and the lane patroller: 8-9 units, four dead.
//
// Two rules, both bounded to the row and its stand:
// - the hold: while the row holds at its stand, every member stays within kStandPullHoldYd of it (the run walks the
//   one farthest out back), and the pull waits at most kStandPullGatherMs for that before it goes out anyway; the
//   pull's crowd control goes out only from a caster standing there (DungeonRun::StandPullMembersOut and the cc filter);
// - the leash: for the one fight the row's pullback from the stand opened (DungeonRun::StandLeashTick drops it at that
//   fight's end, with the lead bot off the stand, or with the lead bot dead), a member's walk toward a hostile that is
//   not attacking the party is held whenever it would take the member past the stand's leash. Ranged bots and healers
//   keep kStandPullHoldYd: they shoot from the stand, the pack comes to it. Melee keep the same until the fight has run
//   kStandPullComeMs (a unit that did not come by then will not), then they may step toward it, never past
//   kStandPullChaseYd of the stand; the tank's own target they always reach. A unit attacking a party member is always
//   reached, and with the tank dead or out of the fight nothing is held. A walk toward a unit past the edge is a point
//   move to the edge, never a chase; a held reach issues no walk and ends only its own chase of that target (other
//   movement goes on); a member past the leash is walked back to its edge, by its reach and, when its target is in range
//   and it never reaches, by the per-tick walk back (StandPullLeashWalkBack). The tank is not leashed: it has to pick up
//   what hits another member, and its own shot walk (DME 12-08: 11.9 yd off the stand) does not end the leash (kStandPullTankRoamYd);
//   its reach (StandPullTankReach) is held for the whole fight while the unit it would walk to stands past the chase edge (a unit on
//   another member: past kStandPullTankPickupYd), so the pulled pack comes to the stand (DME 12-08/12-09: the tank fought 12-13.5 yd
//   off it; 12-06 dme-10b: it left the stand once a 10 s window ended). The lead bot's own pullback run is no roam: only
//   kStandPullRoamGraceMs of it past kStandPullTankRoamYd ends the leash.
//   A unit attacking the party is reached from outside the leash only when the member cannot reach it from inside it (the
//   leash plus its reach): DME 12-08 seq 25 the casters stood 13-17 yd out for the whole fight on the tank's target.
//
// kStandPullChaseYd from the Scholomance geometry: the stand stands 22-25 yd from the room's four units, about 18 yd from
// the lane patroller's line (y 29-30) and 28-30 yd from the south cluster (240,30). 10 yd from the stand toward the room
// (227,47) still keeps 16-17 yd off the lane and 21 yd off the south cluster, outside the 18-20 yd a level-58-60 unit
// wakes at against the party's level 60; were the edge 15 yd (232,46), the lane would be 16 yd and the cluster 17 yd away, inside it.
namespace ai
{
    constexpr float kStandPullHoldYd = 6.0f;              // every member this close to the stand (ranged: the whole fight)
    constexpr float kStandPullChaseYd = 10.0f;            // melee toward a unit that did not come: never farther
    constexpr std::uint32_t kStandPullComeMs = 8000;      // the fight's time the pulled units have to come to the stand
    constexpr std::uint32_t kStandPullGatherMs = 10000;   // the pull waits at most this for the members to be at the stand
    constexpr float kStandPullTankRoamYd = 20.0f;         // the lead bot farther than this from the stand: that fight is not the stand's
    constexpr float kStandPullTankPickupYd = 40.0f;       // the tank picks up a unit that is on another member within this of the stand, never past it
    constexpr std::uint32_t kStandPullTankGiveUpMs = 20000; // the tank's hold is released once no unit came within kStandPullChaseYd and none lost hp for this long
    constexpr std::uint32_t kStandPullRoamGraceMs = 15000; // the lead bot may be past kStandPullTankRoamYd this long (its own pullback run) before the leash goes
    constexpr float kStandPullIdlePackMarginYd = 1.0f;    // the floor of the idle-pack margin: the bot's own reach widens it (StandPullTargetNearIdlePack)
    constexpr float kStandPullIdlePackRouteMarginYd = 1.5f; // the idle-pack waking range plus this for the bot's own walk to its hit spot

    // TortoiseBots.Run.IdlePackFloor (on by default): the height rule is a bot-led run's, never a raid's and never a
    // player's group.
    inline bool StandPullIdlePackFloorAllowed(bool keyOn, bool botLedRun, bool raid)
    {
        return keyOn && botLedRun && !raid;
    }

    // The leash a run member's own AI reads (TortoiseBots::run::StandLeashOfMember). on: the member's run is in the fight
    // a stand-pull row's pullback from the stand opened; fightMs: how long that fight has run.
    struct StandPullLeash
    {
        bool on = false;
        float x = 0.0f, y = 0.0f, z = 0.0f;   // the stand
        float holdYd = kStandPullHoldYd;      // the row's stand_leash_yd (StandLeashFor), else kStandPullHoldYd
        std::uint32_t fightMs = 0;
        bool membersSuspended = false; // the lead bot is past kStandPullTankRoamYd of the anchor (the roam grace): no member is held or walked back
        bool suspendedByRelease = false; // the suspension is a release (the stand hold's routine one, the tank's give-up), never the lead bot's roam or a sight pull: a melee member stays with a tank an idle pack still holds
        bool fightBackSplit = false; // emergency release on a fight-back row with the tank past the roam edge: the fight tether moves to the living tank
        bool tankReleased = false; // no unit came to the stand for kStandPullTankGiveUpMs (DungeonRun::StandLeashTick): the tank goes to it
        bool packArrived = false;  // dmn-r10: a unit of the pulled pack stands within kStandPullChaseYd of the stand (DungeonRun::StandLeashAwayTick), latched for the fight
        std::uint32_t giveUpMs = 0; // the give-up's clock (Run::standLeashAwayMs, DungeonRun::StandLeashAwayTick): how long no engaged unit lost hp (running at the stand too, for the stall read), capped at kStandPullTankGiveUpMs
        bool awayPull = false;     // TortoiseBots.Run.StandPullAwayLocate: the lead bot's off-lap pull is in flight; its actual walk is route-guarded
    };

    // One walk the member's reach would make toward a hostile.
    struct StandPullReachFacts
    {
        bool melee = false;
        float bx = 0.0f, by = 0.0f, bz = 0.0f;   // the member
        float tx = 0.0f, ty = 0.0f, tz = 0.0f;   // its target
        float reachYd = 0.0f;                    // the spell range, or the melee reach
        bool targetHitsParty = false;            // the target's victim is a party member (or its pet)
        bool tanksTarget = false;                // the target is the tank's own victim
        bool tankFighting = false;               // the tank is alive and in the fight
        bool pointSees = true;                   // the point the member would stand on (its edge point, or where it stands on it) sees the target
        bool fleeing = false;                    // the target runs from the fight (the core's flee state, or the low-hp flee for help): the tank goes after it
        bool targetNearIdlePack = false;         // the target stands within an idle unit's waking range plus the bot's reach (at least kStandPullIdlePackMarginYd)
        bool tankReaches = false;                // the tank stands within its own melee reach of the target: the core's reach is not asked for it, so no walk is prevented
        bool idlePackWalkEnters = false;         // the bot's own way to its hit spot enters an idle unit's waking range plus kStandPullIdlePackRouteMarginYd
    };

    enum class StandPullReach : std::uint8_t { Free, Hold, EdgeMove, WalkBack };

    inline float StandPullLeashDistance(float ax, float ay, float az, float bx, float by, float bz)
    {
        float const dx = ax - bx, dy = ay - by, dz = az - bz;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    // Whether the tank still holds the fight the leash was armed for (StandPullFacts::tankFighting): alive and in combat,
    // or alive with the pull just gone out and no fight yet (fightMs 0: the tank's shot has not put it in combat). Before
    // r5 the window between the pull order and the tank's combat was free: the party walked out to the pulled unit.
    inline bool StandPullTankHolds(bool tankAlive, bool tankInCombat, std::uint32_t fightMs)
    {
        return tankAlive && (tankInCombat || fightMs == 0);
    }

    // dmn-r9c (DMN step 11, dmn-diag1 2026-12-11): the party's pull window (the "wait for attack" join delay after the tank's pull) under
    // a stand pull's leash. Its "keep safe distance" walk (WaitForAttackKeepSafeDistanceAction: a point 23.5-26 yd from the pulled unit,
    // or from the tank it runs to, on any side that sees it) knows no stand: from the DMN ramp foot it walked the priest, rogue, hunter
    // and mage 14-26 yd down onto the loop floor in 4 s, next to pull group 16. And the window zeroed the healer's heals for 8 s (the
    // healer exemption needs RunHealOnly, which the port never sets): the tank was at 36% before anyone joined.
    // Holds: the leash is on for this fight, its members are not suspended, and the tank holds the fight (StandPullTankHolds).
    inline bool StandPullLeashHoldsPullWindow(StandPullLeash const& l, bool tankFighting)
    {
        return l.on && !l.membersSuspended && tankFighting;
    }

    // The pull window's safe-distance walk is off for every member but the run's lead bot while the leash holds the window: the member
    // stays at the stand. The lead bot is the leash's tank (the run's leader), not the tank role: a second tank-role member is held
    // like any other, and a lead bot of another role walks as before.
    inline bool StandPullSafeDistanceWalkOff(StandPullLeash const& l, bool tankFighting, bool isLead)
    {
        return !isLead && StandPullLeashHoldsPullWindow(l, tankFighting);
    }

    // What a healer may still do in the pull window while the leash holds it: its heals and defensive support on the party (shields,
    // dispels) and the walk those need pass the wait; its damage (Judgement, the melee weave) waits like everyone else's.
    enum class StandPullHealerAct : std::uint8_t { Offensive, Support };

    inline bool StandPullHealerPassesWait(StandPullLeash const& l, bool tankFighting, bool isHealer, StandPullHealerAct act)
    {
        return isHealer && act == StandPullHealerAct::Support && StandPullLeashHoldsPullWindow(l, tankFighting);
    }

    // One idle unit's aggro circle as the support walk reads it: alive, hostile, and nobody has pulled it (no victim).
    struct StandPullIdlePack
    {
        float x = 0.0f;
        float y = 0.0f;
        float radius = 0.0f; // the range it wakes on the member (PullAggroEstimatePolicy.h AggroWakeRangeYd)
        float z = 0.0f;      // the unit's own height: the reach is measured in 3D, as the core's is
        std::uint64_t id = 0; // the unit's guid key, for a reader that keeps what it learnt about this one unit
        float floorYd = 0.0f; // height gap across which it still wakes; 0: any height
    };

    // The pull window's exemption lets a healer's support walk through, and the reach keeps its chosen casting point even when the
    // path to it crosses an idle pack's aggro range (the path walk's safer-point step-back has none to offer around a corner, and
    // the straight line to the point need not be the route the walk takes). Walking there aggroed the pack next to the stand while
    // the rest of the party still waited. The walk's whole route is checked, segment by segment, in 3D (the core's own aggro reach
    // is): not dispatched, the healer stays at the stand and heals what is in reach. A member already inside the range may step
    // away, not in (the walk's own ApproachPointClearOfPack rule); that escape is only for a member the pack already reaches, and
    // it ends once the route steps outside the range: coming back in would wake the pack where it never woke before.
    struct StandPullWalkPoint
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    // 3D distance from the segment a-b to p: the walk's whole line, not only its end point, and its height as well as its
    // ground position (a route that descends on a unit from a ledge above closes that distance without moving horizontally).
    inline float StandPullSegmentDistanceYd(StandPullWalkPoint const& a, StandPullWalkPoint const& b,
        StandPullWalkPoint const& p)
    {
        float const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
        float const lengthSq = dx * dx + dy * dy + dz * dz;
        float t = lengthSq > 0.0f ? ((p.x - a.x) * dx + (p.y - a.y) * dy + (p.z - a.z) * dz) / lengthSq : 0.0f;
        t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
        float const ex = p.x - (a.x + t * dx), ey = p.y - (a.y + t * dy), ez = p.z - (a.z + t * dz);
        return std::sqrt(ex * ex + ey * ey + ez * ez);
    }

    // The part of the leg a-b inside the enemy's height limit (false: none of it). floorYd <= 0: any height, the whole leg.
    inline bool StandPullLegOnFloor(StandPullWalkPoint const& a, StandPullWalkPoint const& b, float packZ,
        float floorYd, StandPullWalkPoint& from, StandPullWalkPoint& to)
    {
        if (floorYd <= 0.0f)
        {
            from = a;
            to = b;
            return true;
        }
        float t0 = 0.0f, t1 = 1.0f;
        float const dz = b.z - a.z;
        if (dz == 0.0f)
        {
            if (std::fabs(a.z - packZ) > floorYd)
                return false;
        }
        else
        {
            float const low = (packZ - floorYd - a.z) / dz;
            float const high = (packZ + floorYd - a.z) / dz;
            float const enter = low < high ? low : high;
            float const leave = low < high ? high : low;
            t0 = enter > t0 ? enter : t0;
            t1 = leave < t1 ? leave : t1;
            if (t0 > t1)
                return false;
        }
        from = StandPullWalkPoint{a.x + t0 * (b.x - a.x), a.y + t0 * (b.y - a.y), a.z + t0 * dz};
        to = StandPullWalkPoint{a.x + t1 * (b.x - a.x), a.y + t1 * (b.y - a.y), a.z + t1 * dz};
        return true;
    }

    // Whether any segment of the route (the member first, the destination last) passes one idle pack's aggro range and comes
    // closer to it than the member already stands. The range is 3D like the pack's reach: descending from a ledge above a unit
    // to its floor closes the distance even when the horizontal separation never shrinks. Per pack, so a caller can read a unit
    // and ask at once: the guard over the whole read then costs one route per unit and no list of packs to cut short.
    // Only the part of a leg inside the height gap across which the pack wakes counts (StandPullLegOnFloor).
    //
    // The escape allowance ends where the route leaves the circle: a member the pack already reaches may walk out, not in, but a
    // walk that steps out and comes back in is no escape. It could not come closer than its start and still cross the guard, yet
    // it re-enters a range the member never woke the pack in (a wall between them at the start, a sight line the returning leg
    // rounds). Every segment from the one that leaves the circle on is held to the full waking range. The allowance applies only
    // when the start is inside both the range and the height gap.
    inline bool StandPullSupportWalkPassesIdlePack(StandPullWalkPoint const* route, std::size_t routeCount,
        StandPullIdlePack const& pack, float extraYd = 0.0f)
    {
        if (routeCount < 2 || pack.radius <= 0.0f)
            return false;
        float const radius = pack.radius + extraYd;
        StandPullWalkPoint const centre{pack.x, pack.y, pack.z};
        float const here = StandPullLeashDistance(route[0].x, route[0].y, route[0].z, pack.x, pack.y, pack.z);
        bool const inHeight = pack.floorYd <= 0.0f || std::fabs(route[0].z - pack.z) <= pack.floorYd;
        bool escaped = here >= radius || !inHeight;  // the member already stands outside: the full range from the first leg
        float const escapeRadius = radius < here ? radius : here;
        for (std::size_t i = 1; i < routeCount; ++i)
        {
            StandPullWalkPoint from, to;
            if (StandPullLegOnFloor(route[i - 1], route[i], pack.z, pack.floorYd, from, to) &&
                StandPullSegmentDistanceYd(from, to, centre) < (escaped ? radius : escapeRadius))
                return true;
            bool const endInHeight = pack.floorYd <= 0.0f || std::fabs(route[i].z - pack.z) <= pack.floorYd;
            if (!endInHeight ||
                StandPullLeashDistance(route[i].x, route[i].y, route[i].z, pack.x, pack.y, pack.z) >= radius)
                escaped = true;
        }
        return false;
    }

    // The same over a list of packs: every one is asked, never a fixed first few (the creature standing on the route need not come
    // first in the read).
    inline bool StandPullSupportWalkEntersIdlePack(StandPullWalkPoint const* route, std::size_t routeCount,
        StandPullIdlePack const* packs, std::size_t count, float extraYd = 0.0f)
    {
        for (std::size_t p = 0; p < count; ++p)
            if (StandPullSupportWalkPassesIdlePack(route, routeCount, packs[p], extraYd))
                return true;
        return false;
    }

    // The spot a melee bot walks to for its target: its own reach short of the target, on the side the target lies toward
    // the bot (or where the bot already stands when the target is within its reach, so there is no walk to judge).
    inline StandPullWalkPoint StandPullMeleeHitSpot(float bx, float by, float bz, float tx, float ty, float tz, float reachYd)
    {
        float const dx = bx - tx, dy = by - ty, dz = bz - tz;
        float const dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (dist <= reachYd || dist <= 0.0f)
            return StandPullWalkPoint{bx, by, bz};
        float const k = reachYd / dist;
        return StandPullWalkPoint{tx + dx * k, ty + dy * k, tz + dz * k};
    }

    // Whether a unit standing at (tx, ty, tz) stands inside an idle unit's waking range: the range plus the margin, measured in 3D
    // like the core's own reach (a drop from a ledge above a unit closes it without moving horizontally). The margin is the bot's
    // own reach (reachYd: the melee reach, where its walk to the unit ends), at least kStandPullIdlePackMarginYd: a unit 1 yd past
    // the range is still no walk for a bot that would stop a body's reach inside it. Every pack of the read is asked, never a
    // fixed first few; a pack with no range (never awake by proximity) vetoes nothing.
    inline bool StandPullTargetNearIdlePack(float tx, float ty, float tz, StandPullIdlePack const* packs, std::size_t count,
        float reachYd)
    {
        float const margin = reachYd > kStandPullIdlePackMarginYd ? reachYd : kStandPullIdlePackMarginYd;
        for (std::size_t p = 0; p < count; ++p)
        {
            if (packs[p].radius <= 0.0f)
                continue;
            if (packs[p].floorYd > 0.0f && std::fabs(tz - packs[p].z) > packs[p].floorYd)
                continue;
            if (StandPullLeashDistance(tx, ty, tz, packs[p].x, packs[p].y, packs[p].z) <= packs[p].radius + margin)
                return true;
        }
        return false;
    }

    // The idle unit a hold report named, read again on the run's tick: `packQualifies` is its own state (alive, hostile,
    // aggressive and idle), and it still covers the unit when the unit stands inside its waking range plus the tank's reach (the
    // bot read's own margin). A patrol that walked off the unit's spot no longer covers it: the tank is free to reach the unit, so
    // the pause would wait for a pack that is not there.
    inline bool StandPullHoldPackStill(bool packQualifies, float targetFromPackYd, float wakeYd, float reachYd)
    {
        if (!packQualifies || wakeYd <= 0.0f)
            return false;
        float const margin = reachYd > kStandPullIdlePackMarginYd ? reachYd : kStandPullIdlePackMarginYd;
        return targetFromPackYd <= wakeYd + margin;
    }

    // An explicit attack order from a player (or a GM command) is not the run's: player control comes first, so the leash lets that
    // order's walk and chase run as they would without it, while the party's autonomous combat keeps it. The bot's explicit target is
    // the ordered unit, and the order is not the run's own: the run marks the orders it issues as the automated target, and every
    // command commit clears that mark.
    inline bool StandPullPlayerOrder(std::uint64_t explicitTarget, std::uint64_t automatedTarget, std::uint64_t target)
    {
        return target != 0 && explicitTarget == target && explicitTarget != automatedTarget;
    }

    // A player's or GM's own pull order (not the run's or an automatic pull) keeps its target while that pull is active, like an
    // explicit attack order: player control comes first. The pull strategy carries the order's provenance; only its own target
    // is exempt.
    inline bool StandPullPlayerPullOrder(std::uint64_t pullTarget, bool pullPlayerOrdered, std::uint64_t target)
    {
        return pullPlayerOrdered && target != 0 && pullTarget == target;
    }

    // How far from the stand the member may stand: kStandPullHoldYd, or kStandPullChaseYd for melee once the fight has
    // run kStandPullComeMs.
    inline float StandPullLeashLimitYd(StandPullLeash const& l, bool melee)
    {
        return melee && l.fightMs >= kStandPullComeMs ? std::max(kStandPullChaseYd, l.holdYd) : l.holdYd;
    }

    // dmn-r11 (Opus F1): an idle pack unit is one nobody has pulled and that stands awake: no victim, not in combat, not crowd-controlled
    // (the pull's own sheep or sap target beside the stand), not running home. A sapped, polymorphed or evading unit is no pack that
    // wakes at a walk, and counting it held every member's chase for the whole fight.
    inline bool StandLeashUnitIsIdle(bool hasVictim, bool inCombat, bool crowdControlled, bool evading)
    {
        return !hasVictim && !inCombat && !crowdControlled && !evading;
    }

    // A unit that a fighting enemy made belongs to that fight, whatever its own state says: the Illusionary Tutor's Spectral
    // Projections (Scholomance, 11263) stand with no victim and out of combat, and counted as a sleeping pack they blocked the
    // party's own walks to him. makers: the summoner and the creator as looked up (nullptr: none, or gone); fightsParty: this
    // one fights the member's group. A sleeping caster's pet, a script's group with no summoner, a summoner in another fight
    // and a dead summoner change nothing. awayYd: how far the unit stands from this maker; only within
    // kStandLeashSummonReachYd, so a distant group (a raid boss's room of adds) stays a sleeping pack.
    constexpr float kStandLeashSummonReachYd = 40.0f;

    template <typename Maker, typename AwayYd, typename FightsParty>
    bool StandLeashMakerInFight(std::initializer_list<Maker*> makers, AwayYd awayYd, FightsParty fightsParty)
    {
        for (Maker* maker : makers)
            if (maker && maker->IsAlive() && maker->IsInCombat() && awayYd(maker) <= kStandLeashSummonReachYd &&
                fightsParty(maker))
                return true;
        return false;
    }

    // dmn-r11 (Opus F2, Codex r12 high): the core chase or follow plans its own route, which the gate cannot read from the generator: it reads
    // the navmesh path from the member to its target (the straight line where none exists) with every idle pack's aggro radius widened by
    // this slack: only a pack near that route holds the core chase; one elsewhere in the 60 yd read does not.
    constexpr float kStandLeashChaseSlackYd = 6.0f;
    constexpr std::uint32_t kStandLeashChaseReadMs = 250; // the supervision reads a running chase's route (a navmesh walk) this often per member
    constexpr std::uint32_t kStandLeashChasePathCacheMs = 250; // TortoiseBots.Run.ChasePathCache: the chase gate's route read cache window
    constexpr float kStandLeashChasePathCacheOriginYd = 0.5f; // a member displaced off the cached route geometry beyond this reads it again
    constexpr float kStandLeashFollowSlotYd = 1.0f;       // a member this close to its formation slot stands in it: no guarded walk
    constexpr float kStandLeashFollowSettleSlotYd = 0.5f; // a settled follow drops settlement when the slot moves farther than this
    constexpr float kStandLeashWalkEndYd = 1.0f;          // a stopped walk this close to the endpoint it launched reached it
    constexpr float kStandLeashWalkRouteEndYd = 0.25f;    // a launched walk this close (flat) to the full route's end is no clipped leg
    constexpr std::uint32_t kStandLeashChaseFallbackRetryMs = 500; // a fallback that could not move retries after this long
    constexpr float kStandLeashChaseFallbackRetryYd = 1.0f;        // ... or sooner after a meaningful position change
    // TortoiseBots.Run.ChasePathCache: the core-chase gate's navmesh route read for one member, target and requested end point is
    // reused for this window; another target, any moved end point (the cached tail still ends at the old goal, so a small slot or
    // offset move can change which side of an idle pack the last segment passes), an expired window or the key off reads the route
    // again.
    inline bool StandLeashChasePathCacheHit(bool cacheOn, std::uint64_t targetKey, std::uint64_t cachedTargetKey,
        float endX, float endY, float endZ, float cachedX, float cachedY, float cachedZ,
        std::uint32_t nowMs, std::uint32_t readMs)
    {
        if (!cacheOn || targetKey != cachedTargetKey || nowMs - readMs >= kStandLeashChasePathCacheMs)
            return false;
        return endX == cachedX && endY == cachedY && endZ == cachedZ;
    }

    // TortoiseBots.Run.ChasePathCache: the cached route was read from the member's earlier position. The remaining tail starts at
    // the member's current position and keeps only the vertices ahead of the segment it stands on, so a traversed prefix never
    // supplies the escape distance the idle-pack guard measures from the current spot. False: the member left the route geometry,
    // or it stands on the last vertex of a cached partial route that still falls short of the requested goal: the tail then has no
    // movement and would hide the straight segment to that goal a fresh read checks.
    template <typename PointAt, typename Append>
    inline bool StandLeashChasePathCacheRemainingTail(float originX, float originY, float originZ,
        float goalX, float goalY, float goalZ,
        std::size_t routeCount, PointAt const& pointAt, Append const& append)
    {
        if (routeCount < 2)
            return false;
        StandPullWalkPoint const here{originX, originY, originZ};
        int firstMatch = -1;
        int lastMatch = -1;
        int matchCount = 0;
        for (std::size_t i = 1; i < routeCount; ++i)
        {
            float const d = StandPullSegmentDistanceYd(pointAt(i - 1), pointAt(i), here);
            if (d <= kStandLeashChasePathCacheOriginYd)
            {
                if (firstMatch < 0)
                    firstMatch = static_cast<int>(i - 1);
                lastMatch = static_cast<int>(i - 1);
                ++matchCount;
            }
        }
        if (firstMatch < 0)
            return false;
        int segment = firstMatch;
        if (matchCount > 1)
        {
            // More than one segment within the origin tolerance is ambiguous: nonconsecutive or overlapping geometry can drop
            // an untraversed leg. Only two consecutive segments meeting at their shared vertex without backtracking over the
            // same line establish progress; anything else is a cache miss (a fresh read from the current spot).
            if (matchCount != 2 || lastMatch != firstMatch + 1)
                return false;
            StandPullWalkPoint const v = pointAt(static_cast<std::size_t>(lastMatch));
            float const vx = v.x - originX, vy = v.y - originY, vz = v.z - originZ;
            if (vx * vx + vy * vy + vz * vz >
                kStandLeashChasePathCacheOriginYd * kStandLeashChasePathCacheOriginYd)
                return false;
            StandPullWalkPoint const a = pointAt(static_cast<std::size_t>(firstMatch));
            StandPullWalkPoint const c = pointAt(static_cast<std::size_t>(lastMatch) + 1);
            float const d1x = v.x - a.x, d1y = v.y - a.y, d1z = v.z - a.z;
            float const d2x = c.x - v.x, d2y = c.y - v.y, d2z = c.z - v.z;
            float const crossX = d1y * d2z - d1z * d2y;
            float const crossY = d1z * d2x - d1x * d2z;
            float const crossZ = d1x * d2y - d1y * d2x;
            float const crossSq = crossX * crossX + crossY * crossY + crossZ * crossZ;
            float const lenSq = (d1x * d1x + d1y * d1y + d1z * d1z) * (d2x * d2x + d2y * d2y + d2z * d2z);
            float const dot = d1x * d2x + d1y * d2y + d1z * d2z;
            // Segments that backtrack over the same line overlap; only the member standing on their shared vertex itself has
            // clear progress (a spot along the overlap could belong to either leg).
            if (crossSq <= 1e-6f * lenSq && dot < 0.0f && vx * vx + vy * vy + vz * vz > 1e-4f)
                return false;
            segment = lastMatch;
        }
        if (segment == static_cast<int>(routeCount) - 2)
        {
            StandPullWalkPoint const last = pointAt(routeCount - 1);
            float const ex = last.x - originX, ey = last.y - originY, ez = last.z - originZ;
            if (ex * ex + ey * ey + ez * ez <= kStandLeashChasePathCacheOriginYd * kStandLeashChasePathCacheOriginYd &&
                (last.x != goalX || last.y != goalY || last.z != goalZ))
                return false;
        }
        append(originX, originY, originZ);
        for (std::size_t i = static_cast<std::size_t>(segment) + 1; i < routeCount; ++i)
        {
            StandPullWalkPoint const p = pointAt(i);
            append(p.x, p.y, p.z);
        }
        return true;
    }

    // A guarded walk settles at the mesh-snapped end of its route only when it stopped where that route ended: a walk stopped short
    // (a patrol crossing it, another move) is retried.
    inline bool StandLeashWalkEndReached(float x, float y, float z, float endX, float endY, float endZ)
    {
        float const dx = x - endX, dy = y - endY, dz = z - endZ;
        return dx * dx + dy * dy + dz * dz <= kStandLeashWalkEndYd * kStandLeashWalkEndYd;
    }

    // TortoiseBots.Run.ChasePathCache: a guarded walk's end belongs only to the spline the dispatch successfully launched:
    // the recorded launch id must be the spline the member holds, and its endpoint must have been recorded with it (a failed
    // launch leaves the previous, possibly completed spline in place).
    inline bool StandLeashLaunchedWalkMatches(std::uint32_t currentSplineId, std::uint32_t launchedSplineId, bool launchEndSet)
    {
        return launchedSplineId != 0 && launchEndSet && currentSplineId == launchedSplineId;
    }

    // TortoiseBots.Run.ChasePathCache: a guarded fallback point move stays the same walk when the core's point generator replaces
    // the spline the dispatch launched with its own path to the same destination (the generator initializes on the next motion
    // update and re-launches a spline with a new id). A finished walk, a different destination or a non-point generator is not it.
    inline bool StandLeashChaseFallbackWalkRuns(bool splineFinalized, std::uint32_t splineId, std::uint32_t launchedSplineId,
        bool pointGenerator, float splineEndX, float splineEndY, float splineEndZ,
        float walkEndX, float walkEndY, float walkEndZ)
    {
        if (splineFinalized)
            return false;
        if (splineId == launchedSplineId)
            return true;
        return pointGenerator && StandLeashWalkEndReached(splineEndX, splineEndY, splineEndZ, walkEndX, walkEndY, walkEndZ);
    }

    // A fallback chase walk that could not launch (no route progress or a refused move) is not asked for its route again every tick.
    inline bool StandLeashChaseFallbackWaiting(bool cacheOn, bool blocked, std::uint32_t nowMs, std::uint32_t blockedMs,
        float botX, float botY, float botZ, float blockedX, float blockedY, float blockedZ)
    {
        if (!cacheOn || !blocked || nowMs - blockedMs >= kStandLeashChaseFallbackRetryMs)
            return false;
        float const dx = botX - blockedX, dy = botY - blockedY, dz = botZ - blockedZ;
        return dx * dx + dy * dy + dz * dz < kStandLeashChaseFallbackRetryYd * kStandLeashChaseFallbackRetryYd;
    }

    // TortoiseBots.Run.ChasePathCache: a settled fallback walk stays settled only for the target's own position: the running
    // walk's two-yard tolerance must not keep a chase settled after the target steps onto reachable ground.
    inline bool StandLeashChaseFallbackSettled(bool sameGuid, float targetX, float targetY, float targetZ,
        float settledX, float settledY, float settledZ)
    {
        return sameGuid && targetX == settledX && targetY == settledY && targetZ == settledZ;
    }

    // TortoiseBots.Run.ChasePathCache: ClipPath removes the traversed origin prefix before it cuts the tail; a route keeps its
    // full length when the original endpoint survived, even when only the origin point was removed.
    inline bool StandLeashRouteEndKept(bool keptNonEmpty, float keptX, float keptY, float keptZ,
        float routeX, float routeY, float routeZ)
    {
        return keptNonEmpty && keptX == routeX && keptY == routeY && keptZ == routeZ;
    }

    // TortoiseBots.Run.ChasePathCache: the pre-height-clamp dispatched route end is the planned route's own end only when
    // ClipPath and DispatchMovement kept its tail (they can shorten a leg at a hazard, an enemy, an airborne point or a shaft,
    // including a vertical drop at the same x/y); the height clamp itself only moves z afterwards.
    inline bool StandLeashWalkEndIsRouteEnd(float endX, float endY, float endZ, float routeEndX, float routeEndY, float routeEndZ)
    {
        float const dx = endX - routeEndX, dy = endY - routeEndY, dz = endZ - routeEndZ;
        return dx * dx + dy * dy + dz * dz <= kStandLeashWalkRouteEndYd * kStandLeashWalkRouteEndYd;
    }

    // TortoiseBots.Run.ChasePathCache: where the route segment far->near enters the target-centered standoff sphere. The
    // segment's actual crossing keeps the standoff on a bending route; blending the endpoint distances can stop closer.
    inline bool StandLeashStandoffCrossing(float farX, float farY, float farZ,
        float nearX, float nearY, float nearZ, float targetX, float targetY, float targetZ,
        float standoff, float& outX, float& outY, float& outZ)
    {
        float const dx = nearX - farX, dy = nearY - farY, dz = nearZ - farZ;
        float const fx = farX - targetX, fy = farY - targetY, fz = farZ - targetZ;
        float const a = dx * dx + dy * dy + dz * dz;
        if (a <= 0.0f)
            return false;
        float const b = 2.0f * (fx * dx + fy * dy + fz * dz);
        float const c = fx * fx + fy * fy + fz * fz - standoff * standoff;
        float const disc = b * b - 4.0f * a * c;
        if (disc < 0.0f)
            return false;
        float const root = std::sqrt(disc);
        float const t1 = (-b - root) / (2.0f * a);
        float const t2 = (-b + root) / (2.0f * a);
        float t = -1.0f;
        if (t1 >= 0.0f && t1 <= 1.0f)
            t = t1;
        else if (t2 >= 0.0f && t2 <= 1.0f)
            t = t2;
        if (t < 0.0f)
            return false;
        outX = farX + dx * t;
        outY = farY + dy * t;
        outZ = farZ + dz * t;
        return true;
    }

    // TortoiseBots.Run.ChasePathCache: the off-mesh chase fallback may run when the ordinary guarded walk either arrived at its
    // own end (the mesh snapped the ordinary goal off itself) or a fallback walk is being retried; a walk stopped short by
    // supervision or another move retries the ordinary guard instead. A retry stays pending while a replacement movement runs.
    inline bool StandLeashChaseFallbackAllowed(bool cacheOn, bool sameGoal, bool fallback, bool retryFallback,
        bool stopped, bool stoppedAtOrdinaryWalkEnd)
    {
        if (!cacheOn || !sameGoal || fallback)
            return false;
        return stopped && (retryFallback || stoppedAtOrdinaryWalkEnd);
    }

    // TortoiseBots.Run.ChasePathCache: a stopped guarded follow settles only for the same (tightly matched) slot, at the full
    // route's own end, with the walk's end genuinely off the slot: a moved slot, a clipped leg, an interrupted walk or a
    // reachable slot retries the walk.
    inline bool StandLeashFollowWalkSettles(bool cacheOn, bool walkOn, bool stopped, bool sameSlotSettled,
        bool fullRouteEnd, bool atWalkEnd, bool walkEndOffSlot)
    {
        return cacheOn && walkOn && stopped && sameSlotSettled && fullRouteEnd && atWalkEnd && walkEndOffSlot;
    }

    // dmn-r11 (Codex r11 high 2): a launched guarded route is read again against the live idle packs this often, spline id or not (a
    // patrol walks into a later segment after the launch).
    constexpr std::uint32_t kStandLeashRouteRecheckMs = 500;

    // dmn-r11 (Opus F3), Codex r14 (high): a pack that stops short of the stand (casters at their range, terrain) is at the stand for the
    // window's sake. A unit is STOPPED when it is standing still: it moved no more than kStandPullStillYdPerS (over the tick) for
    // kStandPullStoppedMs in a row. Its own position is the evidence, not its distance to the stand: a unit that keeps walking sideways or
    // away on a switchback is moving, and is not stopped. `havePrev`: the unit's last position was read. True: this unit is stopped.
    constexpr std::uint32_t kStandPullStoppedMs = 2000;
    constexpr float kStandPullStillYdPerS = 0.5f;
    inline bool StandLeashPackStoppedTick(float movedYd, bool havePrev, std::uint32_t& stoppedMs, std::uint32_t dt)
    {
        if (!havePrev || movedYd > kStandPullStillYdPerS * static_cast<float>(dt) / 1000.0f)
        {
            stoppedMs = 0;
            return false;
        }
        stoppedMs += dt;
        return stoppedMs >= kStandPullStoppedMs;
    }

    // Codex r13 (high): a unit is settled at the stand when it is within the chase edge or has stopped (StandLeashPackStoppedTick). The
    // party's window ends only when EVERY engaged unit of the pulled pack is settled: the first fast add that arrives does not end it while
    // another unit is still crossing a ramp.
    inline bool StandLeashUnitSettled(float distYd, bool stopped)
    {
        return distYd <= kStandPullChaseYd || stopped;
    }

    constexpr float kStandPullEdgeMarginYd = 1.0f; // a walk back ends this far inside the edge; past it by this, walk back

    // #1088 r3 (Maraudon orange step 285): the leash gives way to a creature keep-out ring (AiPlayerbot.AvoidCreatureAuras). The
    // leash holds the party at the stand and walks a member back onto it; when the pulled pack sits on the stand, that point is
    // inside the ring the member's own keep-out step must leave. The ring wins: a walk whose END point is ringed is refused (the
    // host's PartyWalkAllowed, one check point for the stand leash and the fight tether), and a ringed hold or walk-to point
    // releases the member (Free) instead of holding it where the ring pushes it out again. `endPointRinged` is the caller's world
    // read (PossibleTriggersValue::EndPointRinged); this header only decides. A refused walk is asked again on the caller's own
    // throttle, so a member is never frozen: with every walk refused it stays Free.
    inline bool StandPullWalkRefusedByRing(bool avoidAuras, bool endPointRinged)
    {
        return avoidAuras && endPointRinged;
    }

    // The reach verdict with the ring: a ringed Hold/EdgeMove/WalkBack gives way to Free; Free stays Free.
    inline StandPullReach StandPullRingVerdict(StandPullReach verdict, bool avoidAuras, bool endPointRinged)
    {
        return StandPullWalkRefusedByRing(avoidAuras, endPointRinged) ? StandPullReach::Free : verdict;
    }

    // Whether a unit at `target` yd from the stand can be reached from the member's edge point (kStandPullEdgeMarginYd inside
    // the edge, where every leash walk ends): the unit within the reach of that point, not of the edge itself (r5 review: a
    // unit between the two left melee holding 1 yd short of it).
    inline bool StandPullReachableFromEdge(float limit, float reachYd, float target)
    {
        return target <= limit - kStandPullEdgeMarginYd + reachYd;
    }

    // ---- dmn-r10: the ONE stand-leash movement policy ---------------------------------------------------------------------------
    // Eight rounds of one hole each (Codex r1-r8; Maraudon orange step 286, 2026-12-11: still wiped): every movement source had its own
    // leash rule or none. The healer's walk to a friendly patient was never leashed (it walked after out-of-range patients 33 times),
    // the hunter's pet and the mage's flee/Blink ran down the approach, the support walk's route could be replaced mid-walk by a point
    // generator's re-path, and the whole rule ended with the 7 s pull window while a slow pack (Creeping Sludge) was still walking in.
    // This section is the one place that decides, and every source asks it (glue: ReachTargetActions.cpp StandLeashJudge*).
    //
    // The window: from the pull order (the leash is armed when the row's pullback goes out) until the pulled pack is in melee at the
    // stand (StandPullLeash::packArrived, a unit within kStandPullChaseYd of it), or the pull is abandoned (the leash dropped, the lead
    // bot dead or off the stand, the tank's give-up release: Off; or kStandPullWindowMaxMs of the fight with no arrival: Fight).
    //   Off:    no leash, members suspended, the tank gone or out of the fight. Every source is Free.
    //   Window: the pack is on its way. The party's join delay is kept (StandLeashKeepsJoinDelay: the pull window does not expire on its
    //           own clock), pets stay at the owner, the safe-distance walk is off, only the healer's support goes through the wait.
    //   Fight:  the pack is at the stand. The join delay is over; every walk is still held to the stand, to idle packs and to its route.
    constexpr std::uint32_t kStandPullWindowMaxMs = kStandPullTankGiveUpMs; // the window never outlives the tank's give-up

    enum class StandLeashPhase : std::uint8_t { Off, Window, Fight };

    inline StandLeashPhase StandLeashPhaseOf(StandPullLeash const& l, bool tankFighting)
    {
        if (!l.on || l.membersSuspended || !tankFighting)
            return StandLeashPhase::Off;
        return (l.packArrived || l.fightMs >= kStandPullWindowMaxMs) ? StandLeashPhase::Fight : StandLeashPhase::Window;
    }

    // The party's pull window (the "wait for attack" join delay after the tank's pull) lasts for the whole Window phase: it is not
    // released by its own clock before the pack is in melee at the stand. The lead bot is the leash's tank and keeps its own window.
    inline bool StandLeashKeepsJoinDelay(StandPullLeash const& l, bool tankFighting, bool isLead)
    {
        return !isLead && StandLeashPhaseOf(l, tankFighting) == StandLeashPhase::Window;
    }

    // Codex r9: the join delay is kept, the party's defence is not. The reasons a pull's join delay ends because the party is under attack or
    // the tank is failing (an add on a party member, a held member hit, the tank dead or low) are never held back by the window; the pull
    // window's own timer, its cap and "the pack is on the tank" are (the pack's arrival at the stand ends the window itself).
    inline bool StandLeashReleaseIsEmergency(char const* reason)
    {
        if (!reason)
            return false;
        char const* const emergency[] = { "party-add", "tank-dead", "hit", "tank-low" };
        for (char const* e : emergency)
        {
            char const* a = reason;
            char const* b = e;
            while (*a && *a == *b)
            {
                ++a;
                ++b;
            }
            if (*a == *b)
                return true;
        }
        return false;
    }

    // Maraudon orange step 286 (12-12, run maro-sl4a-0956): four Creeping Sludges (Poison Shock, ~200 nature every 2 s within 5 yd, a
    // keep-out row in CreatureAuraKeepoutPolicy.h) walked onto the tank on the stand while every member was held within kStandPullHoldYd
    // of it: the members stood in overlapping rings and a rogue died 2.8 yd from one. A member keeps keep-out + kStandLeashRingClearYd
    // from every ringed unit while it is leashed: the leash gives way to the clear point (StandLeashRingStepOutPoint) and no leash walk
    // ends inside a ring (StandLeashInRing). The tank meets such a pack in front of the stand instead (StandHoldInterceptPoint below).
    constexpr float kStandLeashRingClearYd = 2.0f;    // past the row's keep-out radius

    struct StandLeashRingUnit
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        float keepout = 0.0f; // the row's keep-out radius (yd)
    };

    // clearYd 0 is the row's own keep-out (the ordinary ring every keep-out check refuses); kStandLeashRingClearYd
    // adds the leashed member's margin, and only a stand pull holding the member applies it.
    inline float StandLeashRingClearRadius(float keepout, float clearYd = kStandLeashRingClearYd)
    {
        return keepout + clearYd;
    }

    // The point (2D, centre measure like the ring) lies inside a ringed unit's clear radius. clearYd 0 is the row's own
    // keep-out (every check a plain walk reads); the default adds the leashed member's margin.
    inline bool StandLeashInRing(float px, float py, StandLeashRingUnit const* units, std::size_t count,
        float clearYd = kStandLeashRingClearYd)
    {
        for (std::size_t i = 0; i < count; ++i)
        {
            float const dx = units[i].x - px, dy = units[i].y - py;
            if (std::sqrt(dx * dx + dy * dy) < StandLeashRingClearRadius(units[i].keepout, clearYd))
                return true;
        }
        return false;
    }

    inline bool StandLeashInRing(float px, float py, std::vector<StandLeashRingUnit> const& units,
        float clearYd = kStandLeashRingClearYd)
    {
        return StandLeashInRing(px, py, units.data(), units.size(), clearYd);
    }

    // The pushes that get a point out of overlapping rings (the rings overlap; the step out and the ring clamp share it).
    constexpr int kStandLeashRingPushes = 6;

    // A ring's step-out point is a point the member will walk to: the pushes give a 2D point only, so the member's own height answers
    // unless the floor under it is this close; with no floor, no navmesh or no sight of it the member holds where it stands.
    constexpr float kStandLeashStepOutDropYd = 2.0f;

    // Where a point inside a ring goes: pushed out along the ray from each ring's centre to the point, to the ring's clear radius (a
    // hair past the boundary against float rounding), unit by unit, repeated while another ring holds it. False: no clear point within
    // kStandLeashRingPushes pushes. The clamp of a walk's end point (Codex r19: the ring's edge bounds the walk, never a reason to walk
    // past the stand's leash).
    inline bool StandLeashRingClampPoint(float px, float py, StandLeashRingUnit const* units, std::size_t count, float& ox, float& oy)
    {
        if (!units || count == 0)
            return false;
        for (int i = 0; i < kStandLeashRingPushes && StandLeashInRing(px, py, units, count); ++i)
            for (std::size_t j = 0; j < count; ++j)
            {
                float dx = px - units[j].x, dy = py - units[j].y;
                float const d = std::sqrt(dx * dx + dy * dy);
                float const want = StandLeashRingClearRadius(units[j].keepout) + 0.01f;
                if (d >= want)
                    continue;
                if (d < 0.01f)
                {
                    dx = 1.0f;
                    dy = 0.0f;
                }
                else
                {
                    dx /= d;
                    dy /= d;
                }
                px = units[j].x + dx * want;
                py = units[j].y + dy * want;
            }
        if (StandLeashInRing(px, py, units, count))
            return false;
        ox = px;
        oy = py;
        return true;
    }

    // Every movement source of a member. The glue names the source of the walk it is about to make; there is no unnamed one.
    enum class StandLeashSource : std::uint8_t
    {
        SupportWalk,   // a walk to a friendly unit: the healer's reach to a patient, buffs and cures on a party member, the near-walk
        HostileReach,  // a reach toward a hostile: judged by StandPullLeashReach (the destination); only the route is judged here
        PointMove,     // a point move by coordinates (any MoveTo that names no source), the leash's own edge move included
        SwimHandoff,   // the swim hand-off launched by a move that was judged at its start; only its route is judged here
        Follow,        // the follow family (core follow, trail walk, stall rescues)
        Flee,          // the flee to a spot (EnemyTooClose, low-hp flee)
        Blink,         // the mage's Blink: a fixed 20 yd jump ahead
        PetCommand,    // the owner's pet attack command (the pet walks to its target)
        SafeDistance,  // the pull window's keep-safe-distance walk
        LeashWalk,     // the leash's own walk back inside the edge (the host's engine tick): ends inside the edge by construction
        Hazard,        // a step out of a hazard (avoid-aoe, mine ring): the hazard wins, as the keep-out ring always did
        HealSight,     // a healer's walk into sight of a hurt friend: past the edge once the pack is here (HealSightWalkPolicy.h)
    };
    constexpr std::size_t kStandLeashSourceCount = 12;

    struct StandLeashMoveFacts
    {
        StandLeashSource source = StandLeashSource::PointMove;
        bool isLead = false;                  // the run's lead bot (the leash's tank): never leashed
        bool offLapPull = false;              // the lead bot's own off-lap pull in flight: only its route is guarded
        bool playerOrdered = false;           // the move serves the player-issued attack target: player control first
        bool tankFighting = true;             // StandPullTankHolds
        bool melee = false;                   // a melee member: the limit widens to kStandPullChaseYd after kStandPullComeMs
        float bx = 0.0f, by = 0.0f, bz = 0.0f; // the member
        float dx = 0.0f, dy = 0.0f, dz = 0.0f; // where the move ends (the pet's target for PetCommand)
        bool routeStated = true;              // the move can state the route it walks (a lone point cannot)
        bool routeCrossesIdlePack = false;    // the guard (StandPullSupportWalkEntersIdlePack) over that route
        bool idlePackInRead = false;          // an idle pack is in the member's read at all (an unstated route is then no walk)
        bool endPointRinged = false;          // the end point lies in a creature keep-out ring (the glue's read)
        StandLeashRingUnit const* rings = nullptr; // the member's ringed units (the glue's read): the clamp reads them for a ringed end
                                                   // point, and the stand's projected edge point is asked against them for any destination
        std::size_t ringCount = 0;
    };

    // Allow: the move goes as it is. Hold: it is not made (a reach ends only its own chase of that target; other movement goes on).
    // ToEdge: it is made to (x, y, z) instead: kStandPullEdgeMarginYd inside the edge on the stand's line to where it was going, or
    // where it was going clamped out of a keep-out ring (a ringed end point within the leash).
    enum class StandLeashMove : std::uint8_t { Allow, Hold, ToEdge };

    struct StandLeashMoveVerdict
    {
        StandLeashMove move = StandLeashMove::Allow;
        float x = 0.0f, y = 0.0f, z = 0.0f;
    };

    // Whether the source walks a route the idle-pack guard can read (Blink is a jump, a pet command walks the pet's own route).
    inline bool StandLeashSourceWalksRoute(StandLeashSource s)
    {
        return s != StandLeashSource::Blink && s != StandLeashSource::PetCommand;
    }

    // The idle-pack guard of a source: the route the move walks (the whole route, in 3D), and a move that cannot state its route at all
    // while an idle pack is in the read is no walk (it could be anywhere). Asked alone by the dispatch on the route it launches.
    inline bool StandLeashRouteHeld(StandPullLeash const& l, StandLeashMoveFacts const& f)
    {
        bool const offLap = f.offLapPull && !f.playerOrdered && f.source != StandLeashSource::Hazard &&
            StandLeashSourceWalksRoute(f.source);
        if (!offLap && (StandLeashPhaseOf(l, f.tankFighting) == StandLeashPhase::Off || f.isLead))
            return false;
        if (f.playerOrdered || f.source == StandLeashSource::Hazard || !StandLeashSourceWalksRoute(f.source))
            return false;
        return f.routeCrossesIdlePack || (f.idlePackInRead && !f.routeStated);
    }

    // The source's mover is the member itself: one verdict row per source and phase (tests: every source x phase).
    inline StandLeashMoveVerdict StandLeashJudgeMove(StandPullLeash const& l, StandLeashMoveFacts const& f)
    {
        StandLeashMoveVerdict v;
        StandLeashPhase const phase = StandLeashPhaseOf(l, f.tankFighting);
        if (phase == StandLeashPhase::Off || f.isLead || f.playerOrdered || f.source == StandLeashSource::Hazard)
            return v;
        auto const hold = [&v]()
        {
            v.move = StandLeashMove::Hold;
            return v;
        };
        // 1. Idle packs.
        if (StandLeashRouteHeld(l, f))
            return hold();
        // 2. The stand.
        switch (f.source)
        {
            case StandLeashSource::HostileReach:  // StandPullLeashReach has the destination
            case StandLeashSource::LeashWalk:     // ends inside the edge by construction
            case StandLeashSource::SwimHandoff:   // the move it carries was judged at its start
                return v;
            case StandLeashSource::PetCommand:
                // The pack comes to the stand: no pet goes out to it in the window, and after it only a unit within the chase edge.
                if (phase == StandLeashPhase::Window ||
                    StandPullLeashDistance(f.dx, f.dy, f.dz, l.x, l.y, l.z) > kStandPullChaseYd)
                    return hold();
                return v;
            case StandLeashSource::HealSight:
                if (phase == StandLeashPhase::Fight && !f.endPointRinged)
                    return v; // the pull has arrived: the healer goes where he sees his friend
                break;
            case StandLeashSource::SafeDistance:
                if (phase == StandLeashPhase::Window)
                    return hold(); // the pack comes to the stand: nobody keeps a distance from it elsewhere
                break;
            default:
                break;
        }
        // 2b. A ringed end point (Codex r19): the ring wins only as far as its own edge. The end point is clamped out of every
        // ring (StandLeashRingClampPoint: the ring's edge + kStandLeashRingClearYd), and the stand's edge bounds that point like any
        // other. Freeing the move instead (the r3 rule) let a member walk INTO a ring past the edge, and one whose end point stands
        // in a ring the read cannot place is held: a ring is never a destination the leash lets through.
        float tx = f.dx, ty = f.dy;
        if (f.endPointRinged && !StandLeashRingClampPoint(f.dx, f.dy, f.rings, f.ringCount, tx, ty))
            return hold();
        float const limit = StandPullLeashLimitYd(l, f.melee);
        float const dest = StandPullLeashDistance(tx, ty, f.dz, l.x, l.y, l.z);
        if (dest <= limit)
        {
            if (!f.endPointRinged)
                return v;
            v.x = tx;
            v.y = ty;
            v.z = f.dz;
            if (StandPullLeashDistance(f.bx, f.by, f.bz, v.x, v.y, v.z) <= kStandPullEdgeMarginYd)
                return hold(); // already on the clear point
            v.move = StandLeashMove::ToEdge; // the clamped destination, inside the edge
            return v;
        }
        // A flee or a Blink lands where it lands: past the edge it is not made (the flee tries its next spot, the mage stays).
        if (f.source == StandLeashSource::Flee || f.source == StandLeashSource::Blink)
            return hold();
        float const k = (limit - kStandPullEdgeMarginYd) / dest;
        v.x = l.x + (tx - l.x) * k;
        v.y = l.y + (ty - l.y) * k;
        v.z = l.z + (f.dz - l.z) * k;
        if (StandLeashInRing(v.x, v.y, f.rings, f.ringCount))
            return hold(); // the stand's edge point itself lies in a ring: no walk into it, ringed end point or not
        if (StandPullLeashDistance(f.bx, f.by, f.bz, v.x, v.y, v.z) <= kStandPullEdgeMarginYd)
            return hold(); // already on its edge point
        v.move = StandLeashMove::ToEdge;
        return v;
    }

    // The same judge for a caller that holds the rings in a vector: the list is bound for the whole call, so no pointer into it outlives
    // the vector (the raw-list facts are for static tables). The vector is read here and nowhere after.
    inline StandLeashMoveVerdict StandLeashJudgeMove(StandPullLeash const& l, StandLeashMoveFacts const& f,
        std::vector<StandLeashRingUnit> const& rings)
    {
        StandLeashMoveFacts withRings = f;
        withRings.rings = rings.data();
        withRings.ringCount = rings.size();
        return StandLeashJudgeMove(l, withRings);
    }

    // fu-pet-stays-at-stand-1215: the party pet is kept at the stand during a stand-pull leash (key AiPlayerbot.DungeonRunStandPullPetStay).
    // A pet that is out (its victim past kStandPullChaseYd, or itself past kStandPullPetStrayYd) is parked: passive, stopped and called
    // back to its owner; a parked pet within kStandPullPetBackYd of the stand gets its stance back. Read from the member's own leash
    // (StandLeashOfMember), never the phase-gated facts: membersSuspended, tankReleased, packArrived and phase are not read here (H1).
    constexpr float kStandPullPetStrayYd = 12.0f; // a pet farther than this from the stand is parked and called back
    constexpr float kStandPullPetBackYd = 8.0f;   // a parked pet this close to the stand gets its stance back

    struct StandLeashPetFacts
    {
        bool keyOn = false;          // AiPlayerbot.DungeonRunStandPullPetStay
        bool leashRead = false;      // TortoiseBots::run::StandLeashOfMember returned true
        bool ownerIsLead = false;    // TortoiseBots::run::StandLeashLeadOfMember(owner)
        bool ownerAlive = true;
        bool petAlive = true;
        bool playerOrdered = false;  // the pet's victim is the player-ordered attack target (ai::StandPullPlayerOrdered)
        bool parked = false;         // this hold parked the pet already (saved stance present for this pet guid)
        float petDistYd = 0.0f;      // pet to stand, StandPullLeashDistance
        bool petBesideOwner = false; // pet within kStandPullPetBackYd of its owner (the pet is back with its owner)
        float ownerDistYd = 0.0f;    // owner to stand, StandPullLeashDistance
        bool hasVictim = false;
        float victimDistYd = 0.0f;   // pet's victim to stand
    };

    // None: nothing to do (no hold of ours, nothing wrong). Release: restore the saved stance (only if parked). Park: save the stance once,
    // set passive, AttackStop, COMMAND_FOLLOW (throttled). Keep: parked and not back yet: stay passive, resend FOLLOW (throttled).
    enum class StandLeashPetStay : std::uint8_t { None, Release, Park, Keep };

    inline StandLeashPetStay StandLeashPetStayJudge(StandPullLeash const& l, bool tankFighting, StandLeashPetFacts const& f)
    {
        if (!f.keyOn || !f.leashRead || !l.on || !tankFighting || f.ownerIsLead || !f.ownerAlive || !f.petAlive || f.playerOrdered)
            return f.parked ? StandLeashPetStay::Release : StandLeashPetStay::None;
        // An owner past the release radius cannot be followed back to it (FOLLOW is the owner's spot): nothing is parked for it, and a
        // parked pet is released. Checked before the park too: a pet parked and released each tick cut its own attacks (Codex r3 medium).
        if (f.ownerDistYd > kStandPullPetBackYd)
            return f.parked ? StandLeashPetStay::Release : StandLeashPetStay::None;
        if (f.parked)
        {
            bool const victimOut = f.hasVictim && f.victimDistYd > kStandPullChaseYd;
            if (f.petDistYd <= kStandPullPetBackYd && !victimOut)
                return StandLeashPetStay::Release;
            // A pet settled beside its owner at the stand cannot step closer (the formation slot may sit outside the radius): released,
            // unless it or its victim is still past the park edge (the park rule would park it again, so it stays parked: no cycle).
            return f.petBesideOwner && !victimOut && f.petDistYd <= kStandPullPetStrayYd
                ? StandLeashPetStay::Release : StandLeashPetStay::Keep;
        }
        if (f.hasVictim && f.victimDistYd > kStandPullChaseYd)
            return StandLeashPetStay::Park;
        if (f.petDistYd > kStandPullPetStrayYd)
            return StandLeashPetStay::Park;
        return StandLeashPetStay::None;
    }

    // During Keep, a newly acquired victim or non-passive stance must be stopped at once regardless of the follow throttle; only
    // redundant follow commands (already passive, no victim, no pending CommandAttack) are throttled.
    inline bool StandLeashPetShouldStopNow(StandLeashPetStay verdict, bool petPassive, bool hasVictim)
    {
        return verdict == StandLeashPetStay::Park || !petPassive || hasVictim;
    }

    inline bool StandLeashPetShouldThrottleFollow(StandLeashPetStay verdict, bool hasVictim, bool cmdAttack, bool ownerMounted)
    {
        return verdict != StandLeashPetStay::Park && !hasVictim && !(cmdAttack && !ownerMounted);
    }

    // The stance a pet is parked with is saved once. A pet already passive (the pull hold's or the charm hold's park) keeps THEIR saved
    // stance, never PASSIVE from another hold; a pet that is not passive keeps its own; passive with no other hold is the player's PASSIVE.
    inline int StandLeashSavedStanceToKeep(int current, bool currentPassive, int pullSaved, int charmSaved, int noSaved)
    {
        if (!currentPassive)
            return current;
        if (pullSaved != noSaved)
            return pullSaved;
        if (charmSaved != noSaved)
            return charmSaved;
        return current;
    }

    // An autosave (the core's save hook) keeps a live pull or charm hold: it writes no stance over a passive pet they own, since that
    // write releases the pet until the hold's own end. The save then keeps the passive stance it has. False: the save may write the
    // held stance (a logout or a death, which the brain's drop and the owner's death write first, or a pet the leash alone parked).
    inline bool StandLeashSaveKeepsLiveHold(bool keepLiveHold, bool pullHeld, bool charmHeld)
    {
        return keepLiveHold && (pullHeld || charmHeld);
    }

    // The one guarded route object (MovementActions.cpp: dispatched unchanged): the spline a guarded move launched is recorded with its
    // id; every tick the member's running spline is asked against it. The same spline: Keep. Another one (the point generator's
    // re-path after a speed change or a root, a later move): Judge, and the new route walks on only if it passes the same guard.
    enum class StandLeashRouteCheck : std::uint8_t { Forget, Keep, Judge };

    // `recordedSource` is the source of the move whose spline the record holds (Codex r9): a hazard step-out is no guarded walk, and it
    // replaces the walk it interrupts: the record ends with it, the hazard is never stopped by the guard it is exempt from.
    // `moveAlive` (Codex r15 high): the core's point generator still owns the move. It stops its spline when the member is rooted or casting
    // and launches a NEW spline to the same destination when that clears, so a finalized spline under a live generator is a pause, not an
    // end: the record is kept (Keep, nothing to judge while it stands), and the resumed spline is judged like any replacement.
    inline StandLeashRouteCheck StandLeashRouteRecheck(StandLeashPhase phase, bool splineFinalized, bool sameSpline,
        StandLeashSource recordedSource = StandLeashSource::PointMove, bool moveAlive = false)
    {
        if (phase == StandLeashPhase::Off || recordedSource == StandLeashSource::Hazard)
            return StandLeashRouteCheck::Forget;
        if (splineFinalized)
            return moveAlive ? StandLeashRouteCheck::Keep : StandLeashRouteCheck::Forget;
        return sameSpline ? StandLeashRouteCheck::Keep : StandLeashRouteCheck::Judge;
    }

    // TortoiseBots.Run.LeashLivePath: a point spline running while the leash holds the member but with no guarded-route record
    // (a move launched before the leash took hold) is read from its live spline before it walks on. The supervisor reads its
    // remaining route and destination, records it only after both pass the same guard, and stops one that fails.
    inline bool StandLeashLivePointPathRead(StandLeashPhase phase, bool keyOn, bool pointMoveAlive, bool splineFinalized,
        bool spellCharge = false)
    {
        return keyOn && phase != StandLeashPhase::Off && pointMoveAlive && !splineFinalized && !spellCharge;
    }

    // TortoiseBots.Run.LeashLivePath: an exempt movement is followed through the point generator that owns it (its
    // initialization and re-paths launch new splines under the same generator) or, for a raw spline with no generator, while that
    // spline stands. A different generator, or a point generator taking over a raw spline, is a replacement: retire the exemption.
    inline bool StandLeashExemptMoveStillOwns(bool recordedGenerator, bool sameGenerator, bool recordedSpline, bool sameSpline,
        bool pointGeneratorAlive)
    {
        if (recordedGenerator)
            return sameGenerator;
        if (pointGeneratorAlive)
            return false;
        return recordedSpline && sameSpline;
    }

    // The swim hand-off's route: the core replaces the spline's first vertex with the swimmer's actual position, so the route the guard
    // reads starts at that position, whatever the height of the first waypoint (a first waypoint within one yard on the ground plane
    // used to be dropped, and the first leg was read from the wrong height). True when the first waypoint is that vertex.
    inline bool StandLeashHandoffFirstIsStart(float startX, float startY, float firstX, float firstY)
    {
        float const dx = firstX - startX, dy = firstY - startY;
        return dx * dx + dy * dy <= 1.0f;
    }

    // A melee member's idle-pack hold, without a time limit: the bot's OWN way to its hit spot (its own reach short of the
    // target, on its side) enters an idle unit's waking range plus the margin (r.idlePackWalkEnters), whatever the defence
    // and inside the leash too. The hold stays until the walk stays outside it: a target 9 yd out beside a sleeper 18 yd off
    // the stand is held, while x1's Adept reached from 11 yd away is released.
    inline bool StandPullMeleeIdlePackHold(StandPullReachFacts const& r)
    {
        return r.melee && r.idlePackWalkEnters;
    }

    // The tank's idle-pack hold: the same own-walk rule, no time limit (an enemy already in the tank's reach has no walk and
    // is fought where it stands: its hit spot is its own spot).
    inline bool StandPullTankIdlePackHold(StandPullReachFacts const& r)
    {
        return r.idlePackWalkEnters;
    }

    // The member's reach toward a hostile under the leash.
    // Free: the reach moves as before (the core's chase, unbounded). Only for: no leash, the tank dead or out of the
    // fight, the members suspended (a release, the lead bot's roam, a sight pull: only a release's melee member
    // stays with a tank the idle pack still holds), a target attacking the party, melee on the tank's own target, and a
    // target standing inside the leash.
    // EdgeMove: a member inside the leash whose target stands past its edge, and that it may go for (a ranged member or
    // early melee: the target within the limit plus its reach of the stand; melee past kStandPullComeMs: any), gets a
    // point move to (wx, wy, wz), kStandPullEdgeMarginYd inside the edge on the stand's line to the target, never a
    // chase (a chase follows a fleeing or evading unit out past the edge). A melee member released from an idle-pack
    // hold whose own route stays clear gets a point move to its own hit spot (StandPullMeleeHitSpot), never the core chase.
    // Hold: the reach issues no walk, and the caller ends a chase of THIS target under way (nothing else is stopped:
    // other movement goes on). A member inside whose target it may not go for, or one standing on its edge point
    // (within kStandPullEdgeMarginYd of it); a melee member's own walk to its hit spot entering an idle pack's waking
    // range (r.idlePackWalkEnters), whatever the defence, and during a release's suspension too (membersSuspended by the
    // stand hold's routine release or the tank's give-up, with the tank still held by the pack: the tank does not go, so
    // neither does the melee member); a member on the far side of the ring is moved across, not held.
    // WalkBack: a member more than kStandPullEdgeMarginYd past the edge (its chase of this target ended first) is walked
    // back to (wx, wy, wz), kStandPullEdgeMarginYd inside the edge on its line to the stand.
    inline StandPullReach StandPullLeashReach(StandPullLeash const& l, StandPullReachFacts const& r, float& wx, float& wy,
        float& wz)
    {
        if (!l.on)
            return StandPullReach::Free;
        if (!r.tankFighting)
            return StandPullReach::Free;
        float const target = StandPullLeashDistance(r.tx, r.ty, r.tz, l.x, l.y, l.z);
        // A unit attacking the party (and a melee member's own target the tank holds) is the defence: reached wherever it
        // is, unless the member can reach it from inside the leash (r5): then the leash holds and the member stands at its
        // edge, melee up to the chase edge at once (the pack is on the tank, there is nothing to wait for).
        bool const defence = r.targetHitsParty || (r.melee && r.tanksTarget);
        float const limit = defence && r.melee ? kStandPullChaseYd : StandPullLeashLimitYd(l, r.melee);
        if (l.membersSuspended)
        {
            // A release suspends the members so they follow the tank off the stand. Where an idle pack still holds that walk (the tank's
            // own reach is no free), a melee member that followed alone would wake the same pack, so it stays with the tank. Every
            // deliberate suspension (the lead bot's roam, a sight pull) leaves the members free as before.
            if (l.suspendedByRelease && r.melee && r.idlePackWalkEnters)
                return StandPullReach::Hold;
            return StandPullReach::Free;
        }
        // A melee member does not walk to a unit when its own way to its hit spot enters an idle pack's waking range: the walk
        // wakes the pack beside it. Sunken Temple st-r11b step 2930: the pulled High Priest 5273 held at range 30.5 yd off the
        // stand and fled for help; the rogue walked the whole way to it, its spawn 12.6 yd from group 7's nearest unit, and group
        // 7 woke (17 deaths, a wipe loop), while st-r11a met the same unit 8.9 yd off its spawn, 20.9 yd from group 7, and nothing
        // woke. The route is the bot's own walk to its hit spot (StandPullMeleeHitSpot), whole and with a margin, never the
        // target's spot alone: a unit 9 yd out on the line of an idle one 18 yd off the stand is still a walk into its range.
        // A ranged member is unchanged: it shoots from the edge. The hold has no time limit (StandPullMeleeIdlePackHold).
        if (StandPullMeleeIdlePackHold(r))
            return StandPullReach::Hold;
        // The walk stays clear of every pack near the target: go to the bot's own hit spot as a point move, never the core
        // chase, which could step behind the target into the pack the checked route avoided. Only where the rules below
        // would go for the target anyway (Free): a target past the leash keeps its edge, walk-back and come-time rules.
        auto const meleeHitPointMove = [&]() -> StandPullReach
        {
            if (!(r.melee && r.targetNearIdlePack && !r.idlePackWalkEnters))
                return StandPullReach::Free;
            StandPullWalkPoint const hit = StandPullMeleeHitSpot(r.bx, r.by, r.bz, r.tx, r.ty, r.tz, r.reachYd);
            if (StandPullLeashDistance(r.bx, r.by, r.bz, hit.x, hit.y, hit.z) <= 0.01f)
                return StandPullReach::Free;
            wx = hit.x;
            wy = hit.y;
            wz = hit.z;
            return StandPullReach::EdgeMove;
        };
        float const bot = StandPullLeashDistance(r.bx, r.by, r.bz, l.x, l.y, l.z);
        // ... and it is no defence the leash holds when the member would stand where it cannot see the unit (round-6 review: a
        // caster at its edge point round a corner from the tank's target never cast): then it goes for it as before.
        if (defence && !r.pointSees)
            return StandPullReach::Free;
        if (defence && !StandPullReachableFromEdge(limit, r.reachYd, target))
            return meleeHitPointMove();
        if (target <= limit)
            return meleeHitPointMove();
        if (bot > limit + kStandPullEdgeMarginYd)
        {
            float const k = (limit - kStandPullEdgeMarginYd) / bot;
            wx = l.x + (r.bx - l.x) * k;
            wy = l.y + (r.by - l.y) * k;
            wz = l.z + (r.bz - l.z) * k;
            return StandPullReach::WalkBack;
        }
        bool const goes = (r.melee && l.fightMs >= kStandPullComeMs) || StandPullReachableFromEdge(limit, r.reachYd, target);
        if (!goes)
            return StandPullReach::Hold;
        float const k = (limit - kStandPullEdgeMarginYd) / target;
        wx = l.x + (r.tx - l.x) * k;
        wy = l.y + (r.ty - l.y) * k;
        wz = l.z + (r.tz - l.z) * k;
        if (StandPullLeashDistance(r.bx, r.by, r.bz, wx, wy, wz) <= kStandPullEdgeMarginYd)
            return StandPullReach::Hold; // already on its edge point
        return StandPullReach::EdgeMove;
    }

    // No floor under the point the reach would walk to: a unit attacking the party is treated as one that point cannot see
    // (Free: the member goes for it); any other reach is held.
    inline StandPullReach StandPullLeashNoFloor(StandPullLeash const& l, StandPullReachFacts r)
    {
        r.pointSees = false;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        return StandPullLeashReach(l, r, x, y, z) == StandPullReach::Free ? StandPullReach::Free : StandPullReach::Hold;
    }

    // Whether a hostile reach may land at (x, y, z): inside the member's stand limit (the chase edge for a melee defence),
    // or beyond it when a defence target stands where the edge point cannot reach or see it (the reach's Free defence).
    // A route bending around a ledge must not put the landing past the edge the reach holds.
    inline bool StandPullReachPointAllowed(StandPullLeash const& l, StandPullReachFacts const& r, float x, float y, float z)
    {
        if (!l.on || !r.tankFighting || l.membersSuspended)
            return true;
        bool const defence = r.targetHitsParty || (r.melee && r.tanksTarget);
        float const limit = defence && r.melee ? kStandPullChaseYd : StandPullLeashLimitYd(l, r.melee);
        if (StandPullLeashDistance(x, y, z, l.x, l.y, l.z) <= limit)
            return true;
        float const target = StandPullLeashDistance(r.tx, r.ty, r.tz, l.x, l.y, l.z);
        return defence && (!StandPullReachableFromEdge(limit, r.reachYd, target) || !r.pointSees);
    }

    // TortoiseBots.Run.ChasePathCache: the fallback landing's reach is the one the reach action made its verdict with (a
    // qualified spell's own range), not the role's generic spell range; an unset range keeps the melee/spell defaults.
    inline float StandLeashFallbackReachYd(float reachYd, bool melee, float meleeDistanceYd, float spellRangeYd)
    {
        if (reachYd > 0.0f)
            return reachYd;
        return melee ? meleeDistanceYd : spellRangeYd;
    }

    // The release's hold on a chase ALREADY under way, for the per-tick supervision: StandPullLeashReach holds a new reach to a unit
    // an idle pack wakes while a release suspends the members, but a chase begun before the release is asked no more once the
    // member stands in its target's range (the reach has nothing to walk to), so the supervision reads that chase itself. True: the
    // caller ends the member's chase of this unit (nothing else is stopped); every other suspension (the lead bot's roam, a sight
    // pull) frees the member as before, and a tank dead or out of the fight frees it too.
    inline bool StandPullReleaseChaseHeld(StandPullLeash const& l, bool tankFighting, bool melee, bool idlePackWalkEnters)
    {
        return l.on && tankFighting && l.membersSuspended && l.suspendedByRelease && melee && idlePackWalkEnters;
    }

    // The tank's reach toward a hostile in the leash's fight (#949 dme-9: the tank walked 13.5 yd off the stand toward the pulled
    // treant at both stands and fought there, 12 yd off at the second; dme-10b: the 10 s hold ended and the tank walked 22.6 yd
    // out, 17.5 yd at seq 25). The tank is no member to walk back, and it must pick up what hits another member, but a unit
    // that is not on anyone else comes to it: for the WHOLE fight Free for a unit within the chase edge (kStandPullChaseYd) of
    // the stand (unless it stands by an idle pack) and for one attacking another member of the party within
    // kStandPullTankPickupYd; else Hold: no walk, and the caller ends a chase of THIS target under way. `targetHitsParty` here is
    // a victim other than the tank itself. A ranged unit that attacks the tank from more than kStandPullChaseYd off the stand is held
    // too, by design (the tank's ranged shot, its taunt and its target switch still run; only its walk toward the unit waits: the
    // party's ranged members reach it from the stand's edge); a unit that stays away for kStandPullTankGiveUpMs with nothing hurt
    // releases the hold (l.tankReleased, DungeonRun::StandLeashAwayTick).
    // A unit whose own walk to its hit spot enters an idle pack's waking range is held at a distance, without a time limit
    // (StandPullTankIdlePackHold), and a hold that comes only from that route reports the same stall as the target-spot hold
    // (StandPullHoldStallsPull): Sunken Temple
    // st-r11b step 2930, the pulled High Priest 5273 held at range 30.5 yd off the stand and fled for help, the pickup (a unit on
    // another member within kStandPullTankPickupYd) walked the tank 30.5 yd to it, 12.6 yd from group 7's nearest unit, then group 7,
    // 2 and 3 woke (17 deaths, a wipe loop); st-r11a met the same unit 8.9 yd off its spawn, 20.9 yd from group 7, and nothing woke.
    // The chase edge is no safe approach either: an idle unit 18 yd from the stand with a 16.5 yd waking range
    // makes a target 9 yd out on its line a walk into the range, so the check comes before the edge's exemption. So the pack comes to
    // the stand, or the fight is the pack's: the tank's shot, its taunt and its target switch still run, and one already in reach is
    // fought where the tank stands.
    inline StandPullReach StandPullTankReach(StandPullLeash const& l, StandPullReachFacts const& r, float& wx, float& wy,
        float& wz)
    {
        if (!l.on)
            return StandPullReach::Free;
        float const target = StandPullLeashDistance(r.tx, r.ty, r.tz, l.x, l.y, l.z);
        if (StandPullTankIdlePackHold(r))
            return StandPullReach::Hold;
        // The tank's walk ends at the core's walk spacing (meleeDistance), not its melee range: the same hit spot the members
        // walk to. A target near an idle pack with a clear own walk gets that point move (and already at the spot, holds: its
        // chase ends even inside melee range), never the free chase that could drift into the pack.
        StandPullReach base = StandPullReach::Hold;
        if (l.tankReleased || r.fleeing)
            base = StandPullReach::Free;
        else if (target <= kStandPullChaseYd)
            base = StandPullReach::Free;
        // A unit on another member is picked up, but only from the part of the room the pack came to (dme-10b seq 25 pull #2:
        // the tank followed a unit on a member out of the stand and the party after it).
        else if (r.targetHitsParty && target <= kStandPullTankPickupYd)
            base = StandPullReach::Free;
        if (base != StandPullReach::Free || !r.targetNearIdlePack || r.idlePackWalkEnters)
            return base;
        StandPullWalkPoint const hit = StandPullMeleeHitSpot(r.bx, r.by, r.bz, r.tx, r.ty, r.tz, r.reachYd);
        if (StandPullLeashDistance(r.bx, r.by, r.bz, hit.x, hit.y, hit.z) <= 0.01f)
            return StandPullReach::Hold;
        wx = hit.x;
        wy = hit.y;
        wz = hit.z;
        return StandPullReach::EdgeMove;
    }

    inline StandPullReach StandPullTankReach(StandPullLeash const& l, StandPullReachFacts const& r)
    {
        float wx = 0.0f, wy = 0.0f, wz = 0.0f;
        return StandPullTankReach(l, r, wx, wy, wz);
    }

    // The give-up does not free the tank's reach while its unit stands by an idle pack (StandPullTankReach keeps that hold over
    // l.tankReleased: the walk would wake the pack). Nothing moves then until the unit comes or the pack wakes, and a unit that
    // stands out of the party's own reach (a caster shooting the healer from past the pack, or one a few yards out that melee cannot
    // touch) is never answered: the party sits under its fire for good. A run whose give-up clock is spent (l.giveUpMs) and still holds is
    // stalled, and the tank's reach tells the run (TortoiseBots::run::NoteStandPullHold): it pauses with `yd`, the unit's distance from the
    // stand, in the note. False: no leash, no give-up yet (the clock has not reached kStandPullTankGiveUpMs), no idle pack by it, or a
    // unit the tank already stands in reach of (the core's reach is not even asked for it, so there is no walk to prevent: that is the
    // core's melee reach, not the distance a walk stops short by).
    // The clock is the give-up's evidence: damage since the give-up (l.giveUpMs reset) says the fight moves although the tank is held
    // (a ranged member's casts, the pack on another member), never a stall. A patrol that walks into an active fight's pack does not
    // pause the run for it. The distance from the stand is no guard by itself: a unit inside the chase edge that the tank cannot hit
    // and the party cannot hurt is the same stall as one farther out, and there the give-up clock runs while the release stays off.
    inline bool StandPullHoldStallsPull(StandPullLeash const& l, StandPullReachFacts const& r, float& yd)
    {
        if (!l.on || (!r.targetNearIdlePack && !r.idlePackWalkEnters))
            return false;
        if (r.tankReaches)
            return false;
        if (l.giveUpMs < kStandPullTankGiveUpMs)
            return false;
        yd = StandPullLeashDistance(r.tx, r.ty, r.tz, l.x, l.y, l.z);
        return true;
    }

    // The same stall read again on the run's own tick, for a report the tank's reach queued between ticks (the host's queue): the
    // report carries the fight it saw, and the tick has just refreshed the leash's clocks with its own damage and engaged reads
    // (DungeonRun::StandLeashTick). The give-up clock has to stand spent (l.giveUpMs at kStandPullTankGiveUpMs: damage since resets it,
    // and at the stand it runs while the release stays off), the unit has to be alive and still outside the tank's reach (the core's own
    // melee range: not asked for a unit the tank fights where it stands), and the idle unit that held the walk has to still stand by it
    // (StandPullHoldPackStill or the tank's own route, asked again on the tick, because a patrol walks off between the report and the
    // tick). False: the fight moved since the report and it describes nothing now, never a pause.
    inline bool StandPullHoldStallStill(StandPullLeash const& l, bool targetAlive, bool tankReaches, bool packStill)
    {
        if (!l.on || l.giveUpMs < kStandPullTankGiveUpMs)
            return false;
        if (!targetAlive || tankReaches || !packStill)
            return false;
        return true;
    }

    // gnome-full-1517: the stand-pull chase veto, a step-long outer bound on the tank's reach. Gnomeregan step 170 (12-09,
    // level 34): the hold was lifted 10 s into the fight and the tank chased Dark Iron Agents 30-105 yd off its group-12 stand;
    // 110 s later it died 104.9 yd from the stand, 12.8 yd from group 14's point and 30 yd from group 13's, the whole party after
    // it (wipe). Nothing bounds that chase once the leash is gone: the tank's reach is Free for a fleeing unit, for a unit on
    // another member within kStandPullTankPickupYd and after the give-up release, and the leash itself drops at that fight's end or
    // once the lead bot has been past kStandPullTankRoamYd for kStandPullRoamGraceMs.
    // This veto holds whatever the target is (fleeing, on a member, after the give-up release, after the hold lift and after the
    // leash dropped: that is the point). kStandChaseVetoPackYd 50 covers every spot on the group-12 ramp more than kStandChaseVetoYd
    // from the stand: a point 40.5 yd from the stand toward group 13 is 45.9 yd from group 13's pull point.
    constexpr float kStandChaseVetoYd = kStandPullTankPickupYd;   // 40: past this from the stand ...
    constexpr float kStandChaseVetoPackYd = 50.0f;                // ... and within this of a later pull/boss row's point: no reach
    constexpr float kStandChaseVetoSamePackYd = 15.0f;            // a later row this close to the current row's point is the same pack
    constexpr std::size_t kStandChaseVetoPoints = 4;              // the next four pull/boss rows of the leg
    struct StandChaseVeto
    {
        bool on = false;
        float x = 0.0f, y = 0.0f, z = 0.0f;                       // the row's stand (the plan's move row)
        std::size_t n = 0;
        float px[kStandChaseVetoPoints] = {}, py[kStandChaseVetoPoints] = {}, pz[kStandChaseVetoPoints] = {};
    };

    // True: the target stands MORE than kStandChaseVetoYd (3D) from the stand and within kStandChaseVetoPackYd of one of the n
    // points. Nothing past the stand's own chase edge is reached then: the tank stands where it is, its other actions go on.
    inline bool StandChaseVetoed(StandChaseVeto const& v, float tx, float ty, float tz)
    {
        if (!v.on || v.n == 0)
            return false;
        if (StandPullLeashDistance(tx, ty, tz, v.x, v.y, v.z) <= kStandChaseVetoYd)
            return false;
        for (std::size_t i = 0; i < v.n && i < kStandChaseVetoPoints; ++i)
            if (StandPullLeashDistance(tx, ty, tz, v.px[i], v.py[i], v.pz[i]) <= kStandChaseVetoPackYd)
                return true;
        return false;
    }

    // What the per-tick supervision reads about a member in the leash's fight (the glue fills it).
    struct StandPullSuperviseFacts
    {
        StandPullReachFacts reach;   // melee, the member, its target (when hasTarget), reachYd, targetHitsParty, tanksTarget, tankFighting
        bool hasTarget = false;
        bool underAttack = false;    // a hostile is on the member itself: it answers it where it stands
        bool pointSees = true;       // the walk-back point sees the member's current target (the glue reads it from the point this returns)
    };

    // Whether the per-tick supervision reads a member (never the tank): in combat, and out of combat too while the party's
    // pull is under way (tankFighting, StandPullTankHolds). #1265: a ranged member walked past the edge before the fight
    // reached him, and nothing walked him back until it did. busy: at his food or drink, or at a loot window; out of
    // combat he is not walked off it.
    inline bool StandPullSupervisesMember(bool inCombat, bool tankFighting, bool busy)
    {
        return inCombat || (tankFighting && !busy);
    }

    // A member past its edge whose target is in range never calls its reach (nothing out of range to walk to): nobody
    // walks it back (DME 12-08 seq 25: the priest, mage, rogue and hunter 13-17 yd out for 35 s). True: the member is
    // walked to (wx, wy, wz), kStandPullEdgeMarginYd inside its edge on the line to the stand. False: it stays: no leash,
    // the tank dead or out of the fight, a hostile on the member, inside the leash, a walk-back point that cannot see its target
    // (pointSees), a unit the member can reach only from outside the leash (it must move there; its reach does, and the leash does not pull it back),
    // or a unit attacking the party that the walk-back point is out of range of (the member keeps casting where it stands).
    inline bool StandPullLeashWalkBack(StandPullLeash const& l, StandPullSuperviseFacts const& s, float& wx, float& wy,
        float& wz)
    {
        StandPullReachFacts const& r = s.reach;
        if (!l.on || l.membersSuspended || !r.tankFighting || s.underAttack)
            return false;
        // A walk to a point that cannot see the member's target would stop its casts: it stays (round-6 review).
        if (s.hasTarget && !s.pointSees)
            return false;
        bool const defence = s.hasTarget && (r.targetHitsParty || (r.melee && r.tanksTarget));
        float const limit = defence && r.melee ? kStandPullChaseYd : StandPullLeashLimitYd(l, r.melee);
        float const bot = StandPullLeashDistance(r.bx, r.by, r.bz, l.x, l.y, l.z);
        if (bot <= limit + kStandPullEdgeMarginYd)
            return false;
        if (defence && !StandPullReachableFromEdge(limit, r.reachYd, StandPullLeashDistance(r.tx, r.ty, r.tz, l.x, l.y, l.z)))
            return false;
        float const k = (limit - kStandPullEdgeMarginYd) / bot;
        wx = l.x + (r.bx - l.x) * k;
        wy = l.y + (r.by - l.y) * k;
        wz = l.z + (r.bz - l.z) * k;
        // A unit attacking the party is no reason to walk the member where it could not reach that unit: a walk-back point
        // out of range of it would start the member out again by its reach (#949 r6 L2: walk back, reach, walk out, walk back).
        if (defence && StandPullLeashDistance(wx, wy, wz, r.tx, r.ty, r.tz) > r.reachYd)
            return false;
        return true;
    }

    // fu-holdleash: the sweeping hold's leash on the tank's reach (DungeonRun::HoldTankLeashFor fills it while the run is in a
    // HoldSweeps hold's event fight, r.holdSweepFightMs 0, a step that is no escort). zf-stairs-2010: the tank's chase followed a
    // Sandfury down the ramp to the stairs' base, 50 yd off the spot, between the run's own 4 s move orders (HoldLeashTick);
    // zf-full2-1733: 29.7 yd off on wave 2, then the wipe. A unit that runs down the ramp is the wave's, not the tank's.
    struct HoldTankLeash
    {
        bool on = false;
        float x = 0.0f, y = 0.0f, z = 0.0f; // the hold spot
        float edgeYd = 0.0f;                // the fight edge: the hold's radius + kHoldLeashOverYd
        float crewYd = 0.0f;                // radius + kCrewSweepOverYd for a kPlanFlagCrewGuard hold, else 0
    };

    // The tank's reach toward a hostile under a sweeping hold's leash: Free within the edge (the unit comes to the spot) and
    // inside a crew-guard hold's crew bound (the sweep picks idle units out to radius + 10 yd there, and a taunted unit past the
    // edge is the crew's, not a chase); else Hold: no walk, and the caller ends a chase of THIS target under way. A fleeing
    // unit is NOT freed here (unlike StandPullTankReach): a runner down the ramp is the wave's, the party kills it when it
    // comes back.
    inline StandPullReach HoldTankReach(HoldTankLeash const& l, float tx, float ty, float tz)
    {
        if (!l.on)
            return StandPullReach::Free;
        float const d = StandPullLeashDistance(tx, ty, tz, l.x, l.y, l.z);
        if (d <= l.edgeYd)
            return StandPullReach::Free;
        if (l.crewYd > 0.0f && d <= l.crewYd)
            return StandPullReach::Free;
        return StandPullReach::Hold;
    }

    // Maraudon orange step 286, rule 2 (rule 1 and the ring helpers it uses sit above, next to the movement policy): the tank meets such a
    // pack kStandHoldInterceptYd in front of the stand, toward the pack, instead of walking back onto it (StandHoldInterceptPoint), so the
    // pack stops at the tank and the members on the stand stay out of the rings.
    // Rules 1 and 2 stop at the stand's own leash (marap-full3-1950 step 171: three sludges stood on the stand, the rings pushed the party 11+
    // yd out, the tank was released by a heal and the fight ran east into the next packs; 8 dead):
    // 3. A pack already at the stand is no intercept: within kStandHoldInterceptYd + 1 yd of it the tank holds the stand.
    // 4. A step-out point is taken only within kStandRingStepOutMaxYd of the stand, and not one nearer to a unit nobody has pulled
    //    than the member's own spot; otherwise the member keeps its place and takes the aura.
    constexpr float kStandHoldInterceptYd = 10.0f;    // the tank meets a ringed pack this far in front of the stand
    constexpr float kStandRingStepOutMaxYd = 10.0f;   // a step-out point this far from the stand at most, else the member keeps its place
    constexpr int kStandRingStepOutHeadings = 16;     // the round of headings the fallback search takes
    constexpr float kStandRingStepOutStepYd = 0.5f;   // ... in steps this long
    constexpr float kStandRingStepOutSearchYd = 20.0f; // ... out to this far from the member (a point inside the stand's bound is never farther)

    // The member's own read of one candidate landing: true when it can walk there, writing the floor's height (the walkable mesh
    // under the point, a floor within kStandLeashStepOutDropYd of the member's feet, its own sight of the point). The geometry
    // search asks this for every candidate it would take, so a landing the member cannot walk to is passed over and the next
    // heading is tried instead of leaving it in the aura.
    using StandLeashStepOutWalk = std::function<bool(float x, float y, float& z)>;

    // Where a member standing at (bx, by) inside a ring steps to: pushed out along the ray from the unit to the member to the clear
    // radius plus kStandPullEdgeMarginYd, unit by unit, repeated while another ring holds the point (the rings overlap). A landing is
    // taken only clear of every ring, within kStandRingStepOutMaxYd of the stand (sx, sy), not nearer to a pack nobody has pulled
    // (idlePacks: the units nobody has pulled, read by the caller) than the member's own spot, and walkable (walk: the member's map
    // read, asked of every candidate); when the pushed point fails one of those, the nearest point that meets them on a round of
    // headings around the member is taken: a ring east of the stand is left to the west, inside its leash, not 11 yd out. False: the
    // member is clear, or no such point was found (the member keeps its place; the caller then leaves it to its own step-out).
    inline bool StandLeashRingStepOutPoint(float bx, float by, float sx, float sy, std::vector<StandLeashRingUnit> const& units,
        std::vector<StandPullIdlePack> const& idlePacks, StandLeashStepOutWalk const& walk, float& ox, float& oy, float& oz)
    {
        if (!StandLeashInRing(bx, by, units))
            return false;
        auto takeable = [&](float px, float py, float& pz)
        {
            if (StandLeashInRing(px, py, units))
                return false;
            // The ring is dodged only inside the stand's own leash: a point past kStandRingStepOutMaxYd would walk the member out of
            // the tank's pick-up (and of the fight's tether) to get out of one aura.
            float const sdx = px - sx, sdy = py - sy;
            if (sdx * sdx + sdy * sdy > kStandRingStepOutMaxYd * kStandRingStepOutMaxYd)
                return false;
            // ... and never toward a pack nobody has pulled: a point nearer to one than the member's own spot wakes it on the way.
            for (StandPullIdlePack const& p : idlePacks)
            {
                float const pdx = px - p.x, pdy = py - p.y;
                float const bdx = bx - p.x, bdy = by - p.y;
                if (pdx * pdx + pdy * pdy < bdx * bdx + bdy * bdy)
                    return false;
            }
            return walk(px, py, pz);
        };
        float px = bx, py = by;
        for (int i = 0; i < kStandLeashRingPushes && StandLeashInRing(px, py, units); ++i)
            for (StandLeashRingUnit const& u : units)
            {
                float dx = px - u.x, dy = py - u.y;
                float const d = std::sqrt(dx * dx + dy * dy);
                float const want = StandLeashRingClearRadius(u.keepout) + kStandPullEdgeMarginYd;
                if (d >= want)
                    continue;
                if (d < 0.01f)
                {
                    dx = 1.0f;
                    dy = 0.0f;
                }
                else
                {
                    dx /= d;
                    dy /= d;
                }
                px = u.x + dx * want;
                py = u.y + dy * want;
            }
        float pz = 0.0f;
        if (takeable(px, py, pz))
        {
            ox = px;
            oy = py;
            oz = pz;
            return true;
        }
        float bestD = 0.0f;
        bool have = false;
        for (int i = 0; i < kStandRingStepOutHeadings; ++i)
        {
            float const angle = static_cast<float>(i) * (2.0f * 3.14159265f / static_cast<float>(kStandRingStepOutHeadings));
            float const dx = std::cos(angle), dy = std::sin(angle);
            for (float d = kStandRingStepOutStepYd; d <= kStandRingStepOutSearchYd; d += kStandRingStepOutStepYd)
            {
                float const qx = bx + dx * d, qy = by + dy * d;
                float qz = 0.0f;
                if (!takeable(qx, qy, qz))
                    continue;
                if (!have || d < bestD)
                {
                    have = true;
                    bestD = d;
                    ox = qx;
                    oy = qy;
                    oz = qz;
                }
                break;
            }
        }
        return have;
    }

    // The tank's meeting point with a ringed pack that is still out: kStandHoldInterceptYd from the stand on the line to the nearest
    // ringed unit, z interpolated along that line. False: no ringed unit, or the nearest stands within kStandHoldInterceptYd + 1 yd of
    // the stand (the pack is already at it: the tank holds the stand, and an intercept a yard short of it would walk the fight off).
    inline bool StandHoldInterceptPoint(float sx, float sy, float sz, std::vector<StandLeashRingUnit> const& units,
        float& ix, float& iy, float& iz)
    {
        bool have = false;
        float best = 0.0f;
        StandLeashRingUnit nearest;
        for (StandLeashRingUnit const& u : units)
        {
            float const dx = u.x - sx, dy = u.y - sy;
            float const d = std::sqrt(dx * dx + dy * dy);
            if (!have || d < best)
            {
                have = true;
                best = d;
                nearest = u;
            }
        }
        if (!have || best <= kStandHoldInterceptYd + 1.0f)
            return false;
        float const k = kStandHoldInterceptYd / best;
        ix = sx + (nearest.x - sx) * k;
        iy = sy + (nearest.y - sy) * k;
        iz = sz + (nearest.z - sz) * k;
        return true;
    }
}
