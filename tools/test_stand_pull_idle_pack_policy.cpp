// The idle-pack hold under a stand pull's leash: a melee damage dealer goes to the party's fight inside the leash; the
// hold for a target past the leash is wanted only while the pack has not reached the tank and for a bounded time.
// Pure; ai/playerbot/policy/combat/StandPullLeashPolicy.h.
#include "../ai/playerbot/policy/combat/StandPullLeashPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

static ai::StandPullLeash Leash()
{
    ai::StandPullLeash l;
    l.on = true; // the fight point at the origin
    l.fightMs = 120000;
    return l;
}

static ai::StandPullReachFacts Melee(float bx, float by, float tx, float ty)
{
    ai::StandPullReachFacts r;
    r.melee = true;
    r.tankFighting = true;
    r.reachYd = 5.0f;
    r.bx = bx;
    r.by = by;
    r.tx = tx;
    r.ty = ty;
    return r;
}

int main()
{
    float wx = 0.0f, wy = 0.0f, wz = 0.0f;

    // x1 Scholomance: the rogue 11 yd from the fight point, its target (the tank's target) 7.6 yd from it inside the
    // chase edge, an unseen pack in its waking range. The fight is inside the leash: the melee dealer goes to it.
    {
        ai::StandPullLeash l = Leash();
        ai::StandPullReachFacts r = Melee(0.0f, 11.1f, 7.1f, 2.8f);
        r.tanksTarget = true;
        r.targetHitsParty = true;
        r.targetNearIdlePack = true;
        r.reachYd = 4.5f;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Free);
        // A target at the chase edge itself still counts as inside.
        r.tx = 10.0f;
        r.ty = 0.0f;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Free);
    }

    // A target past the leash near an unseen pack is held: the pack must come round the corner to the tank first.
    {
        ai::StandPullLeash l = Leash();
        ai::StandPullReachFacts r = Melee(0.0f, 0.0f, 22.0f, 0.0f);
        r.targetHitsParty = true;
        r.targetNearIdlePack = true;
        r.targetNearIdlePackMs = 0;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Hold);
        // ... and after the bounded time the melee member goes to its edge (the hold cannot hold the fight for good).
        r.targetNearIdlePackMs = ai::kStandPullIdlePackHoldMs;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) != ai::StandPullReach::Hold);
        // ... or as soon as the enemy stands at the tank.
        r.targetNearIdlePackMs = 0;
        r.targetAtTank = true;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) != ai::StandPullReach::Hold);
    }

    // A melee member's target inside the leash that is not the party's fight is still held near an unseen pack.
    {
        ai::StandPullLeash l = Leash();
        ai::StandPullReachFacts r = Melee(0.0f, 0.0f, 4.0f, 0.0f);
        r.targetNearIdlePack = true;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Hold);
    }

    // A release suspension keeps the melee member with the tank even inside the chase edge (the pack would wake).
    {
        ai::StandPullLeash l = Leash();
        l.membersSuspended = true;
        l.suspendedByRelease = true;
        ai::StandPullReachFacts r = Melee(0.0f, 0.0f, 9.0f, 0.0f);
        r.targetHitsParty = true;
        r.targetNearIdlePack = true;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Hold);
        r.targetNearIdlePackMs = ai::kStandPullIdlePackHoldMs;
        CHECK(ai::StandPullLeashReach(l, r, wx, wy, wz) == ai::StandPullReach::Free);
    }

    // The tank: a target by an unseen pack inside the chase edge is held (the chase edge is no safe approach alone),
    // until the enemy stands at the tank or the bounded hold runs out.
    {
        ai::StandPullLeash l = Leash();
        ai::StandPullReachFacts r;
        r.melee = true;
        r.tankFighting = true;
        r.reachYd = 5.0f;
        r.tx = 9.0f; // 9 yd from the fight point, inside the 10 yd chase edge
        r.targetNearIdlePack = true;
        CHECK(ai::StandPullTankReach(l, r) == ai::StandPullReach::Hold);
        r.targetNearIdlePackMs = ai::kStandPullIdlePackHoldMs;
        CHECK(ai::StandPullTankReach(l, r) == ai::StandPullReach::Free);
        r.targetNearIdlePackMs = 0;
        r.targetAtTank = true;
        CHECK(ai::StandPullTankReach(l, r) == ai::StandPullReach::Free);
        r.targetAtTank = false;
        r.tx = 30.0f; // past the chase edge: the tank holds it as before
        r.targetNearIdlePackMs = ai::kStandPullIdlePackHoldMs;
        CHECK(ai::StandPullTankReach(l, r) == ai::StandPullReach::Hold);
    }
    return 0;
}
