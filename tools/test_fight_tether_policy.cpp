#include "../ai/playerbot/policy/combat/FightTetherPolicy.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

namespace
{
// The tank at the origin, the tether on at the default bound.
FightTether TankTether()
{
    FightTether t;
    t.on = true;
    FightTetherAnchor(t, false, 0, 0, 0, true, 0, 0, 0);
    return t;
}

FightTetherMember At(FightTetherRole role, float x, float y = 0.0f, float z = 0.0f)
{
    FightTetherMember m;
    m.role = role;
    m.x = x; m.y = y; m.z = z;
    return m;
}

float Dist(float ax, float ay, float az, float bx, float by, float bz) { return FightTetherDist(ax, ay, az, bx, by, bz); }

bool SameTether(FightTether const& a, FightTether const& b)
{
    return a.on == b.on && a.limitYd == b.limitYd && a.ax == b.ax && a.ay == b.ay && a.az == b.az &&
        a.anchorIsStand == b.anchorIsStand && a.healerToAnchor == b.healerToAnchor && a.tankAlive == b.tankAlive &&
        a.tx == b.tx && a.ty == b.ty && a.tz == b.tz && a.idleGuard == b.idleGuard &&
        a.holdAfterChecks == b.holdAfterChecks && a.postClear == b.postClear && a.sideRoomReturn == b.sideRoomReturn;
}
}

