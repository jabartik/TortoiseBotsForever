#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "StandPullLeashPolicy.h"

// Pure policy for the fight tether of a dungeon run (issue #1049).
//
// Maraudon orange step 285 (mara-18, 2026-12-08): the party strung out 8-83 yd from the stand, the mage stood 55 yd out for 90 s
// shooting a sludge, the healer stood on the lower floor and never reached the tank, and the stand-pull leash walked members
// back only twice (it goes off when the tank roams 20 yd from the stand, when the tank dies, and it never walks a member
// something is hitting). Marap-first: a hunter kited 70-110 yd off along a patrol lane.
//
// The tether is one rule that holds for the whole fight, bots only, in a running dungeon run:
// - every member that is not the tank stays within kFightTetherYd of the tank (the anchor); ranged members and healers
//   always, melee only while the unit they chase runs from the fight (a runner);
// - a healer also stays within its heal range of the living tank and in line of sight of it;
// - a member past the bound stops chasing and kiting and walks back to a point inside it (a cast under way is left to finish
//   unless the member is far past the bound), and a unit it would have to leave the bound to reach is no pick;
// - during a stand pull (the stand-pull leash armed: the pulled pack comes to the stand, the tank may fetch it from far out) the
//   anchor is the stand; once the leash is gone (the fight moved off the stand, the tank roamed past its grace) it is the tank,
//   or with the tank dead the spot where it fell.
// The stand-pull leash (StandPullLeashPolicy.h) is tighter and keeps its own members: the tether only walks a member the leash
// did not walk in the same tick (one owner per member per tick), and it never loosens the leash.
namespace ai
{
    constexpr float kFightTetherYd = 30.0f;            // the bound from the anchor (AiPlayerbot.DungeonRunFightTetherYd)
    constexpr float kFightTetherEdgeMarginYd = 3.0f;   // a walk back ends this far inside the bound; a kite lands inside it too
    constexpr float kFightTetherStopShortYd = 5.0f;    // a direct or out-of-sight walk ends this far from the reference, not on its feet
    constexpr float kFightTetherHealMarginYd = 2.0f;   // a healer keeps this much inside its heal range of the tank
    constexpr float kFightTetherCastOverYd = 8.0f;     // a cast under way is walked away from only this far past the bound
    constexpr std::uint32_t kFightTetherTargetHoldMs = 8000;  // a unit the member was walked back from needs no walk for this long (no walk out, walk back loop)
    constexpr std::uint32_t kFightTetherBackoffMs = 10000;    // a walk back that makes no headway for kFightTetherNoHeadwayWalks gives the member to its own movement this long
    constexpr unsigned kFightTetherDirectAfterWalks = 3;      // walks with no headway: the next goes to the reference's own spot (a point the navmesh knows)
    constexpr unsigned kFightTetherNoHeadwayWalks = 6;
    constexpr float kFightTetherHeadwayYd = 2.0f;             // a walk back that did not bring the member this much closer made no headway
    constexpr std::uint32_t kFightTetherWalkBackMs = 2000; // one walk back per member this often (the run's tick is 1 s)

    enum class FightTetherRole : std::uint8_t { Melee, Ranged, Healer };

    struct FightTether
    {
        bool on = false;
        float limitYd = kFightTetherYd;                 // the key; <= 0: no tether
        float ax = 0.0f, ay = 0.0f, az = 0.0f;          // the anchor: the tank, or the stand
        bool anchorIsStand = false;
        bool tankAlive = false;                         // the living tank on this map: a healer's reach is measured to it
        float tx = 0.0f, ty = 0.0f, tz = 0.0f;          // ... its spot
    };

    struct FightTetherMember
    {
        FightTetherRole role = FightTetherRole::Ranged;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        float healRangeYd = 40.0f;                      // a healer's spell range
        bool seesTank = true;                           // line of sight member -> tank (a healer's)
        bool casting = false;                           // a cast is under way (a walk would cancel it)
        bool targetFleeing = false;                     // the unit it fights runs from the fight (a melee member's only reason to be tethered)
    };

