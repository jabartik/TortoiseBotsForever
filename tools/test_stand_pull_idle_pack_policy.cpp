// The idle-pack hold under a stand pull's leash: a melee member or the tank is released only when its OWN way to its hit
// spot (its reach short of the target, on its side) stays outside every idle unit's waking range plus the margin; otherwise
// the hold stays, without a time limit. Both measured cases by their coordinates: Scholomance x1 (released) and the Sunken
// Temple st-r11b wipe (held). Pure; ai/playerbot/policy/combat/StandPullLeashPolicy.h.
#include "../ai/playerbot/policy/combat/StandPullLeashPolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

// A unit as the summon rule reads it: the summoner or the creator as looked up, and whether it fights the member's party.
struct Maker
{
    bool alive = true;
    bool inCombat = false;
    bool withParty = false;
    float awayYd = 5.0f; // from the unit it made
    bool IsAlive() const { return alive; }
    bool IsInCombat() const { return inCombat; }
};

static bool SummonInFight(Maker* summoner, Maker* creator)
{
    return ai::StandLeashMakerInFight<Maker>({summoner, creator}, [](Maker* maker) { return maker->awayYd; },
        [](Maker* maker) { return maker->withParty; });
}

static ai::StandPullLeash Leash(float x = 0.0f, float y = 0.0f, float z = 0.0f)
{
    ai::StandPullLeash l;
    l.on = true;
    l.x = x;
    l.y = y;
    l.z = z;
    l.fightMs = 120000;
    return l;
}

static ai::StandPullReachFacts Melee(float bx, float by, float bz, float tx, float ty, float tz, float reachYd = 4.5f)
{
    ai::StandPullReachFacts r;
    r.melee = true;
    r.tankFighting = true;
    r.reachYd = reachYd;
    r.bx = bx;
    r.by = by;
    r.bz = bz;
    r.tx = tx;
    r.ty = ty;
    r.tz = tz;
    return r;
}

// The straight route from where the bot stands to its hit spot enters the pack's waking range plus the rule's margin.
static bool WalkEntersIdlePack(ai::StandPullReachFacts const& r, ai::StandPullIdlePack const& pack)
{
    ai::StandPullWalkPoint const hit = ai::StandPullMeleeHitSpot(r.bx, r.by, r.bz, r.tx, r.ty, r.tz, r.reachYd);
    ai::StandPullWalkPoint const route[2] = {{r.bx, r.by, r.bz}, hit};
    return ai::StandPullSupportWalkEntersIdlePack(route, 2, &pack, 1, ai::kStandPullIdlePackRouteMarginYd);
}

static ai::StandPullIdlePack Pack(float x, float y, float z, float radius = 15.5f, float floorYd = 7.5f)
{
    ai::StandPullIdlePack p;
    p.x = x;
    p.y = y;
    p.z = z;
    p.radius = radius;
    p.floorYd = floorYd;
    return p;
}

static bool RouteEnters(std::vector<ai::StandPullWalkPoint> const& route, ai::StandPullIdlePack const& pack,
    float extraYd = 1.5f)
{
    return ai::StandPullSupportWalkEntersIdlePack(route.data(), route.size(), &pack, 1, extraYd);
}