int main()
{
    std::cout << "Starting TortoiseBots fight tether tests...\n";

    // #1049 mara-18 step 285: the mage stood 55 yd from the stand (the tank 28 yd out). It comes back, to a point inside the bound.
    {
        FightTether t = TankTether();
        FightTetherMember mage = At(FightTetherRole::Ranged, 55.0f);
        float wx = 0, wy = 0, wz = 0;
        CHECK(FightTetherOutside(t, mage));
        CHECK(FightTetherWalkBack(t, mage, wx, wy, wz));
        float const d = Dist(wx, wy, wz, 0, 0, 0);
        CHECK(d <= kFightTetherYd - kFightTetherEdgeMarginYd + 0.01f && d > 10.0f); // inside the bound, still on the way, not on the tank
        CHECK(wx > 0.0f); // on its own line to the tank
        // Every time it leaves the bound again (not "twice"): the policy has no counter.
        for (int i = 0; i < 20; ++i)
            CHECK(FightTetherWalkBack(t, At(FightTetherRole::Ranged, 31.0f + i), wx, wy, wz));
        // Inside the bound: left alone, at the edge too.
        CHECK(!FightTetherOutside(t, At(FightTetherRole::Ranged, 30.0f)));
        CHECK(!FightTetherWalkBack(t, At(FightTetherRole::Ranged, 29.0f), wx, wy, wz));
    }

    // The hunter's kite: a landing spot beyond 30 yd is refused, one inside it is allowed (marap-first: a hunter kited 70-110 yd off).
    {
        FightTether t = TankTether();
        FightTetherMember hunter = At(FightTetherRole::Ranged, 20.0f);
        CHECK(!FightTetherPointAllowed(t, hunter, 45.0f, 0, 0));
        CHECK(!FightTetherPointAllowed(t, hunter, 31.0f, 0, 0));
        CHECK(FightTetherPointAllowed(t, hunter, 28.0f, 0, 0));
        CHECK(FightTetherPointAllowed(t, hunter, 0, -25.0f, 0));
        // 3D: a landing on another floor 20 yd above counts.
        CHECK(!FightTetherPointAllowed(t, hunter, 25.0f, 0, 20.0f));
        // A hunter already out of the bound is walked back; its kite finds no landing.
        float wx = 0, wy = 0, wz = 0;
        CHECK(FightTetherWalkBack(t, At(FightTetherRole::Ranged, 70.0f), wx, wy, wz));
        // Melee never kite: a melee member's landing is free unless it runs after a runner.
        CHECK(FightTetherPointAllowed(t, At(FightTetherRole::Melee, 5.0f), 60.0f, 0, 0));
    }

    // The healer: out of heal range of the tank, or out of its sight, moves in; in range and in sight stays.
    {
        FightTether t = TankTether();
        FightTetherMember healer = At(FightTetherRole::Healer, 25.0f);
        healer.healRangeYd = 20.0f; // a shorter heal reach than the 30 yd bound
        float wx = 0, wy = 0, wz = 0;
        CHECK(FightTetherOutside(t, healer));
        CHECK(FightTetherWalkBack(t, healer, wx, wy, wz));
        CHECK(Dist(wx, wy, wz, 0, 0, 0) <= 20.0f - kFightTetherHealMarginYd - kFightTetherEdgeMarginYd + 0.01f);
        healer.x = 15.0f;
        CHECK(!FightTetherOutside(t, healer));
        // In range but behind a wall: out of the tether, walked toward the tank.
        healer.seesTank = false;
        CHECK(FightTetherOutside(t, healer));
        CHECK(FightTetherWalkBack(t, healer, wx, wy, wz));
        // A healer with the usual 40 yd heal range is bound by the 30 yd tether.
        FightTetherMember far = At(FightTetherRole::Healer, 33.0f);
        far.healRangeYd = 40.0f;
        CHECK(FightTetherOutside(t, far));
        // A dead tank: no heal reach to keep, the anchor bound alone.
        FightTether dead = t;
        FightTetherAnchor(dead, false, 0, 0, 0, false, 0, 0, 0);
        FightTetherMember near = At(FightTetherRole::Healer, 25.0f);
        near.healRangeYd = 20.0f;
        near.seesTank = false;
        CHECK(!FightTetherOutside(dead, near));
        // A landing spot for a healer is inside its heal range of the tank.
        CHECK(!FightTetherPointAllowed(t, healer, 25.0f, 0, 0));
        CHECK(FightTetherPointAllowed(t, healer, 15.0f, 0, 0));
    }

    // Melee: unaffected, unless the unit they chase runs from the fight; then the chase stops at the bound.
    {
        FightTether t = TankTether();
        FightTetherMember melee = At(FightTetherRole::Melee, 45.0f);
        float wx = 0, wy = 0, wz = 0;
        CHECK(!FightTetherApplies(t, melee));
        CHECK(!FightTetherOutside(t, melee));
        CHECK(!FightTetherWalkBack(t, melee, wx, wy, wz));
        CHECK(FightTetherMayReach(t, melee, 60.0f, 0, 0, 5.0f)); // not a runner: free
        melee.targetFleeing = true;
        CHECK(FightTetherApplies(t, melee));
        CHECK(FightTetherOutside(t, melee));
        CHECK(FightTetherWalkBack(t, melee, wx, wy, wz));
        // The runner at 40 yd, the member at the bound's edge: its reach from inside the bound (27 + 5 yd) cannot get there.
        melee.x = 29.0f;
        CHECK(!FightTetherMayReach(t, melee, 40.0f, 0, 0, 5.0f));
        CHECK(FightTetherMayReach(t, melee, 31.0f, 0, 0, 5.0f));
        // Melee inside the bound on a runner: left alone until the runner draws it past.
        CHECK(!FightTetherOutside(t, melee));
    }

    // A unit the member would have to leave the bound for is no pick (new targets beyond the bound). The approach stops reach - 3.5 yd
    // short of the unit, so its walk's envelope is the bound + reach - 3.5; the pick's edge, bound - 3 + reach, sits 0.5 yd looser
    // than the walk and so never refuses a unit the walk can reach. A unit 1.5 yd inside the old edge (bound + reach) is no pick any
    // more (it was one: the walk refused it and the unit was held 8 s for nothing), one 4 yd inside still is.
    {
        FightTether t = TankTether();
        FightTetherMember mage = At(FightTetherRole::Ranged, 10.0f);
        CHECK(FightTetherMayReach(t, mage, 56.0f, 0, 0, 30.0f));   // the bound 30 - 3 + the 30 yd reach: still picked
        CHECK(!FightTetherMayReach(t, mage, 58.5f, 0, 0, 30.0f));  // the old edge (60) less 1.5: picked before, no pick now
        CHECK(FightTetherMayReach(t, mage, 52.0f, 0, 0, 26.0f));   // a 26 yd spell: 27 + 26 reaches an enemy 52 yd out
        CHECK(!FightTetherMayReach(t, mage, 53.5f, 0, 0, 26.0f));  // past it: no pick, no reach
        CHECK(!FightTetherMayReach(t, mage, 70.0f, 0, 0, 30.0f));
        // A healer's pick is the same envelope (its bound is the tether, its heal range only bounds its recovery walk).
        FightTetherMember healer = At(FightTetherRole::Healer, 10.0f);
        healer.healRangeYd = 20.0f;
        CHECK(FightTetherMayReach(t, healer, 46.0f, 0, 0, 20.0f));
        CHECK(!FightTetherMayReach(t, healer, 47.5f, 0, 0, 20.0f));
        // A melee member keeps the bound itself (its walk is the chase's): the runner at 34.5 yd is still chased.
        FightTetherMember melee = At(FightTetherRole::Melee, 10.0f);
        melee.targetFleeing = true;
        CHECK(FightTetherMayReach(t, melee, 34.5f, 0, 0, 5.0f));
        CHECK(!FightTetherMayReach(t, melee, 35.5f, 0, 0, 5.0f));
    }

    // A stand pull with the tank fetching the pack far out: the healer next to the tank is inside, though far from the stand (live healing first).
    {
        FightTether t;
        t.on = true;
        FightTetherAnchor(t, true, 0, 0, 0, true, 60, 0, 0); // leash armed (the stand), the tank 60 yd out
        FightTetherMember healer = At(FightTetherRole::Healer, 50.0f);
        healer.healRangeYd = 40.0f;
        CHECK(!FightTetherOutside(t, healer));                      // 10 yd from the tank, 50 from the stand
        CHECK(FightTetherPointAllowed(t, healer, 55.0f, 0, 0));
        healer.x = 5.0f;                                            // at the stand, 55 yd from the tank: out of heal reach
        CHECK(FightTetherOutside(t, healer));
        FightTetherMember mage = At(FightTetherRole::Ranged, 50.0f); // a ranged member still keeps to the stand
        CHECK(FightTetherOutside(t, mage));
    }

    // kPlanFlagStandPullFightBack: tank alive on R, anchor S2b, healer out of the tank's sight. With healerToAnchor the healer is
    // held to the fight point S2b as any ranged member (the anchor and the bound), never to the tank on R. Without it, as before:
    // the walk back heads to the tank on R. Inside S2b's bound the healer gets no walk even out of the tank's sight.
    {
        FightTether t;
        t.on = true;
        FightTetherAnchor(t, true, 393.3f, 324.0f, 8.17f, true, 393.6f, 315.5f, 11.2f);
        FightTetherMember healer;
        healer.role = FightTetherRole::Healer;
        healer.x = 396.0f; healer.y = 316.0f; healer.z = 11.2f;
        healer.seesTank = false;
        float rx = 0, ry = 0, rz = 0, wx = 0, wy = 0, wz = 0;
        CHECK(!t.healerToAnchor);
        CHECK(FightTetherOutside(t, healer));
        FightTetherReference(t, healer, rx, ry, rz);
        CHECK(rx == 393.6f && ry == 315.5f && rz == 11.2f);
        CHECK(FightTetherWalkBack(t, healer, wx, wy, wz));
        CHECK(wx == 393.6f && wy == 315.5f && wz == 11.2f);
        t.healerToAnchor = true;
        CHECK(!FightTetherOutside(t, healer));
        CHECK(!FightTetherWalkBack(t, healer, wx, wy, wz));
        FightTetherReference(t, healer, rx, ry, rz);
        CHECK(rx == 393.3f && ry == 324.0f && rz == 8.17f);
        // A landing spot for the healer is inside the anchor's bound, not its heal range of the tank.
        CHECK(FightTetherPointAllowed(t, healer, 393.3f, 324.0f + 29.0f, 8.17f));
        CHECK(!FightTetherPointAllowed(t, healer, 393.3f, 324.0f + 31.0f, 8.17f));
        // Past S2b's bound the walk back heads to S2b (the reference), never to the tank on R.
        healer.x = 393.3f; healer.y = 324.0f + 35.0f; healer.z = 8.17f;
        CHECK(FightTetherOutside(t, healer));
        CHECK(FightTetherWalkBack(t, healer, wx, wy, wz));
        float const edge = kFightTetherYd - kFightTetherEdgeMarginYd;
        float const toS2b = Dist(wx, wy, wz, 393.3f, 324.0f, 8.17f);
        CHECK(toS2b > edge - 0.01f && toS2b < edge + 0.01f);
        CHECK(wx > 393.29f && wx < 393.31f && wy > 324.0f && wy < 359.0f);
        CHECK(wz == 8.17f);
        CHECK(!(wx == 393.6f && wy == 315.5f && wz == 11.2f));
        // A hazard shortening the walk checks the anchor's bound, not the healer's heal range.
        FightTether h;
        h.on = true;
        FightTetherAnchor(h, true, 0.0f, 0.0f, 0.0f, true, 50.0f, 0.0f, 0.0f);
        h.healerToAnchor = true;
        FightTetherMember hurt = At(FightTetherRole::Healer, 38.0f);
        hurt.healRangeYd = 10.0f;
        hurt.seesTank = false;
        CHECK(FightTetherWalkBack(h, hurt, wx, wy, wz));
        float ox = 0, oy = 0, oz = 0;
        CHECK(FightTetherHazardShortPoint(h, hurt, wx, wy, wz, 25.0f, 0.0f, 0.0f, 4.0f, ox, oy, oz));
        CHECK(ox > 29.99f && ox < 30.01f);
    }

    // The tank's hold on a fight-back stand's fight point released (emergency or routine): healerToAnchor is off, so the healer is
    // held to its heal reach and sight of the freed tank that roams far off, never pinned 30 yd to the fight point.
    {
        FightTether t;
        t.on = true;
        FightTetherAnchor(t, true, 0.0f, 0.0f, 0.0f, true, 45.0f, 0.0f, 0.0f); // anchor the fight point, tank 45 yd off
        FightTetherMember healer = At(FightTetherRole::Healer, 0.0f);
        float rx = 0, ry = 0, rz = 0, wx = 0, wy = 0, wz = 0;
        // The old bug's flag (still anchored) would leave the healer at the fight point, 45 yd from the tank.
        t.healerToAnchor = true;
        CHECK(!FightTetherOutside(t, healer));
        t.healerToAnchor = false;
        CHECK(FightTetherOutside(t, healer));
        FightTetherReference(t, healer, rx, ry, rz);
        CHECK(rx == 45.0f && ry == 0.0f && rz == 0.0f);
        CHECK(FightTetherWalkBack(t, healer, wx, wy, wz));
        CHECK(wx > 0.0f && wx < 45.0f && Dist(wx, wy, wz, 45.0f, 0.0f, 0.0f) < 30.0f);
    }

    // A tank thrown off the stand out of the healer's sight (no longer on the stand's side): healerToAnchor is off and the healer
    // walks for sight of the living tank, even while it stands inside the fight point's bound.
    {
        FightTether t;
        t.on = true;
        FightTetherAnchor(t, true, 0.0f, 0.0f, 0.0f, true, 20.0f, 0.0f, 0.0f);
        FightTetherMember healer = At(FightTetherRole::Healer, 5.0f);
        healer.seesTank = false;
        float wx = 0, wy = 0, wz = 0;
        t.healerToAnchor = true; // the old flag: inside the anchor's bound, no walk for sight
        CHECK(!FightTetherOutside(t, healer));
        CHECK(!FightTetherWalkBack(t, healer, wx, wy, wz));
        t.healerToAnchor = false;
        CHECK(FightTetherOutside(t, healer));
        CHECK(FightTetherWalkBack(t, healer, wx, wy, wz));
        CHECK(wx > 5.0f && wx < 20.0f && Dist(wx, wy, wz, 20.0f, 0.0f, 0.0f) > kFightTetherStopShortYd - 0.01f &&
            Dist(wx, wy, wz, 20.0f, 0.0f, 0.0f) < kFightTetherStopShortYd + 0.01f);
    }

    // A walk back that made no headway goes straight to the reference's own spot (a healer behind a wall or on another floor), at its height.
    {
        FightTether t = TankTether();
        t.tz = 0.0f; t.az = 0.0f;
        float wx = 0, wy = 0, wz = 0;
        FightTetherMember mage = At(FightTetherRole::Ranged, 50.0f, 0.0f, 30.0f); // 30 yd above: another floor
        CHECK(FightTetherWalkBack(t, mage, wx, wy, wz));
        CHECK(wz == 0.0f && wx > 0.0f && wx < 50.0f);               // the point stands on the tank's floor, not in the air between
        CHECK(FightTetherWalkBack(t, mage, wx, wy, wz, true));
        CHECK(wz == 0.0f && wx > 0.0f); CHECK(Dist(wx, wy, wz, 0, 0, 0) > 3.0f && Dist(wx, wy, wz, 0, 0, 0) < 5.01f); // 5 yd from the tank, not on its feet (3D: the member is on another floor; z is the tank's)
        FightTetherMember healer = At(FightTetherRole::Healer, 15.0f);
        healer.seesTank = false;
        CHECK(FightTetherWalkBack(t, healer, wx, wy, wz));       // out of sight only: toward the tank, ending 5 yd short of it
        CHECK(Dist(wx, wy, wz, 0, 0, 0) > kFightTetherStopShortYd - 0.01f && Dist(wx, wy, wz, 0, 0, 0) < kFightTetherStopShortYd + 0.01f);
        healer.x = 4.0f;                                         // within 5 yd but still blocked by a wall: the tank's own spot
        CHECK(FightTetherWalkBack(t, healer, wx, wy, wz) && wx == 0.0f && wy == 0.0f);
        CHECK(!FightTetherWalkBack(t, At(FightTetherRole::Ranged, 4.0f), wx, wy, wz)); // a ranged member that close is inside the bound: no walk
    }

    // The healer's walk heads for the living tank, not the anchor: its reference is the tank, so a walk toward a moving tank is headway.
    {
        FightTether t;
        t.on = true;
        FightTetherAnchor(t, true, 0, 0, 0, true, 60, 0, 0);     // the stand armed at the origin, the tank fetching the pack 60 yd out
        FightTetherMember healer = At(FightTetherRole::Healer, 10.0f);
        healer.healRangeYd = 40.0f;                              // 50 yd from the tank: out of heal reach
        float rx = 0, ry = 0, rz = 0, wx = 0, wy = 0, wz = 0;
        FightTetherReference(t, healer, rx, ry, rz);
        CHECK(rx == 60.0f);
        CHECK(FightTetherWalkBack(t, healer, wx, wy, wz));
        CHECK(Dist(wx, wy, wz, 60, 0, 0) < Dist(healer.x, healer.y, healer.z, 60, 0, 0) - kFightTetherHeadwayYd); // toward the tank: closer to the reference...
        CHECK(Dist(wx, wy, wz, 0, 0, 0) > Dist(healer.x, healer.y, healer.z, 0, 0, 0));                           // ...though farther from the stand
        FightTetherMember mage = At(FightTetherRole::Ranged, 40.0f);
        FightTetherReference(t, mage, rx, ry, rz);
        CHECK(rx == 0.0f); // a ranged member's reference is the anchor
    }

    // A cast under way is left to finish within kFightTetherCastOverYd of the bound, never beyond it (the mage stood 55 yd out for 90 s).
    {
        FightTether t = TankTether();
        float wx = 0, wy = 0, wz = 0;
        FightTetherMember caster = At(FightTetherRole::Ranged, 34.0f);
        caster.casting = true;
        CHECK(FightTetherOutside(t, caster));
        CHECK(!FightTetherWalkBack(t, caster, wx, wy, wz));
        caster.x = 55.0f;
        CHECK(FightTetherWalkBack(t, caster, wx, wy, wz));
    }

    // The anchor: the stand while the stand-pull leash is armed (the tank may fetch the pack from far out); the tank once the leash is
    // gone; the spot where it fell when it is dead and there is no stand.
    {
        FightTether t;
        t.on = true;
        FightTetherAnchor(t, true, 100, 0, 0, true, 105, 0, 0);
        CHECK(t.anchorIsStand && t.ax == 100.0f && t.tankAlive);
        FightTetherAnchor(t, true, 100, 0, 0, true, 150, 0, 0); // the tank fetching the pack 50 yd out: the stand still
        CHECK(t.anchorIsStand && t.ax == 100.0f && t.tx == 150.0f);
        FightTetherAnchor(t, false, 100, 0, 0, true, 105, 0, 0); // no leash: the tank
        CHECK(!t.anchorIsStand && t.ax == 105.0f);
        FightTetherAnchor(t, true, 100, 0, 0, false, 140, 0, 0); // the tank dead, the leash armed: the stand
        CHECK(t.anchorIsStand && t.ax == 100.0f && !t.tankAlive);
        FightTetherAnchor(t, false, 100, 0, 0, false, 140, 0, 0); // dead, no stand: where it fell
        CHECK(!t.anchorIsStand && t.ax == 140.0f);
        // The released leash is no stand: the caller passes leashOn false for it (TbRun.cpp FightTetherOfMember), so the tank is the anchor.
        // The mara-18 geometry once the leash is gone: the tank 28 yd off the stand on the ramp, the mage 55 yd out: outside the tank's bound.
        FightTetherAnchor(t, false, 772.8f, -170.7f, -56.7f, true, 784.3f, -195.4f, -70.0f);
        CHECK(!t.anchorIsStand);
        FightTetherMember mage = At(FightTetherRole::Ranged, 775.0f, -226.0f, -60.0f);
        CHECK(FightTetherOutside(t, mage));
        // While the leash is armed a member at the stand is inside, whatever the tank does; one 55 yd out is not.
        FightTetherAnchor(t, true, 772.8f, -170.7f, -56.7f, true, 784.3f, -195.4f, -70.0f);
        CHECK(!FightTetherOutside(t, At(FightTetherRole::Ranged, 775.0f, -171.0f, -56.7f)));
        CHECK(FightTetherOutside(t, mage));
    }

    // A hazard that covers only the walk's end shortens the walk to its edge on the member's side instead of skipping it (a fire on
    // the tank's spot held a far healer from healing). A hazard at the member's own feet stays no walk.
    {
        FightTether t = TankTether();
        FightTetherMember healer = At(FightTetherRole::Healer, 38.0f);
        healer.healRangeYd = 40.0f;
        float wx = 0, wy = 0, wz = 0;
        CHECK(FightTetherWalkBack(t, healer, wx, wy, wz, true));      // a walk that made no headway heads for the tank's own spot
        CHECK(wx > kFightTetherStopShortYd - 0.01f && wx < kFightTetherStopShortYd + 0.01f);
        float ox = 0, oy = 0, oz = 0;
        CHECK(FightTetherHazardShortPoint(t, healer, wx, wy, wz, 0, 0, 0, 8.0f, ox, oy, oz));   // fire r=8 on the tank: shortened
        CHECK(Dist(ox, oy, oz, 0, 0, 0) > 8.99f && Dist(ox, oy, oz, 0, 0, 0) < 9.01f);          // hr + 1 yd off its centre
        CHECK(ox > wx);                                            // on the member's side of the walk, not inside the fire
        CHECK(FightTetherPointAllowed(t, healer, ox, oy, oz));     // still inside the healer's heal range of the tank
        // A healer whose heal range does not reach the shortened point: no walk.
        healer.healRangeYd = 10.0f;
        CHECK(!FightTetherHazardShortPoint(t, healer, wx, wy, wz, 0, 0, 0, 8.0f, ox, oy, oz));
        healer.healRangeYd = 40.0f;
        // A hazard the member stands in: no point on its side of it (the walk is not made).
        CHECK(!FightTetherHazardShortPoint(t, healer, wx, wy, wz, 38.0f, 0, 0, 8.0f, ox, oy, oz));
        // A hazard so large that no point lies on the way: no walk.
        CHECK(!FightTetherHazardShortPoint(t, healer, wx, wy, wz, 0, 0, 0, 40.0f, ox, oy, oz));
        // A ranged member: the shortened point must stay inside the bound, so a hazard leaving only points beyond it is no walk.
        FightTetherMember mage = At(FightTetherRole::Ranged, 40.0f);
        CHECK(FightTetherWalkBack(t, mage, wx, wy, wz, true));
        CHECK(FightTetherHazardShortPoint(t, mage, wx, wy, wz, 0, 0, 0, 8.0f, ox, oy, oz));
        CHECK(FightTetherPointAllowed(t, mage, ox, oy, oz));
        float w2x = 0, w2y = 0, w2z = 0;
        CHECK(FightTetherWalkBack(t, mage, w2x, w2y, w2z));
        CHECK(Dist(w2x, w2y, w2z, 0, 0, 0) > 26.0f && Dist(w2x, w2y, w2z, 0, 0, 0) < 27.01f);
        CHECK(!FightTetherHazardShortPoint(t, mage, w2x, w2y, w2z, 27.0f, 0, 0, 4.0f, ox, oy, oz));  // 31 yd out: outside the bound
        // A hazard can sit on the way to a shortened point without covering it: the segment test is what refuses that walk.
        CHECK(FightTetherSegmentDistance(38, 0, 0, 30, 0, 0, 34, 0, 0) < 0.01f);      // on the way
        CHECK(FightTetherSegmentDistance(38, 0, 0, 30, 0, 0, 34, 5, 0) > 4.99f &&   // 5 yd off it
            FightTetherSegmentDistance(38, 0, 0, 30, 0, 0, 34, 5, 0) < 5.01f);
        CHECK(FightTetherSegmentDistance(38, 0, 0, 30, 0, 0, 40, 0, 0) > 1.99f);     // behind the member: its own spot
        CHECK(FightTetherSegmentDistance(30, 0, 0, 30, 0, 0, 35, 0, 0) > 4.99f);     // a walk that goes nowhere
    }

    // Off and unarmed: nothing is tethered (the key 0, the run not in a fight).
    {
        FightTether t = TankTether();
        float wx = 0, wy = 0, wz = 0;
        t.limitYd = 0.0f;
        CHECK(!FightTetherOutside(t, At(FightTetherRole::Ranged, 90.0f)));
        CHECK(!FightTetherWalkBack(t, At(FightTetherRole::Ranged, 90.0f), wx, wy, wz));
        CHECK(FightTetherPointAllowed(t, At(FightTetherRole::Ranged, 1.0f), 200.0f, 0, 0));
        CHECK(FightTetherMayReach(t, At(FightTetherRole::Ranged, 1.0f), 200.0f, 0, 0, 5.0f));
        t.limitYd = kFightTetherYd;
        t.on = false;
        CHECK(!FightTetherOutside(t, At(FightTetherRole::Ranged, 90.0f)));
    }

    // The walk-back's throttle: no count, one walk per member per kFightTetherWalkBackMs, and a walk that keeps bringing the
    // member closer never backs off, however many are made.
    {
        FightTetherWalkState s;
        CHECK(FightTetherSuperviseGate(s, true, 1000) == FightTetherGate::Go);
        CHECK(FightTetherNoteWalkHeadway(s, 30.0f, 1000));
        CHECK(FightTetherSuperviseGate(s, true, 2999) == FightTetherGate::Throttled);
        CHECK(FightTetherSuperviseGate(s, true, 3000) == FightTetherGate::Go);
        float dist = 30.0f;
        for (int i = 0; i < 20; ++i)
        {
            std::uint32_t const now = 3000 + 2000 * (i + 1);
            dist -= 3.0f; // 3 yd closer each walk: headway every time
            CHECK(FightTetherSuperviseGate(s, true, now) == FightTetherGate::Go);
            CHECK(FightTetherNoteWalkHeadway(s, dist, now));
            CHECK(!s.backoffOn);
            CHECK(s.noHeadway == 0);
        }
    }

    // A walk back that makes no headway: after kFightTetherDirectAfterWalks of them the walk heads for the reference's own spot;
    // kFightTetherNoHeadwayWalks of them give the member to its own movement a while. Back inside, the count starts over.
    {
        FightTetherWalkState s;
        CHECK(FightTetherNoteWalkHeadway(s, 40.0f, 0)); // the first walk: the baseline distance
        for (std::uint32_t i = 1; i <= 3; ++i)
            CHECK(FightTetherNoteWalkHeadway(s, 40.0f, 2000 * i));
        CHECK(s.noHeadway == kFightTetherDirectAfterWalks);
        CHECK(FightTetherWalkDirect(s));
        CHECK(FightTetherNoteWalkHeadway(s, 40.0f, 8000));
        CHECK(FightTetherNoteWalkHeadway(s, 40.0f, 10000));
        CHECK(!FightTetherNoteWalkHeadway(s, 40.0f, 12000)); // the 6th walk without headway: the backoff starts
        CHECK(s.backoffOn && s.noHeadway == 0 && s.lastDist == 0.0f);
        CHECK(FightTetherSuperviseGate(s, true, 12000 + kFightTetherBackoffMs - 1) == FightTetherGate::BackedOff);
        CHECK(FightTetherSuperviseGate(s, true, 12000 + kFightTetherBackoffMs) == FightTetherGate::Go);
        CHECK(!s.backoffOn);
        // Back inside the bound: the headway count starts over.
        s.noHeadway = 4;
        s.lastDist = 12.0f;
        CHECK(FightTetherSuperviseGate(s, false, 40000) == FightTetherGate::Inside);
        CHECK(s.noHeadway == 0 && s.lastDist == 0.0f);
    }

    // A vetoed walk (the ring, the mine ring, a hazard at the point: the glue counts the walk, then refuses it) counts toward the
    // direct walk and the backoff, and holds no unit: the move was never made.
    {
        FightTetherWalkState s;
        CHECK(FightTetherNoteWalkHeadway(s, 25.0f, 0));
        for (std::uint32_t i = 1; i <= 3; ++i)
            CHECK(FightTetherNoteWalkHeadway(s, 25.0f, 2000 * i));
        CHECK(FightTetherWalkDirect(s));
        CHECK(!FightTetherTargetHeld(s, 11, 8000, false));
        CHECK(!s.holdOn);
    }

    // A unit the member was walked back from: no reach toward it for kFightTetherTargetHoldMs, unless it can shoot it where it
    // stands; another unit is not held; the expiry clears the hold (explicit flags: an unset start never reads as active).
    {
        FightTetherWalkState s;
        FightTetherHoldTarget(s, 7, 5000);
        CHECK(FightTetherTargetHeld(s, 7, 5000 + kFightTetherTargetHoldMs - 1, false));
        CHECK(!FightTetherTargetHeld(s, 7, 5000 + kFightTetherTargetHoldMs - 2, true));
        CHECK(s.holdOn);
        CHECK(!FightTetherTargetHeld(s, 8, 5001, false));
        CHECK(!FightTetherTargetHeld(s, 7, 5000 + kFightTetherTargetHoldMs, false));
        CHECK(!s.holdOn);
    }

    // A high clock (an hour after the server's timer wrapped) on a fresh state: no throttle, no hold, no backoff.
    {
        FightTetherWalkState s;
        CHECK(FightTetherSuperviseGate(s, true, 0xFFFFFF00u) == FightTetherGate::Go);
        CHECK(!FightTetherTargetHeld(s, 0, 0xFFFFFF00u, false));
        CHECK(!FightTetherWalkDirect(s));
    }

    // Headway is measured to the spot the walk heads for: a healer walks to the living tank, so a step toward it is headway even
    // though the stand it is anchored on gets farther away.
    {
        FightTether t;
        t.on = true;
        FightTetherAnchor(t, true, 0, 0, 0, true, 40, 0, 0); // the leash holds the stand at the origin, the tank 40 yd out
        FightTetherMember healer = At(FightTetherRole::Healer, 20.0f);
        healer.healRangeYd = 40.0f;
        float const before = FightTetherHeadwayDist(t, healer);
        CHECK(before > 19.99f && before < 20.01f);
        healer.x = 25.0f;
        float const after = FightTetherHeadwayDist(t, healer);
        CHECK(before - after > 4.99f && before - after < 5.01f); // 5 yd of headway ...
        CHECK(Dist(healer.x, healer.y, healer.z, t.ax, t.ay, t.az) > Dist(20.0f, 0.0f, 0.0f, t.ax, t.ay, t.az)); // ... away from the anchor
        // A ranged member's reference is the anchor itself.
        FightTetherMember mage = At(FightTetherRole::Ranged, 20.0f);
        CHECK(FightTetherHeadwayDist(t, mage) > 19.99f && FightTetherHeadwayDist(t, mage) < 20.01f);
    }

    // The run read: a running, bot-only dungeon party with a living lead on the member's map and a fight under way; the tank, a
    // player-led run, the revive bring, a running back, a LOS pull keeping its hold, a tactic's or a breath's move, a party with a
    // real player in it, or no lead on the map all leave the member untethered. The stand is the anchor only while the leash holds it.
    {
        FightTetherRunFacts base;
        base.memberInCombat = true;
        base.leadAlive = true;
        base.hasGroup = true;
        base.allBots = true;
        base.leadOnMap = true;
        CHECK(FightTetherRunApplies(base));
        { FightTetherRunFacts f = base; f.isLead = true; CHECK(!FightTetherRunApplies(f)); }
        { FightTetherRunFacts f = base; f.playerLed = true; CHECK(!FightTetherRunApplies(f)); }
        { FightTetherRunFacts f = base; f.reviveBring = true; CHECK(!FightTetherRunApplies(f)); }
        { FightTetherRunFacts f = base; f.runningBack = true; CHECK(!FightTetherRunApplies(f)); }
        { FightTetherRunFacts f = base; f.losKeepsHold = true; CHECK(!FightTetherRunApplies(f)); }
        { FightTetherRunFacts f = base; f.tacticsOwnMove = true; CHECK(!FightTetherRunApplies(f)); }
        { FightTetherRunFacts f = base; f.surfacing = true; CHECK(!FightTetherRunApplies(f)); }
        { FightTetherRunFacts f = base; f.hasGroup = false; CHECK(!FightTetherRunApplies(f)); }
        { FightTetherRunFacts f = base; f.allBots = false; CHECK(!FightTetherRunApplies(f)); }
        { FightTetherRunFacts f = base; f.leadOnMap = false; CHECK(!FightTetherRunApplies(f)); }
        // The member out of combat with a living lead in combat: still the fight.
        { FightTetherRunFacts f = base; f.memberInCombat = false; f.leadInCombat = true; CHECK(FightTetherRunApplies(f)); }
        // The lead dead and the member out of combat: no fight.
        { FightTetherRunFacts f = base; f.memberInCombat = false; f.leadAlive = false; f.leadInCombat = true; CHECK(!FightTetherRunApplies(f)); }
        // The lead dead and the member in combat: the fight is the member's.
        { FightTetherRunFacts f = base; f.leadAlive = false; f.leadInCombat = true; CHECK(FightTetherRunApplies(f)); }
        // The anchor: the stand while the leash holds it, never once the tank's hold on it was released or a fight-back emergency split
        // moves the party past the roam edge.
        CHECK(FightTetherAnchorIsStand(true, false));
        CHECK(FightTetherAnchorIsStand(true, false, false));
        CHECK(!FightTetherAnchorIsStand(true, false, true));
        CHECK(!FightTetherAnchorIsStand(true, true));
        CHECK(!FightTetherAnchorIsStand(true, true, true));
        CHECK(!FightTetherAnchorIsStand(false, false));
        CHECK(!FightTetherAnchorIsStand(false, false, true));
        CHECK(!FightTetherAnchorIsStand(false, true));
        // The fight-back stand pull holds the healer to the anchor only while the leash is armed and not suspended, the tank's
        // hold on the leash's step is live and the tank stands on the stand's side of the fight point.
        for (int i = 0; i < 128; ++i)
        {
            bool const leashOn = (i & 1) != 0;
            bool const leashSuspended = (i & 2) != 0;
            bool const tankReleased = (i & 4) != 0;
            bool const fightBack = (i & 8) != 0;
            bool const holdReleased = (i & 16) != 0;
            bool const holdOnLeashStep = (i & 32) != 0;
            bool const tankOnStandSide = (i & 64) != 0;
            CHECK(FightTetherHealerToAnchor(leashOn, leashSuspended, tankReleased, fightBack, holdReleased, holdOnLeashStep,
                tankOnStandSide) == (leashOn && !leashSuspended && !tankReleased && fightBack && !holdReleased && holdOnLeashStep &&
                tankOnStandSide));
        }
    }

    // TestGuardedWalkRecheck: a walk under way is rechecked only while it is still the point move the leash or tether sent.
    {
        using Recheck = ai::GuardedWalkRecheck;
        CHECK(PlanGuardedWalkRecheck(false, true, 0.0f, 9999) == Recheck::Forget);  // another move replaced the walk
        CHECK(PlanGuardedWalkRecheck(false, false, 0.0f, 9999) == Recheck::Forget); // ... even without a destination to compare
        CHECK(PlanGuardedWalkRecheck(true, false, 0.0f, 9999) == Recheck::Hold);    // a root or a cast pauses the walk: keep it
        CHECK(PlanGuardedWalkRecheck(true, true, 0.6f, 9999) == Recheck::Forget);   // a re-pathed point is another walk
        CHECK(PlanGuardedWalkRecheck(true, true, 0.2f, 499) == Recheck::Wait);       // not the recheck interval yet
        CHECK(PlanGuardedWalkRecheck(true, true, 0.2f, 500) == Recheck::Check);
        CHECK(PlanGuardedWalkRecheck(true, true, kGuardedWalkDestYd, 500) == Recheck::Check); // the tolerance's edge is still the walk
    }

    // TestGuardedWalkFlatOffYd: a ramp. The core snaps the point move's destination height to the ground while the leash point's
    // height is a blend, so the two heights differ by a yard and say nothing about the walk; the flat distance is compared.
    {
        float const dx = 10.0f, dy = 20.0f, dz = 5.0f;   // the destination, snapped to the ground
        float const x = 10.0f, y = 20.0f, z = 4.0f;      // the leash point, at a blended height
        CHECK(Dist(dx, dy, dz, x, y, z) > kGuardedWalkDestYd);   // the old 3D compare forgot the walk on the first ramp
        CHECK(GuardedWalkFlatOffYd(dx, dy, x, y) == 0.0f);
        CHECK(PlanGuardedWalkRecheck(true, true, GuardedWalkFlatOffYd(dx, dy, x, y), 500) == ai::GuardedWalkRecheck::Check);
        CHECK(GuardedWalkFlatOffYd(dx + 0.5f, dy, x, y) == kGuardedWalkDestYd);  // the tolerance still counts on the flat plane
        CHECK(GuardedWalkFlatOffYd(dx + 0.6f, dy, x, y) > kGuardedWalkDestYd);
    }

    // TetherHoldAfterChecks (#1265, default off): the hold waits for the host's walk checks only with the key on; off, it is stamped
    // when the policy chose the walk as before.
    {
        FightTether t = TankTether();
        CHECK(!t.holdAfterChecks);
        CHECK(!FightTetherHoldAwaitsWalk(t));
        t.holdAfterChecks = true;
        CHECK(FightTetherHoldAwaitsWalk(t));
    }

    // TetherIdleGuard (Fix B, brd-r23-1217): a fight-tether walk back never ends in, or runs through, an idle pack's wake range plus
    // kFightTetherIdleSlackYd. Off by default: the guard is asked for nothing then, whatever the walk.
    {
        FightTether t = TankTether();
        CHECK(!t.idleGuard);
        CHECK(!FightTetherIdleGuardActive(t));
        CHECK(!FightTetherIdleGuardWanted(t, true));   // key off: today's walk, whatever it wakes
        t.idleGuard = true;
        CHECK(FightTetherIdleGuardActive(t));
        CHECK(FightTetherIdleGuardWanted(t, true));
        CHECK(!FightTetherIdleGuardWanted(t, false));  // a walk that wakes no idle pack is made as today
        t.on = false;
        CHECK(!FightTetherIdleGuardActive(t));
        CHECK(!FightTetherIdleGuardWanted(t, true));
        t.on = true;
        t.limitYd = 0.0f;
        CHECK(!FightTetherIdleGuardActive(t));
    }

    // Gandling's side rooms (scholomance, map 289): a member teleported into a side room whose straight way back lies in a wall
    // walks to the reference's own spot; the fight tether also walks a melee member back while its room's gate is open.
    {
        CHECK(FightTetherWalksToReference(11598, false));  // no floor on the way: walk to the reference's own spot
        CHECK(!FightTetherWalksToReference(11598, true));  // a floored point stays as it is
        CHECK(!FightTetherWalksToReference(0, false));     // no row: unchanged
    }
    {
        FightTether t = TankTether();
        FightTetherMember melee = At(FightTetherRole::Melee, 55.0f);
        CHECK(!FightTetherOutside(t, melee));              // melee is tethered only on a runner
        t.sideRoomReturn = true;
        CHECK(FightTetherOutside(t, melee));               // the side room's gate is open: walk back
        float wx = 0.0f, wy = 0.0f, wz = 0.0f;
        CHECK(FightTetherWalkBack(t, melee, wx, wy, wz));
    }

    // TetherIdleGuard follow-up (12-17): the tether walk's point generator carries its own id; another point move (an explicit
    // order's id 0) is not the guarded walk, so it is never judged or stopped by the guard.
    {
        CHECK(kFightTetherGuardMoveId != 0);
        CHECK(FightTetherGuardOwnsMove(true, kFightTetherGuardMoveId));
        CHECK(!FightTetherGuardOwnsMove(true, 0));
        CHECK(!FightTetherGuardOwnsMove(false, kFightTetherGuardMoveId));
    }

    // The running guard's plan: a replaced generator ends the record; a launch still pending, a queued/not-top move or a paused
    // spline is kept without judging an older spline; a new spline (launch or core re-path) is checked at once; the same spline is
    // checked on the interval.
    {
        using Recheck = ai::GuardedWalkRecheck;
        CHECK(PlanFightTetherGuardRecheck(false, false, false, false, false, 0) == Recheck::Forget);
        CHECK(PlanFightTetherGuardRecheck(true, false, false, true, true, 9999) == Recheck::Hold);  // queued behind another move
        CHECK(PlanFightTetherGuardRecheck(true, true, true, true, true, 9999) == Recheck::Hold);    // launch pending: old spline untouched
        CHECK(PlanFightTetherGuardRecheck(true, true, false, false, true, 9999) == Recheck::Hold);  // paused or finished spline
        CHECK(PlanFightTetherGuardRecheck(true, true, false, true, true, 0) == Recheck::Check);     // launched or re-pathed
        CHECK(PlanFightTetherGuardRecheck(true, true, false, true, false, 499) == Recheck::Wait);
        CHECK(PlanFightTetherGuardRecheck(true, true, false, true, false, 500) == Recheck::Check);
    }

    // The actual spline's endpoint is checked like the preview's: a route that only moves farther away from a pack the member
    // already stands inside still ends in its wake range, and the endpoint check catches it even when the segment walk passes.
    {
        float const z = -93.8f;
        StandPullIdlePack const pack[1] = {{0.0f, 0.0f, 10.0f, z}};
        CHECK(FightTetherSplineWakesIdle(0.0f, 0.0f, z, false, pack, 1));   // endpoint inside
        CHECK(FightTetherSplineWakesIdle(50.0f, 0.0f, z, true, pack, 1));   // route crosses
        CHECK(!FightTetherSplineWakesIdle(50.0f, 0.0f, z, false, pack, 1)); // clear endpoint and route
    }

    // The ring radius: the bound less kFightTetherRingMarginYd; a healer's also stays inside its heal reach with horizontal room for
    // the step-out floor drop (the 3D reach: a 1-2 yd floor difference left a 24 yd ring outside FightTetherHealYd).
    {
        FightTether t = TankTether();
        CHECK(FightTetherRingRadiusYd(t, At(FightTetherRole::Ranged, 50.0f)) == 27.0f);   // 30 - 3
        FightTetherMember healer = At(FightTetherRole::Healer, 46.0f);
        healer.healRangeYd = 40.0f;
        CHECK(FightTetherRingRadiusYd(t, healer) == 27.0f);   // min(27, 40 - 2 with vertical room)
        healer.healRangeYd = 20.0f;
        CHECK(std::fabs(FightTetherRingRadiusYd(t, healer) - std::sqrt(18.0f * 18.0f - kStandLeashStepOutDropYd * kStandLeashStepOutDropYd)) < 0.001f);
        t.limitYd = 3.0f;
        CHECK(FightTetherRingRadiusYd(t, At(FightTetherRole::Ranged, 1.0f)) <= 0.0f);   // no room for a ring
    }

    // TetherIdleGuard follow-up (12-17): a 26 yd heal spell permits 24 yd in 3D, so the ring's horizontal leg keeps room for a
    // landing floor 1 yd above or below the reference (the old 24 yd ring was outside the reach at 1 yd).
    {
        FightTether t = TankTether();
        t.idleGuard = true;
        FightTetherMember healer = At(FightTetherRole::Healer, 46.0f, 0.0f, 0.0f);
        healer.healRangeYd = 26.0f;
        float const reach = FightTetherHealYd(t, healer);
        CHECK(reach == 24.0f);
        float const radius = FightTetherRingRadiusYd(t, healer);
        CHECK(radius < reach);
        float const drops[2] = {1.0f, -1.0f};
        for (float const dz : drops)
        {
            auto floorAt = [dz](float, float, float& z)
            {
                z += dz;
                return true;
            };
            auto accept = [](float, float, float) { return true; };
            float ox = 0.0f, oy = 0.0f, oz = 0.0f;
            CHECK(FightTetherIdleRingPick(t, healer, 0.0f, 0.0f, 0.0f, radius, nullptr, 0, floorAt, accept, ox, oy, oz));
            CHECK(FightTetherPointAllowed(t, healer, ox, oy, oz));
            CHECK(FightTetherDist(ox, oy, oz, 0.0f, 0.0f, 0.0f) <= reach + 0.001f);
        }
    }

    // TetherIdleGuard follow-up (12-17): the floor is resolved BEFORE the bound is checked. A horizontal 24 yd ring point is
    // inside the healer's 24 yd reach at the reference z=0, but a landing floor at z=2 puts it outside in 3D (24.08 yd).
    {
        FightTether t = TankTether();
        t.idleGuard = true;
        FightTetherMember healer = At(FightTetherRole::Healer, 46.0f, 0.0f, 0.0f);
        healer.healRangeYd = 26.0f;
        auto raised = [](float, float, float& z) { z = 2.0f; return true; };
        auto accept = [](float, float, float) { return true; };
        float ox = 0.0f, oy = 0.0f, oz = 0.0f;
        CHECK(!FightTetherIdleRingPick(t, healer, 0.0f, 0.0f, 0.0f, 24.0f, nullptr, 0, raised, accept, ox, oy, oz));
    }

    // TetherIdleGuard follow-up (12-17): the floor is resolved BEFORE the idle wake distance is checked. The first ring point
    // (10, 0) is 10 yd from a pack at (10, 0, 10) at z=0 (clear of its 7 + 2 slack) but 8 yd at the landing floor z=2 (inside):
    // it must be skipped, not handed to the glue.
    {
        FightTether t = TankTether();
        t.idleGuard = true;
        FightTetherMember mage = At(FightTetherRole::Ranged, 5.0f, 0.0f, 0.0f);
        StandPullIdlePack const pack[1] = {{10.0f, 0.0f, 7.0f, 10.0f}};
        auto raised = [](float, float, float& z) { z = 2.0f; return true; };
        auto accept = [](float, float, float) { return true; };
        float ox = 0.0f, oy = 0.0f, oz = 0.0f;
        CHECK(FightTetherIdleRingPick(t, mage, 0.0f, 0.0f, 0.0f, 10.0f, pack, 1, raised, accept, ox, oy, oz));
        CHECK(!(std::fabs(ox - 10.0f) < 0.01f && std::fabs(oy) < 0.01f));
        CHECK(FightTetherDist(ox, oy, oz, 10.0f, 0.0f, 10.0f) > 7.0f + kFightTetherIdleSlackYd);
    }

    // Ring points: candidate i sits i * 360 / 24 degrees from +x on the ring, at its radius.
    {
        float x = 0.0f, y = 0.0f;
        FightTetherRingPoint(100.0f, 200.0f, 10.0f, 0, x, y);
        CHECK(x == 110.0f && y == 200.0f);
        FightTetherRingPoint(100.0f, 200.0f, 10.0f, kFightTetherRingPoints / 4, x, y);   // 90 degrees
        CHECK(Dist(x, y, 0.0f, 100.0f, 210.0f, 0.0f) < 0.001f);
    }

    // The 849 shape (brd-r23-1217, Kdpri died on the walk back's point): tank 1368.7 -437.6, healer 1397.4 -473.5 (46 yd out), three idle
    // Reservists at 12 yd wake range. The old walk point 1384.8 -454.3 lies inside their wake range plus the slack: refused. The ring
    // pick is clear of all three, inside the healer's bound of the tank, and nearest the healer of every clear ring point.
    {
        float const z = -93.8f;
        StandPullIdlePack const packs[3] = {
            {1387.4f, -445.7f, 12.0f, z}, {1385.1f, -442.9f, 12.0f, z}, {1390.4f, -444.4f, 12.0f, z}};
        CHECK(FightTetherPointWakesIdle(1384.8f, -454.3f, z, packs, 3));
        CHECK(!FightTetherPointWakesIdle(1340.0f, -400.0f, z, packs, 3));   // a clear spot is no wake

        FightTether t;
        t.on = true;
        t.idleGuard = true;
        FightTetherAnchor(t, false, 0.0f, 0.0f, 0.0f, true, 1368.7f, -437.6f, z);
        FightTetherMember healer = At(FightTetherRole::Healer, 1397.4f, -473.5f, z);
        healer.healRangeYd = 40.0f;
        auto floorAt = [](float, float, float&) { return true; };
        auto accept = [](float, float, float) { return true; };
        float ox = 0.0f, oy = 0.0f, oz = 0.0f;
        CHECK(FightTetherIdleRingPick(t, healer, 1368.7f, -437.6f, z, FightTetherRingRadiusYd(t, healer), packs, 3, floorAt, accept, ox, oy, oz));
        CHECK(!FightTetherPointWakesIdle(ox, oy, z, packs, 3));
        CHECK(Dist(ox, oy, z, 1368.7f, -437.6f, z) <= 27.01f);
        float best = 1.0e9f;
        for (int i = 0; i < kFightTetherRingPoints; ++i)
        {
            float x = 0.0f, y = 0.0f;
            FightTetherRingPoint(1368.7f, -437.6f, 27.0f, i, x, y);
            if (!FightTetherPointWakesIdle(x, y, z, packs, 3))
                best = std::min(best, Dist(x, y, z, 1397.4f, -473.5f, z));
        }
        CHECK(Dist(ox, oy, z, 1397.4f, -473.5f, z) <= best + 0.01f);
    }

    // The 866 shape: tank 1437.9 -464.2, mage at 1441 -495, idle Reservists 1432.4 -482.4 and 1435.1 -479.1 (10 yd wake range in this
    // test). The walk point 1439.7 -488.9 is 9.8-10.9 yd from them: refused. A ranged member picks a clear ring point inside the bound.
    {
        float const z = -91.3f;
        StandPullIdlePack const packs[2] = {{1432.4f, -482.4f, 10.0f, z}, {1435.1f, -479.1f, 10.0f, z}};
        CHECK(FightTetherPointWakesIdle(1439.7f, -488.9f, z, packs, 2));

        FightTether t;
        t.on = true;
        t.idleGuard = true;
        FightTetherAnchor(t, false, 0.0f, 0.0f, 0.0f, true, 1437.9f, -464.2f, z);
        FightTetherMember mage = At(FightTetherRole::Ranged, 1441.0f, -495.0f, z);
        auto floorAt = [](float, float, float&) { return true; };
        auto accept = [](float, float, float) { return true; };
        float ox = 0.0f, oy = 0.0f, oz = 0.0f;
        CHECK(FightTetherIdleRingPick(t, mage, 1437.9f, -464.2f, z, FightTetherRingRadiusYd(t, mage), packs, 2, floorAt, accept, ox, oy, oz));
        CHECK(!FightTetherPointWakesIdle(ox, oy, z, packs, 2));
        CHECK(Dist(ox, oy, z, 1437.9f, -464.2f, z) <= 30.0f);
    }

    // Control: no idle unit near the walk (one 60 yd off, one never awake by proximity: radius 0, it vetoes nothing): no wake.
    {
        float const z = -93.8f;
        StandPullIdlePack const packs[2] = {{1384.8f + 60.0f, -454.3f, 10.0f, z}, {1385.0f, -454.0f, 0.0f, z}};
        CHECK(!FightTetherPointWakesIdle(1384.8f, -454.3f, z, packs, 2));
    }

    // Every ring point covered: no pick, and the expensive reads (route, sight, keep-out) are never asked of one.
    {
        float const z = -93.8f;
        FightTether t;
        t.on = true;
        t.idleGuard = true;
        FightTetherAnchor(t, false, 0.0f, 0.0f, 0.0f, true, 1368.7f, -437.6f, z);
        FightTetherMember healer = At(FightTetherRole::Healer, 1397.4f, -473.5f, z);
        StandPullIdlePack const ring[1] = {{1368.7f, -437.6f, 40.0f, z}};   // a 40 yd wake range over the whole 27 yd ring
        int calls = 0;
        auto floorAt = [](float, float, float&) { return true; };
        auto accept = [&calls](float, float, float) { ++calls; return true; };
        float ox = 0.0f, oy = 0.0f, oz = 0.0f;
        CHECK(!FightTetherIdleRingPick(t, healer, 1368.7f, -437.6f, z, FightTetherRingRadiusYd(t, healer), ring, 1, floorAt, accept, ox, oy, oz));
        CHECK(calls == 0);
    }

    // Bounded: no idle pack, every candidate refused by the glue's checks: exactly one ask per ring point, then no walk.
    // A ring of no room (radius 0) asks nothing.
    {
        float const z = -93.8f;
        FightTether t;
        t.on = true;
        t.idleGuard = true;
        FightTetherAnchor(t, false, 0.0f, 0.0f, 0.0f, true, 1368.7f, -437.6f, z);
        FightTetherMember healer = At(FightTetherRole::Healer, 1397.4f, -473.5f, z);
        int calls = 0, floors = 0;
        auto floorAt = [&floors](float, float, float&) { ++floors; return true; };
        auto reject = [&calls](float, float, float) { ++calls; return false; };
        float ox = 0.0f, oy = 0.0f, oz = 0.0f;
        CHECK(!FightTetherIdleRingPick(t, healer, 1368.7f, -437.6f, z, 27.0f, nullptr, 0, floorAt, reject, ox, oy, oz));
        CHECK(calls == kFightTetherRingPoints);
        CHECK(floors == kFightTetherRingPoints);
        calls = 0;
        floors = 0;
        CHECK(!FightTetherIdleRingPick(t, healer, 1368.7f, -437.6f, z, 0.0f, nullptr, 0, floorAt, reject, ox, oy, oz));
        CHECK(calls == 0);
        CHECK(floors == 0);
    }

    // Nearest first: the first candidate the glue is asked about is the ring point nearest the member.
    {
        float const z = -93.8f;
        FightTether t;
        t.on = true;
        t.idleGuard = true;
        FightTetherAnchor(t, false, 0.0f, 0.0f, 0.0f, true, 1368.7f, -437.6f, z);
        FightTetherMember healer = At(FightTetherRole::Healer, 1397.4f, -473.5f, z);
        float firstDist = -1.0f;
        float nearest = 1.0e9f;
        for (int i = 0; i < kFightTetherRingPoints; ++i)
        {
            float x = 0.0f, y = 0.0f;
            FightTetherRingPoint(1368.7f, -437.6f, 27.0f, i, x, y);
            nearest = std::min(nearest, Dist(x, y, z, healer.x, healer.y, z));
        }
        auto floorAt = [](float, float, float&) { return true; };
        auto record = [&](float x, float y, float)
        {
            if (firstDist < 0.0f)
                firstDist = Dist(x, y, z, healer.x, healer.y, z);
            return false;
        };
        float ox = 0.0f, oy = 0.0f, oz = 0.0f;
        FightTetherIdleRingPick(t, healer, 1368.7f, -437.6f, z, 27.0f, nullptr, 0, floorAt, record, ox, oy, oz);
        CHECK(firstDist >= 0.0f && firstDist <= nearest + 0.01f);
    }

    // #1265 post-clear tether. Geometry: anchor 231.2 43.2 115.7, yd 12.
    {
        // T1: a melee member on a non-fleeing target is held only with the post-clear tether.
        FightTether t = TankTether();
        FightTetherMember melee = At(FightTetherRole::Melee, 5.0f);
        CHECK(!FightTetherApplies(t, melee));
        FightTetherApplyPostClear(t, true, 12.0f, 231.2f, 43.2f, 115.7f);
        CHECK(t.postClear);
        CHECK(t.anchorIsStand);
        CHECK(t.limitYd == 12.0f && t.ax == 231.2f && t.ay == 43.2f && t.az == 115.7f);
        CHECK(FightTetherApplies(t, melee));
    }
    {
        // T2: rogue at the stand, target at 219.7 -1.9 115.7: no pick with the post-clear tether, a free one without.
        FightTether t = TankTether();
        FightTetherMember rogue = At(FightTetherRole::Melee, 231.2f, 43.2f, 115.7f);
        FightTetherApplyPostClear(t, true, 12.0f, 231.2f, 43.2f, 115.7f);
        CHECK(!FightTetherMayReach(t, rogue, 219.7f, -1.9f, 115.7f, 5.0f));
        FightTether off = t;
        off.postClear = false;
        CHECK(FightTetherMayReach(off, rogue, 219.7f, -1.9f, 115.7f, 5.0f));
    }
    {
        // T3: target 6 yd from the anchor (on a member): reachable with the post-clear tether.
        FightTether t = TankTether();
        FightTetherApplyPostClear(t, true, 12.0f, 231.2f, 43.2f, 115.7f);
        FightTetherMember melee = At(FightTetherRole::Melee, 231.2f, 43.2f, 115.7f);
        CHECK(FightTetherMayReach(t, melee, 231.2f, 49.2f, 115.7f, 5.0f));
    }
    {
        // T4: rogue outside the 12 yd bound at 222.9 20.0, inside it at 228 38.
        FightTether t = TankTether();
        FightTetherApplyPostClear(t, true, 12.0f, 231.2f, 43.2f, 115.7f);
        FightTetherMember rogue = At(FightTetherRole::Melee, 222.9f, 20.0f, 115.7f);
        CHECK(FightTetherOutside(t, rogue));
        rogue.x = 228.0f;
        rogue.y = 38.0f;
        CHECK(!FightTetherOutside(t, rogue));
    }
    {
        // T5: ApplyPostClear with on=false or yd=0 leaves every field of the tether identical.
        FightTether t = TankTether();
        t.limitYd = 24.0f;
        t.idleGuard = true;
        t.holdAfterChecks = true;
        t.healerToAnchor = true;
        FightTether const before = t;
        FightTetherApplyPostClear(t, false, 12.0f, 1.0f, 2.0f, 3.0f);
        CHECK(SameTether(t, before));
        FightTetherApplyPostClear(t, true, 0.0f, 1.0f, 2.0f, 3.0f);
        CHECK(SameTether(t, before));
        FightTetherApplyPostClear(t, false, 0.0f, 1.0f, 2.0f, 3.0f);
        CHECK(SameTether(t, before));
    }
    {
        // T6: the bound is the smaller of the tether's own and the post-clear key.
        FightTether twelve = TankTether();
        FightTetherApplyPostClear(twelve, true, 12.0f, 10.0f, 20.0f, 30.0f);
        CHECK(twelve.limitYd == 12.0f);
        FightTether thirty = TankTether();
        FightTetherApplyPostClear(thirty, true, 40.0f, 10.0f, 20.0f, 30.0f);
        CHECK(thirty.limitYd == 30.0f);
    }

    // Stratholme (329) step 36: the priest at 134.1 was walked to 3514.3,-3379.0 at the tank's 132.4; the ramp there is 133.6 and
    // below it only the terrain at 79.2. The walk's end takes its own floor. Two parties: 1 tank and 1 healer, then 4 and 10.
    {
        auto ramp = [](float x) { return 133.6f - (x - 3514.3f) * (1.2f / 10.2f); };
        for (int healers : {1, 10})
            for (int h = 0; h < healers; ++h)
            {
                FightTether t;
                t.on = true;
                FightTetherAnchor(t, false, 0, 0, 0, true, 3519.25f, -3379.71f, 132.4f);
                FightTetherMember priest = At(FightTetherRole::Healer, 3510.8f, -3378.5f, 134.1f);
                priest.seesTank = false;
                float wx = 0, wy = 0, wz = 0;
                CHECK(FightTetherWalkBack(t, priest, wx, wy, wz));
                CHECK(std::fabs(wx - 3514.3f) < 0.2f && std::fabs(wy + 3379.0f) < 0.1f);
                // GetHeightCompat: the highest floor under probeZ + 2.
                auto floorAt = [&](float probeZ, float& z) { z = ramp(wx) <= probeZ + 2.0f ? ramp(wx) : 79.2f; return true; };
                bool const found = FightTetherWalkFloor(t, priest, wx, wy, wz, false, floorAt);
                if (std::fabs(wz - 133.6f) > 0.1f)
                    std::cerr << "walk end z " << wz << ", floor 133.6\n";
                CHECK(found && std::fabs(wz - 133.6f) <= 0.1f);
            }
    }

    // A point on a straight line between two others (the stand leash, a stand hold's meeting point): both ends at 132.4, the ramp
    // between them at 133.6 and the terrain at 79.2. The point takes the ramp; with only the terrain below, no walk.
    {
        float wz = 132.4f;
        CHECK(FightTetherLineFloor(3519.25f, -3379.71f, 132.4f, 3505.0f, -3377.7f, 132.4f, 3514.3f, -3379.0f, wz, false,
            [](float probe, float& z) { z = 133.6f <= probe + 2.0f ? 133.6f : 79.2f; return true; }));
        CHECK(std::fabs(wz - 133.6f) <= 0.1f);
        wz = 132.4f;
        CHECK(!FightTetherLineFloor(3519.25f, -3379.71f, 132.4f, 3505.0f, -3377.7f, 132.4f, 3514.3f, -3379.0f, wz, false,
            [](float, float& z) { z = 79.2f; return true; }));
        CHECK(wz == 132.4f);
    }

    // No floor in any band (the terrain 54 yd down only): no walk, the height is left alone.
    {
        FightTether t = TankTether();
        FightTetherMember m = At(FightTetherRole::Ranged, 40.0f);
        float wz = 0.0f;
        CHECK(!FightTetherWalkFloor(t, m, 27.0f, 0.0f, wz, false, [](float, float& z) { z = -54.0f; return true; }));
        CHECK(!FightTetherWalkFloor(t, m, 27.0f, 0.0f, wz, false, [](float, float&) { return false; }));
        CHECK(wz == 0.0f);
        // A slope: tank at 0, member at 10 yd up, the point's floor between them is found from the line.
        m.z = 10.0f;
        CHECK(FightTetherWalkFloor(t, m, 20.0f, 0.0f, wz, false, [](float probe, float& z) { z = 5.0f <= probe + 2.0f ? 5.0f : -54.0f; return true; }));
        CHECK(wz == 5.0f);
    }

    // A resolved end that is then moved (a ring pick at 0, shortened) under a gallery at 10 near the member keeps its floor.
    {
        float wz = 0.0f;
        auto gallery = [](float probe, float& z) { z = 10.0f <= probe + 2.0f ? 10.0f : 0.0f; return true; };
        CHECK(FightTetherFloorNear(wz, kWalkFloorLineBandYd, false, gallery, wz));
        CHECK(wz == 0.0f);
    }

    // The healer ashore, the tank swimming over a bed far below: a point in water keeps its height, and the walk is made.
    {
        FightTether t = TankTether();
        FightTetherMember m = At(FightTetherRole::Healer, 40.0f, 0.0f, 1.0f);
        float wz = 0.0f;
        CHECK(FightTetherWalkFloor(t, m, 27.0f, 0.0f, wz, true, [](float, float& z) { z = -20.0f; return true; }));
        CHECK(wz == 0.0f);
    }

    // The stand leash's walks end on a line between the stand and the member or its target: at somebody else's or an
    // in-between height. The same floor step puts them on their own floor. A ramp that rises fast from the stand at 132.4.
    {
        auto ramp = [](float x) { return x >= 3.0f ? 133.6f : 132.4f; };
        StandPullLeash l;
        l.on = true;
        l.z = 132.4f;
        StandPullSuperviseFacts s;
        s.reach.tankFighting = true;
        s.reach.bx = 20.0f;
        s.reach.bz = 134.1f;
        float wx = 0.0f, wy = 0.0f, wz = 0.0f;
        auto floorAt = [&](float probeZ, float& z) { z = ramp(wx) <= probeZ + 2.0f ? ramp(wx) : 79.2f; return true; };
        auto check = [&](char const* what, float floor, float ownZ)
        {
            bool const found = WalkEndFloor(wz, l.z, ownZ, false, floorAt, wz);
            if (std::fabs(wz - floor) > 0.1f)
                std::cerr << "FAIL " << what << ": walk end z " << wz << ", floor " << floor << "\n";
            CHECK(found && std::fabs(wz - floor) <= 0.1f);
        };
        CHECK(StandPullLeashWalkBack(l, s, wx, wy, wz));
        check("stand walk back", 133.6f, s.reach.bz);
        CHECK(StandPullLeashReach(l, s.reach, wx, wy, wz) == StandPullReach::WalkBack);
        check("stand reach walk back", 133.6f, s.reach.bz);
        // The edge move toward a unit down in a pit: the line's height lies under the floor the member walks on.
        StandPullReachFacts edge;
        edge.tankFighting = true;
        edge.bz = 132.4f;
        edge.tx = 2.0f;
        edge.ty = 20.0f;
        edge.tz = 126.0f;
        edge.reachYd = 30.0f;
        CHECK(StandPullLeashReach(l, edge, wx, wy, wz) == StandPullReach::EdgeMove);
        check("stand edge move", 132.4f, edge.bz);
        // No floor near: no walk; the height is left alone.
        float z = 5.0f;
        CHECK(!WalkEndFloor(5.0f, 5.0f, 5.0f, false, [](float, float& out) { out = -54.0f; return true; }, z));
        CHECK(z == 5.0f);
    }

    // The edge point hangs over a hole: a unit attacking the party is not left alone for it, any other reach is held.
    {
        StandPullLeash l;
        l.on = true;
        StandPullReachFacts r;
        r.tankFighting = true;
        r.tx = 20.0f;
        r.reachYd = 30.0f;
        float wx = 0.0f, wy = 0.0f, wz = 0.0f;
        r.targetHitsParty = true;
        CHECK(StandPullLeashReach(l, r, wx, wy, wz) == StandPullReach::EdgeMove);
        CHECK(StandPullLeashNoFloor(l, r) == StandPullReach::Free);
        r.targetHitsParty = false;
        CHECK(StandPullLeashNoFloor(l, r) == StandPullReach::Hold);
        r.melee = r.tanksTarget = true;
        l.fightMs = kStandPullComeMs;
        CHECK(StandPullLeashNoFloor(l, r) == StandPullReach::Free);
        r.targetNearIdlePack = true; // the idle pack's hold stays
        CHECK(StandPullLeashNoFloor(l, r) == StandPullReach::Hold);
    }

    // Only water deep enough to swim keeps the height: a wet ramp is floor, and so is a bridge over deep water.
    {
        // liquid, the end's height, the water's surface, its bed
        CHECK(!FightTetherSwimEnd(true, 132.4f, 133.8f, 133.6f));  // ankle deep over the 133.6 ramp: 0.2 yd
        CHECK(!FightTetherSwimEnd(true, 132.4f, 135.0f, 133.6f));  // 1.4 yd: wading
        CHECK(FightTetherSwimEnd(true, 132.4f, 135.2f, 133.6f));   // 1.6 yd: swimming
        CHECK(FightTetherSwimEnd(true, 1.0f, 1.5f, -20.0f));       // the swimming tank's spot
        CHECK(!FightTetherSwimEnd(true, 140.0f, 133.0f, 110.0f));  // a bridge over deep water
        CHECK(!FightTetherSwimEnd(false, 1.0f, 0.0f, -20.0f));     // no liquid
    }

    std::cout << "All fight tether tests passed.\n";
    return 0;
}