    inline float FightTetherDist(float ax, float ay, float az, float bx, float by, float bz)
    {
        float const dx = ax - bx, dy = ay - by, dz = az - bz;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    // The anchor of the fight: the stand while the stand-pull leash is armed, else the living tank, else (the tank dead) the spot
    // where it fell (`lx..`).
    inline void FightTetherAnchor(FightTether& t, bool leashOn, float sx, float sy, float sz, bool tankAlive, float lx, float ly, float lz)
    {
        t.tankAlive = tankAlive;
        t.tx = lx; t.ty = ly; t.tz = lz;
        bool const stand = leashOn;
        t.anchorIsStand = stand;
        t.ax = stand ? sx : lx;
        t.ay = stand ? sy : ly;
        t.az = stand ? sz : lz;
    }

    // How far from the anchor the member may stand: the bound.
    inline float FightTetherBoundYd(FightTether const& t, FightTetherMember const&)
    {
        return t.limitYd;
    }

    // How far from the living tank a healer may stand: its heal range less the margin, never past the bound.
    inline float FightTetherHealYd(FightTether const& t, FightTetherMember const& m)
    {
        return std::min(t.limitYd, m.healRangeYd - kFightTetherHealMarginYd);
    }

    // A healer that is out of its heal range of the living tank, or out of its sight.
    inline bool FightTetherOutOfHealReach(FightTether const& t, FightTetherMember const& m)
    {
        return m.role == FightTetherRole::Healer && t.tankAlive &&
            (FightTetherDist(m.x, m.y, m.z, t.tx, t.ty, t.tz) > FightTetherHealYd(t, m) || !m.seesTank);
    }

    // Whether the tether holds this member at all: ranged and healers always, melee only on a runner.
    inline bool FightTetherApplies(FightTether const& t, FightTetherMember const& m)
    {
        if (!t.on || t.limitYd <= 0.0f)
            return false;
        return m.role != FightTetherRole::Melee || m.targetFleeing;
    }

    // The member is past the bound: from the anchor; a healer with a living tank is held to the tank instead (its heal range of it and
    // its sight), whatever the anchor: with a stand pull's tank fetching the pack far out no spot would satisfy both, and the live
    // tank's healing comes first.
    inline bool FightTetherOutside(FightTether const& t, FightTetherMember const& m)
    {
        if (!FightTetherApplies(t, m))
            return false;
        if (m.role == FightTetherRole::Healer && t.tankAlive)
            return FightTetherOutOfHealReach(t, m);
        return FightTetherDist(m.x, m.y, m.z, t.ax, t.ay, t.az) > FightTetherBoundYd(t, m);
    }

    // The spot a walk back heads for: the living tank for a healer, else the anchor (the supervision measures its headway to it too).
    inline void FightTetherReference(FightTether const& t, FightTetherMember const& m, float& rx, float& ry, float& rz)
    {
        if (m.role == FightTetherRole::Healer && t.tankAlive)
        {
            rx = t.tx; ry = t.ty; rz = t.tz;
            return;
        }
        rx = t.ax; ry = t.ay; rz = t.az;
    }

    // The walk back: true with the point (wx, wy, wz) on the way from the member to its reference (FightTetherReference),
    // kFightTetherEdgeMarginYd inside the bound; its height is the reference's (a point between two floors is no ground).
    // `direct`: the point is on the way to the reference itself (a walk back that made no headway: a wall or another floor between),
    // and so is one for a healer out of sight only: it ends kFightTetherStopShortYd short of the reference, not on the tank's feet (a
    // member already that close gets no walk). A cast under way is left to finish unless the member is more than
    // kFightTetherCastOverYd past the bound.
    inline bool FightTetherWalkBack(FightTether const& t, FightTetherMember const& m, float& wx, float& wy, float& wz, bool direct = false)
    {
        if (!FightTetherOutside(t, m))
            return false;
        float bound = FightTetherBoundYd(t, m);
        float rx, ry, rz;
        FightTetherReference(t, m, rx, ry, rz);
        if (m.role == FightTetherRole::Healer && t.tankAlive)
            bound = FightTetherHealYd(t, m);
        float const d = FightTetherDist(m.x, m.y, m.z, rx, ry, rz);
        if (m.casting && d <= bound + kFightTetherCastOverYd)
            return false;
        float const inside = std::max(1.0f, bound - kFightTetherEdgeMarginYd);
        float stop = inside;
        if (direct || d <= inside)
        {
            if (d <= kFightTetherStopShortYd)
            {
                // Already that close and still out of sight (a thin wall, a corner): the tank's own spot is the point.
                if (m.role == FightTetherRole::Healer && !m.seesTank)
                {
                    wx = rx; wy = ry; wz = rz;
                    return true;
                }
                return false;
            }
            stop = kFightTetherStopShortYd;
        }
        float const k = stop / d;
        wx = rx + (m.x - rx) * k;
        wy = ry + (m.y - ry) * k;
        wz = rz;
        return true;
    }

    // Whether a spot is inside the bound (a kite or flee landing): from the anchor; a healer with a living tank, within its heal range of it.
    inline bool FightTetherPointAllowed(FightTether const& t, FightTetherMember const& m, float px, float py, float pz)
    {
        if (!FightTetherApplies(t, m))
            return true;
        if (m.role == FightTetherRole::Healer && t.tankAlive)
            return FightTetherDist(px, py, pz, t.tx, t.ty, t.tz) <= FightTetherHealYd(t, m);
        return FightTetherDist(px, py, pz, t.ax, t.ay, t.az) <= FightTetherBoundYd(t, m);
    }

    // Whether the member may go for a unit at (ux, uy, uz) with a reach of reachYd (a spell's range, the melee reach): not when it
    // would have to stand past the bound to reach it (the bound itself, on the anchor's line to the unit, is the farthest it stands).
    // This is the full envelope, not a rounded one: the ranged approach's own stop distance, its sight and the bound are enforced
    // when the firing point is picked, and a pick stricter than the walk benches units the walk could reach (a 30 yd spell at a
    // 30 yd bound lost a 1 yd band to a 4 yd slack). A melee member is only asked about a runner (FightTetherApplies).
    inline bool FightTetherMayReach(FightTether const& t, FightTetherMember const& m, float ux, float uy, float uz, float reachYd)
    {
        if (!FightTetherApplies(t, m))
            return true;
        float const bound = FightTetherBoundYd(t, m);
        return FightTetherDist(ux, uy, uz, t.ax, t.ay, t.az) <= bound + std::max(0.0f, reachYd);
    }
}