int main()
{
    float wx = 0.0f, wy = 0.0f, wz = 0.0f;

    // The rule's margin is the waking range plus 1-2 yd, and an already-inside route may walk out, never closer.
    {
        ai::StandPullIdlePack const pack{0.0f, 0.0f, 16.5f, 0.0f};
        ai::StandPullWalkPoint const away[2] = {{0.0f, 12.0f, 0.0f}, {0.0f, 20.0f, 0.0f}};
        ai::StandPullWalkPoint const closer[2] = {{0.0f, 12.0f, 0.0f}, {0.0f, 10.0f, 0.0f}};
        ai::StandPullWalkPoint const outsideIn[2] = {{0.0f, 18.5f, 0.0f}, {0.0f, 17.5f, 0.0f}}; // just outside 16.5+1.5: enters
        CHECK(!ai::StandPullSupportWalkEntersIdlePack(away, 2, &pack, 1, ai::kStandPullIdlePackRouteMarginYd));
        CHECK(ai::StandPullSupportWalkEntersIdlePack(closer, 2, &pack, 1, ai::kStandPullIdlePackRouteMarginYd));
        CHECK(ai::StandPullSupportWalkEntersIdlePack(outsideIn, 2, &pack, 1, ai::kStandPullIdlePackRouteMarginYd));
        CHECK(!ai::StandPullSupportWalkEntersIdlePack(outsideIn, 2, &pack, 1, 0.0f)); // outside 16.5 without the margin
    }

    // The hit spot is melee reach short of the target on the bot's side; within reach it is where the bot stands.
    {
        ai::StandPullWalkPoint const hit = ai::StandPullMeleeHitSpot(0.0f, 0.0f, 0.0f, 10.0f, 0.0f, 0.0f, 4.0f);
        CHECK(std::fabs(hit.x - 6.0f) < 0.01f && std::fabs(hit.y) < 0.01f);
        ai::StandPullWalkPoint const here = ai::StandPullMeleeHitSpot(0.0f, 0.0f, 0.0f, 4.0f, 0.0f, 0.0f, 4.0f);
        CHECK(here.x == 0.0f && here.y == 0.0f);
    }

    // Scholomance x1 (24 Dec): fight point 250,132, the rogue at 250,143.1, the Adept it must reach at 257.1,134.8; an
    // unseen sleeper at ~240,148 with its 19 yd waking range. The Adept's spot is inside the range plus reach, but the
    // rogue's own walk to its hit spot (away from the sleeper) never comes closer: released, not held.
    {
        ai::StandPullIdlePack const sleeper{240.0f, 148.0f, 19.0f, 0.0f};
        CHECK(ai::StandPullTargetNearIdlePack(257.1f, 134.8f, 0.0f, &sleeper, 1, 4.5f)); // the old target-spot read held
        ai::StandPullLeash l = Leash(250.0f, 132.0f, 0.0f);
        ai::StandPullReachFacts rogue = Melee(250.0f, 143.1f, 0.0f, 257.1f, 134.8f, 0.0f, 4.5f);
        rogue.tanksTarget = true;
        rogue.targetHitsParty = true;
        rogue.targetNearIdlePack = true;
        CHECK(!WalkEntersIdlePack(rogue, sleeper));
        rogue.idlePackWalkEnters = false;
        // Released to its own hit spot by a point move (never a free chase that could step behind the Adept into the pack).
        CHECK(ai::StandPullLeashReach(l, rogue, wx, wy, wz) == ai::StandPullReach::EdgeMove);
        ai::StandPullWalkPoint const hit = ai::StandPullMeleeHitSpot(rogue.bx, rogue.by, rogue.bz, rogue.tx, rogue.ty,
            rogue.tz, rogue.reachYd);
        CHECK(std::fabs(wx - hit.x) < 0.01f && std::fabs(wy - hit.y) < 0.01f && std::fabs(wz - hit.z) < 0.01f);
        rogue.targetNearIdlePack = false;
        CHECK(ai::StandPullLeashReach(l, rogue, wx, wy, wz) == ai::StandPullReach::Free);
        // The tank at 250,132 walks 7.6 yd to the Adept: its own route stays outside the sleeper's range too.
        ai::StandPullReachFacts tank = Melee(250.0f, 132.0f, 0.0f, 257.1f, 134.8f, 0.0f, 5.0f);
        tank.melee = true;
        tank.targetHitsParty = true;
        CHECK(!WalkEntersIdlePack(tank, sleeper));
        tank.idlePackWalkEnters = false;
        CHECK(ai::StandPullTankReach(l, tank) == ai::StandPullReach::Free);
    }

    // Sunken Temple st-r11b step 2930 (17 deaths, wipe loop): stand -486,-62, group 7's seven units at 19 yd waking range,
    // the High Priest 5273 at -459.898,-77.784 (30.5 yd off the stand, 12.6 yd from group 7's nearest unit), on another
    // member and fleeing; its 20 s give-up runs too. Both the tank and the rogue's own walk to their hit spots enter group
    // 7's waking range, at 5 s and at 60 s: held with no time limit.
    {
        ai::StandPullIdlePack const packs[7] = {
            {-457.172f, -90.047f, 19.0f, -90.828f},
            {-466.791f, -92.109f, 19.0f, -90.828f},
            {-466.500f, -94.773f, 19.0f, -90.828f},
            {-466.660f, -97.500f, 19.0f, -90.828f},
            {-457.240f, -97.740f, 19.0f, -90.828f},
            {-448.944f, -93.911f, 19.0f, -90.828f},
            {-448.423f, -91.533f, 19.0f, -90.828f},
        };
        ai::StandPullLeash l = Leash(-486.0f, -62.0f, -90.73f);
        ai::StandPullReachFacts target = Melee(-486.0f, -62.0f, -90.73f, -459.898f, -77.784f, -90.828f, 5.0f);
        target.targetHitsParty = true;
        target.fleeing = true;
        ai::StandPullWalkPoint const hit = ai::StandPullMeleeHitSpot(target.bx, target.by, target.bz,
            target.tx, target.ty, target.tz, target.reachYd);
        ai::StandPullWalkPoint const route[2] = {{-486.0f, -62.0f, -90.73f}, hit};
        CHECK(ai::StandPullSupportWalkEntersIdlePack(route, 2, packs, 7, ai::kStandPullIdlePackRouteMarginYd));
        for (std::uint32_t ms : {5000u, 60000u})
        {
            l.fightMs = ms;
            // Tank: held at the stand (and over its give-up release: the release does not free the pack's walk).
            ai::StandPullReachFacts tank = target;
            tank.idlePackWalkEnters = true;
            l.tankReleased = false;
            CHECK(ai::StandPullTankReach(l, tank) == ai::StandPullReach::Hold);
            l.tankReleased = true;
            CHECK(ai::StandPullTankReach(l, tank) == ai::StandPullReach::Hold);
            // The rogue (a melee defence on another member), the same way: still held, no 5 s release.
            ai::StandPullReachFacts rogue = target;
            rogue.bx = l.x; rogue.by = l.y; rogue.bz = l.z;
            rogue.reachYd = 4.5f;
            rogue.tanksTarget = true;
            rogue.idlePackWalkEnters = true;
            CHECK(ai::StandPullLeashReach(l, rogue, wx, wy, wz) == ai::StandPullReach::Hold);
        }
    }

    // A target inside the chase edge by an idle pack is no safe walk either (the file's own example: idle unit 18 yd off
    // the stand with a 16.5 yd waking range, target 9 yd out on its line). The walk's first yards enter the range: held,
    // not the old Free from the chase edge.
    {
        ai::StandPullIdlePack const sleeper{18.0f, 0.0f, 16.5f, 0.0f};
        ai::StandPullLeash l = Leash();
        ai::StandPullReachFacts rogue = Melee(0.0f, 0.0f, 0.0f, 9.0f, 0.0f, 0.0f, 5.0f);
        rogue.targetHitsParty = true;
        CHECK(WalkEntersIdlePack(rogue, sleeper));
        rogue.idlePackWalkEnters = true;
        CHECK(ai::StandPullLeashReach(l, rogue, wx, wy, wz) == ai::StandPullReach::Hold);
        ai::StandPullReachFacts tank = rogue;
        CHECK(ai::StandPullTankReach(l, tank) == ai::StandPullReach::Hold);
    }

    // A target past the leash whose own way stays clear of every idle pack is not held: past kStandPullComeMs the melee
    // member gets the exact edge point walk (10 yd edge, 1 yd margin: x=9), never a chase, and before it holds.
    {
        ai::StandPullLeash l = Leash();
        l.fightMs = 0;
        ai::StandPullReachFacts r = Melee(0.0f, 0.0f, 0.0f, 22.0f, 0.0f, 0.0f, 5.0f);
        r.targetHitsParty = false;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Hold);
        r.idlePackWalkEnters = false; // the route is clear of every idle pack
        l.fightMs = ai::kStandPullComeMs;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::EdgeMove);
        CHECK(wx == ai::kStandPullChaseYd - ai::kStandPullEdgeMarginYd && wy == 0.0f && wz == 0.0f);
        // ... and the same target's route into an idle pack stays held at 60 s, without a time limit.
        r.idlePackWalkEnters = true;
        l.fightMs = 60000;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Hold);
    }

    // A melee member's target inside the leash that is not the party's fight is still held when its own walk enters a pack.
    {
        ai::StandPullLeash l = Leash();
        ai::StandPullReachFacts r = Melee(0.0f, 0.0f, 0.0f, 4.0f, 0.0f, 0.0f, 5.0f);
        r.idlePackWalkEnters = true;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Hold);
        r.idlePackWalkEnters = false;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Free);
    }

    // A release suspension keeps the melee member with the tank only when its own walk enters the pack; a clear walk frees it.
    {
        ai::StandPullLeash l = Leash();
        l.membersSuspended = true;
        l.suspendedByRelease = true;
        ai::StandPullReachFacts r = Melee(0.0f, 0.0f, 0.0f, 9.0f, 0.0f, 0.0f, 5.0f);
        r.targetHitsParty = true;
        r.idlePackWalkEnters = true;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Hold);
        r.idlePackWalkEnters = false;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Free);
    }

    // The tank: a clear walk inside the edge is Free; a walk entering the pack is held without a time limit.
    {
        ai::StandPullLeash l = Leash();
        ai::StandPullReachFacts r = Melee(0.0f, 0.0f, 0.0f, 9.0f, 0.0f, 0.0f, 5.0f);
        r.targetHitsParty = true;
        r.idlePackWalkEnters = true;
        l.fightMs = 1000;
        CHECK(ai::StandPullTankReach(l, r) == ai::StandPullReach::Hold);
        l.fightMs = 60000;
        CHECK(ai::StandPullTankReach(l, r) == ai::StandPullReach::Hold);
        r.idlePackWalkEnters = false;
        CHECK(ai::StandPullTankReach(l, r) == ai::StandPullReach::Free);
        r.tx = 50.0f; // past the chase edge and the pickup bound, clear walk: the tank holds it as before
        CHECK(ai::StandPullTankReach(l, r) == ai::StandPullReach::Hold);
    }

    // The release's own chase hold on a chase under way follows the same entry rule, and a caster is never held by it.
    {
        ai::StandPullLeash l = Leash();
        CHECK(!ai::StandPullReleaseChaseHeld(l, true, true, true));
        l.membersSuspended = true;
        CHECK(!ai::StandPullReleaseChaseHeld(l, true, true, true));
        l.suspendedByRelease = true;
        CHECK(ai::StandPullReleaseChaseHeld(l, true, true, true));
        CHECK(!ai::StandPullReleaseChaseHeld(l, false, true, true));
        CHECK(!ai::StandPullReleaseChaseHeld(l, true, false, true));
        CHECK(!ai::StandPullReleaseChaseHeld(l, true, true, false));
    }

    // R2 H1: the tank's walk ends at the walk spacing (meleeDistance 1.5 yd), not its 5 yd melee range. A target 15.6 yd from
    // a 19 yd sleeper on the tank's line: the hit spot is 17.1 yd from the sleeper (inside 19 + 1.5), so the tank is held;
    // the old 5 yd spot (20.6 yd, clear) let the free chase walk into the range.
    {
        ai::StandPullIdlePack const sleeper{0.0f, 0.0f, 19.0f, 0.0f};
        ai::StandPullLeash l = Leash(0.0f, 31.2f, 0.0f);
        ai::StandPullReachFacts tank = Melee(0.0f, 31.2f, 0.0f, 0.0f, 15.6f, 0.0f, 1.5f);
        tank.targetHitsParty = true;
        CHECK(WalkEntersIdlePack(tank, sleeper));
        tank.idlePackWalkEnters = true;
        CHECK(ai::StandPullTankReach(l, tank) == ai::StandPullReach::Hold);
        tank.reachYd = 5.0f;
        CHECK(!WalkEntersIdlePack(tank, sleeper)); // the old 5 yd spot misses the waking range
    }

    // R2 H1: a tank target near an idle pack whose own walk is clear gets the hit-spot point move, not the free chase; already
    // at that spot (or inside its 1.5 yd walk spacing) he holds, so a running chase ends even inside melee range.
    {
        ai::StandPullLeash l = Leash();
        ai::StandPullReachFacts tank = Melee(0.0f, 0.0f, 0.0f, 0.0f, 4.0f, 0.0f, 1.5f);
        tank.targetHitsParty = true;
        tank.targetNearIdlePack = true;
        tank.idlePackWalkEnters = false;
        CHECK(ai::StandPullTankReach(l, tank, wx, wy, wz) == ai::StandPullReach::EdgeMove);
        CHECK(std::fabs(wx) < 0.01f && std::fabs(wy - 2.5f) < 0.01f && std::fabs(wz) < 0.01f);
        tank.ty = 1.0f; // already at the hit spot: hold and end the chase
        CHECK(ai::StandPullTankReach(l, tank, wx, wy, wz) == ai::StandPullReach::Hold);
        tank.ty = 4.0f;
        tank.idlePackWalkEnters = true; // the walk itself enters the pack
        CHECK(ai::StandPullTankReach(l, tank, wx, wy, wz) == ai::StandPullReach::Hold);
        tank.idlePackWalkEnters = false;
        tank.targetNearIdlePack = false;
        CHECK(ai::StandPullTankReach(l, tank, wx, wy, wz) == ai::StandPullReach::Free);
    }

    // R2 M1: a hold that comes only from the route (the target itself clear of the pack) reports the same stall as the
    // target-spot hold, at the same time (the give-up's clock spent, the tank out of reach).
    {
        ai::StandPullLeash l = Leash();
        l.giveUpMs = ai::kStandPullTankGiveUpMs;
        l.tankReleased = true;
        ai::StandPullReachFacts r = Melee(0.0f, 0.0f, 0.0f, 30.0f, 0.0f, 0.0f, 5.0f);
        r.tankFighting = true;
        r.targetNearIdlePack = false;
        r.idlePackWalkEnters = true;
        float yd = 0.0f;
        CHECK(ai::StandPullHoldStallsPull(l, r, yd));
        CHECK(std::fabs(yd - 30.0f) < 0.1f);
        l.giveUpMs = ai::kStandPullTankGiveUpMs - 1;
        CHECK(!ai::StandPullHoldStallsPull(l, r, yd));
        l.giveUpMs = ai::kStandPullTankGiveUpMs;
        r.idlePackWalkEnters = false;
        r.targetNearIdlePack = true;
        CHECK(ai::StandPullHoldStallsPull(l, r, yd));
        r.targetNearIdlePack = false;
        CHECK(!ai::StandPullHoldStallsPull(l, r, yd));
    }

    // R2 M2: the melee hit-spot point move respects the leash edge: a target 22 yd out not hitting the party gets the edge
    // point (10 yd edge, 1 yd margin: x=9) past the come time and Hold before it, never the hit spot past the edge. A defence
    // target unreachable from the edge still gets the hit-spot point move (the old Free reaches it).
    {
        ai::StandPullLeash l = Leash();
        l.fightMs = 0;
        ai::StandPullReachFacts r = Melee(0.0f, 0.0f, 0.0f, 22.0f, 0.0f, 0.0f, 5.0f);
        r.targetHitsParty = false;
        r.targetNearIdlePack = true;
        r.idlePackWalkEnters = false;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Hold);
        l.fightMs = ai::kStandPullComeMs;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::EdgeMove);
        CHECK(std::fabs(wx - (ai::kStandPullChaseYd - ai::kStandPullEdgeMarginYd)) < 0.01f && std::fabs(wy) < 0.01f);
        r.targetHitsParty = true; // the defence is unreachable from the edge: reached wherever it is (old Free)
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::EdgeMove);
        CHECK(std::fabs(wx - 17.0f) < 0.01f && std::fabs(wy) < 0.01f);
    }
    // fu/held-melee-1224: the height gap across which the core lets a non-flying pack wake. A route on another floor
    // (13.9 yd below the pack, floorYd 7.5) is not held; with floorYd 0 the same route is held as before.
    {
        ai::StandPullIdlePack const below = Pack(256.015f, 136.885f, 95.922f);
        ai::StandPullIdlePack const flat = Pack(256.015f, 136.885f, 95.922f, 15.5f, 0.0f);
        std::vector<ai::StandPullWalkPoint> const step79 = {{262.0f, 128.0f, 110.0f}, {259.1f, 138.4f, 109.8f}};
        CHECK(!RouteEnters(step79, below));
        CHECK(RouteEnters(step79, flat));
        std::vector<ai::StandPullWalkPoint> const step66 = {{250.0f, 145.0f, 109.7f}, {260.1f, 132.2f, 109.9f}};
        CHECK(!RouteEnters(step66, below));
        CHECK(RouteEnters(step66, flat));
        std::vector<ai::StandPullWalkPoint> const healer = {{255.0f, 143.0f, 109.7f}, {261.0f, 119.0f, 110.0f}};
        CHECK(!RouteEnters(healer, below, 0.0f));
        CHECK(RouteEnters(healer, flat, 0.0f));
        ai::StandPullIdlePack const lower = Pack(124.162f, 5.816f, 75.481f);
        ai::StandPullIdlePack const lowerFlat = Pack(124.162f, 5.816f, 75.481f, 15.5f, 0.0f);
        std::vector<ai::StandPullWalkPoint> const step343 = {{120.0f, 3.0f, 85.3f}, {147.0f, 1.0f, 89.0f}};
        CHECK(!RouteEnters(step343, lower, 0.0f));
        CHECK(RouteEnters(step343, lowerFlat, 0.0f));
        // The same pack on the route's own floor (109.9) still holds it.
        ai::StandPullIdlePack const sameFloor = Pack(256.015f, 136.885f, 109.9f);
        CHECK(RouteEnters(step79, sameFloor));
    }

    // A descending route: only the part of each leg inside the height gap counts.
    {
        ai::StandPullIdlePack const pack = Pack(25.0f, 0.0f, 96.0f);
        std::vector<ai::StandPullWalkPoint> const stairs = {
            {0.0f, 0.0f, 110.0f}, {10.0f, 0.0f, 103.0f}, {20.0f, 0.0f, 96.0f}};
        CHECK(RouteEnters(stairs, pack));
        // Starting straight above the pack (14 yd up) does not get the walk-out allowance: the route ends on its floor
        // 14.5 yd away and is held.
        std::vector<ai::StandPullWalkPoint> const drop = {{0.0f, 0.0f, 14.0f}, {14.5f, 0.0f, 0.0f}};
        ai::StandPullIdlePack const origin = Pack(0.0f, 0.0f, 0.0f);
        CHECK(RouteEnters(drop, origin, 0.0f));
    }

    // The height rule is on by default for a bot-led five-man run only: a player's group and a raid keep the plain
    // distance, as with the key off.
    CHECK(ai::StandPullIdlePackFloorAllowed(true, true, false));
    CHECK(!ai::StandPullIdlePackFloorAllowed(true, false, false)); // a player-led run, or no run at all
    CHECK(!ai::StandPullIdlePackFloorAllowed(true, true, true));   // a raid
    CHECK(!ai::StandPullIdlePackFloorAllowed(false, true, false));

    // The target-spot read skips a pack beyond the height gap.
    {
        ai::StandPullIdlePack const below = Pack(256.015f, 136.885f, 95.922f);
        ai::StandPullIdlePack const flat = Pack(256.015f, 136.885f, 95.922f, 15.5f, 0.0f);
        CHECK(!ai::StandPullTargetNearIdlePack(258.7f, 139.9f, 109.8f, &below, 1, 5.0f));
        CHECK(ai::StandPullTargetNearIdlePack(258.7f, 139.9f, 109.8f, &flat, 1, 5.0f));
    }
    // Scholomance 12-25: the Illusionary Tutor's Spectral Projections (11263) stand with no victim and out of combat beside the
    // Tutor who fights the party. A unit whose fighting summoner or creator made it is no sleeping pack.
    {
        Maker tutor{true, true, true};
        Maker warlock{true, false, false};   // a sleeping caster: his imp stands beside him
        Maker elsewhere{true, true, false};  // in combat, but not with this party
        Maker dead{false, true, true};       // a dead summoner leaves what it made to its own state
        CHECK(SummonInFight(&tutor, nullptr));       // the projection of a fighting caster
        CHECK(SummonInFight(nullptr, &tutor));       // the creator alone
        CHECK(!SummonInFight(&warlock, &warlock));   // the pet of a sleeping caster
        CHECK(!SummonInFight(nullptr, nullptr));     // a script's group with no summoner, or one that is gone
        CHECK(!SummonInFight(&elsewhere, nullptr));  // a summoner in another fight
        CHECK(!SummonInFight(&dead, &dead));         // summoner dead
        // Only what stands within 40 yd of its fighting maker: farther away it is still a sleeping pack.
        Maker near{true, true, true, 39.0f};
        Maker far{true, true, true, 41.0f};
        CHECK(SummonInFight(&near, nullptr));
        CHECK(!SummonInFight(&far, &far));
    }
    return 0;
}
