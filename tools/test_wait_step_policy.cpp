// The walk a member makes while the party waits after a pull (WaitStepPolicy.h): from its own side of the target, never to a
// point or along a path that wakes an enemy which is not in the fight, never through the target.
#include "../ai/playerbot/policy/combat/WaitStepPolicy.h"

#include <cmath>
#include <iostream>
#include <vector>

static int failures = 0;

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        ++failures; \
    } \
} while (0)

using namespace ai;

namespace
{
constexpr float kRing = 25.0f;                      // the walk's distance from the target (at the origin)
WaitStepTarget const kTarget{StandPullWalkPoint{0.0f, 0.0f, 0.0f}, 10.0f};
float const kWest = 3.14159265f;                    // the member's side in most cases

bool RingPoint(float angle, StandPullWalkPoint& out)
{
    out = StandPullWalkPoint{kRing * std::cos(angle), kRing * std::sin(angle), 0.0f};
    return true;
}

WaitStepPack Pack(float x, float y, float reach, float z = 0.0f)
{
    return WaitStepPack{StandPullIdlePack{x, y, reach, z}, 6.0f};
}

float DistanceTo(StandPullWalkPoint const& p, float x, float y)
{
    return std::sqrt((p.x - x) * (p.x - x) + (p.y - y) * (p.y - y));
}

// The straight line from the member's spot is its path.
auto Straight(StandPullWalkPoint member)
{
    return [member](StandPullWalkPoint const& to, std::vector<StandPullWalkPoint>& route)
    {
        route = {member, to};
        return true;
    };
}
}

int main()
{
    std::vector<WaitStepPack> const none;

    // A rogue 4 yd behind the target, the group in front of it (east): the step stays behind, never across the target.
    for (float dir : {1.0f, -1.0f})
    {
        StandPullWalkPoint const rogue{-4.0f, 0.0f, 0.0f};
        StandPullWalkPoint out;
        CHECK(ChooseWaitStep(kWest, dir, kTarget, none, RingPoint, Straight(rogue), out));
        CHECK(out.x < -20.0f);
    }

    // A mage 12 yd out steps back to casting distance on its own side.
    {
        StandPullWalkPoint const mage{-12.0f, 0.0f, 0.0f};
        StandPullWalkPoint out;
        CHECK(ChooseWaitStep(kWest, 1.0f, kTarget, none, RingPoint, Straight(mage), out));
        CHECK(std::fabs(DistanceTo(out, 0.0f, 0.0f) - kRing) < 0.1f);
        CHECK(out.x < -20.0f);
    }

    // An idle pack on the member's side: the point is turned away until end and path keep the margin.
    {
        std::vector<WaitStepPack> const packs{Pack(-30.0f, 0.0f, 12.0f)};
        StandPullWalkPoint const member{-8.0f, 0.0f, 0.0f};
        StandPullWalkPoint out;
        CHECK(ChooseWaitStep(kWest, 1.0f, kTarget, packs, RingPoint, Straight(member), out));
        CHECK(DistanceTo(out, -30.0f, 0.0f) >= 12.0f + kWaitStepPackMarginYd);
    }

    // Every point is inside some pack's reach: the member stays.
    {
        std::vector<WaitStepPack> const packs{Pack(30.0f, 0.0f, 30.0f), Pack(-30.0f, 0.0f, 30.0f),
            Pack(0.0f, 30.0f, 30.0f), Pack(0.0f, -30.0f, 30.0f)};
        StandPullWalkPoint out;
        CHECK(!ChooseWaitStep(kWest, 1.0f, kTarget, packs, RingPoint, Straight({-8.0f, 0.0f, 0.0f}), out));
    }

    // A path that crosses an idle pack's reach is refused, though its end point is clear.
    {
        std::vector<WaitStepPack> const packs{Pack(0.0f, 45.0f, 10.0f)};
        StandPullWalkPoint const member{-12.0f, 0.0f, 0.0f};
        auto detourNorth = [&member](StandPullWalkPoint const& to, std::vector<StandPullWalkPoint>& route)
        {
            route = {member, StandPullWalkPoint{0.0f, 40.0f, 0.0f}, to};
            return true;
        };
        StandPullWalkPoint out;
        CHECK(!ChooseWaitStep(kWest, 1.0f, kTarget, packs, RingPoint, detourNorth, out));
    }

    // A member outside the target's melee reach is not led through it; one already inside only moves away from its centre.
    {
        for (float startX : {-12.0f, -4.0f})
        {
            StandPullWalkPoint const member{startX, 0.0f, 0.0f};
            auto throughTarget = [&member](StandPullWalkPoint const& to, std::vector<StandPullWalkPoint>& route)
            {
                route = {member, StandPullWalkPoint{0.0f, 0.0f, 0.0f}, to};
                return true;
            };
            StandPullWalkPoint out;
            CHECK(!ChooseWaitStep(kWest, 1.0f, kTarget, none, RingPoint, throughTarget, out));
        }
        StandPullWalkPoint const rogue{-4.0f, 0.0f, 0.0f};
        for (float viaX : {-3.7f, -4.2f})
        {
            auto via = [&rogue, viaX](StandPullWalkPoint const& to, std::vector<StandPullWalkPoint>& route)
            {
                route = {rogue, StandPullWalkPoint{viaX, 0.0f, 0.0f}, to};
                return true;
            };
            StandPullWalkPoint out;
            CHECK(ChooseWaitStep(kWest, 1.0f, kTarget, none, RingPoint, via, out) == (viaX < -4.0f));
        }
    }

    // A boss looking east, reach 10. From inside, the way only leads out: the distance to its centre never falls more than
    // half a yard under the farthest reached, and once outside the reach the way does not enter it again.
    {
        WaitStepTarget const boss{StandPullWalkPoint{0.0f, 0.0f, 0.0f}, 10.0f, 1.0f, 0.0f};
        // Beside its centre: not through the middle into the front.
        CHECK(WaitStepRouteCrossesTarget({{-0.4f, 0.0f, 0.0f}, {25.0f, 0.0f, 0.0f}}, boss));
        CHECK(!WaitStepRouteCrossesTarget({{-0.4f, 0.0f, 0.0f}, {-25.0f, 0.0f, 0.0f}}, boss));
        CHECK(!WaitStepRouteCrossesTarget({{-0.4f, 0.0f, 0.0f}, {-0.4f, 0.0f, 0.0f}, {-0.4f, 25.0f, 0.0f}}, boss));
        // No closer at all, however little: not past the centre into the front.
        CHECK(WaitStepRouteCrossesTarget({{-0.8f, 0.0f, 0.0f}, {22.0f, 12.0f, 0.0f}}, boss));
        CHECK(WaitStepRouteCrossesTarget({{-0.5f, 0.0f, 0.0f}, {25.0f, 0.0f, 0.0f}}, boss));
        // Within 2 yd of the centre the way out is on the side the boss does not face; with no facing, any way out.
        CHECK(WaitStepRouteCrossesTarget({{1.0f, 0.0f, 0.0f}, {25.0f, 0.0f, 0.0f}}, boss));
        CHECK(WaitStepRouteCrossesTarget({{1.0f, 0.0f, 0.0f}, {1.0f, 25.0f, 0.0f}}, boss));
        CHECK(!WaitStepRouteCrossesTarget({{-1.0f, 0.0f, 0.0f}, {-1.0f, 25.0f, 0.0f}}, boss));
        CHECK(!WaitStepRouteCrossesTarget({{1.0f, 0.0f, 0.0f}, {25.0f, 0.0f, 0.0f}},
            WaitStepTarget{boss.at, boss.meleeReachYd}));
        CHECK(!WaitStepRouteCrossesTarget({{4.0f, 0.0f, 0.0f}, {25.0f, 0.0f, 0.0f}}, boss));
        // Out of the reach and then back into the front of it.
        CHECK(WaitStepRouteCrossesTarget(
            {{-4.0f, 0.0f, 0.0f}, {-12.0f, 0.0f, 0.0f}, {-12.0f, 5.0f, 0.0f}, {24.5f, 5.0f, 0.0f}}, boss));
        // Out a way and then closer again, though never closer than the start.
        CHECK(WaitStepRouteCrossesTarget({{-4.0f, 0.0f, 0.0f}, {-8.0f, 0.0f, 0.0f}, {-6.0f, 3.0f, 0.0f},
            {-25.0f, 3.0f, 0.0f}}, boss));
        // Round the outside afterwards is fine.
        CHECK(!WaitStepRouteCrossesTarget(
            {{-4.0f, 0.0f, 0.0f}, {-12.0f, 0.0f, 0.0f}, {-12.0f, 15.0f, 0.0f}, {24.5f, 15.0f, 0.0f}}, boss));
    }

    // Above an idle enemy's height limit is not yet inside its reach: a way down into it is refused. A member really inside
    // (distance and height) may walk out.
    {
        WaitStepPack const pack{StandPullIdlePack{0.0f, 0.0f, 20.0f, 0.0f}, 8.0f};
        CHECK(WaitStepRouteWakes({{10.0f, 0.0f, 9.0f}, {16.0f, 0.0f, 6.0f}, {26.0f, 0.0f, 0.0f}}, pack));
        CHECK(!WaitStepRouteWakes({{10.0f, 0.0f, 0.0f}, {16.0f, 0.0f, 0.0f}, {26.0f, 0.0f, 0.0f}}, pack));
        CHECK(!WaitStepRouteWakes({{10.0f, 0.0f, 9.0f}, {30.0f, 0.0f, 9.0f}}, pack));
        // One long leg that only dips into the height limit far outside the reach is no wake.
        CHECK(!WaitStepRouteWakes({{10.0f, 0.0f, 20.0f}, {50.0f, 0.0f, 0.0f}}, pack));
        // Out, then back down into it: refused.
        CHECK(WaitStepRouteWakes({{10.0f, 0.0f, 0.0f}, {30.0f, 0.0f, 0.0f}, {16.0f, 0.0f, 0.0f}}, pack));
    }

    // At most eight path searches.
    {
        unsigned searches = 0;
        auto noWay = [&searches](StandPullWalkPoint const&, std::vector<StandPullWalkPoint>&)
        {
            ++searches;
            return false;
        };
        StandPullWalkPoint out;
        CHECK(!ChooseWaitStep(kWest, 1.0f, kTarget, none, RingPoint, noWay, out));
        CHECK(searches <= kWaitStepMaxRouteSearches);
        CHECK(searches > 0u);
    }

    // Failed routes are spread over the half turn: a way that only opens past 90 degrees is still found.
    {
        auto farSide = [](StandPullWalkPoint const& to, std::vector<StandPullWalkPoint>& route)
        {
            if (to.x < 0.0f)
                return false;
            route = {{-8.0f, 0.0f, 0.0f}, {-8.0f, 40.0f, 0.0f}, {to.x, 40.0f, 0.0f}, to};
            return true;
        };
        StandPullWalkPoint out;
        CHECK(ChooseWaitStep(kWest, 1.0f, kTarget, none, RingPoint, farSide, out));
        CHECK(out.x >= 0.0f);
    }

    // A way open only at 12 to 17 degrees, after two failed routes, is still found.
    {
        auto narrow = [](StandPullWalkPoint const& to, std::vector<StandPullWalkPoint>& route)
        {
            float const degrees = std::atan2(to.y, -to.x) * 180.0f / kWaitStepPiRad;
            if (degrees < 12.0f || degrees > 17.0f)
                return false;
            route = {{-8.0f, 0.0f, 0.0f}, to};
            return true;
        };
        StandPullWalkPoint out;
        CHECK(ChooseWaitStep(kWest, 1.0f, kTarget, none, RingPoint, narrow, out));
    }

    // Only the pack's own floor counts.
    {
        std::vector<WaitStepPack> const below{Pack(-25.0f, 0.0f, 20.0f, -12.0f)};
        StandPullWalkPoint out;
        CHECK(ChooseWaitStep(kWest, 1.0f, kTarget, below, RingPoint, Straight({-8.0f, 0.0f, 0.0f}), out));
        CHECK(DistanceTo(out, -kRing, 0.0f) < 3.0f);
    }

    // A member a pack's reach already covers may walk out of it (south), never deeper in (north).
    {
        std::vector<WaitStepPack> const packs{Pack(-8.0f, 14.0f, 12.0f)};
        StandPullWalkPoint const member{-8.0f, 1.0f, 0.0f};
        StandPullWalkPoint out;
        CHECK(!ChooseWaitStep(kWest, 1.0f, kTarget, packs, RingPoint, Straight(member), out));
        CHECK(ChooseWaitStep(kWest, -1.0f, kTarget, packs, RingPoint, Straight(member), out));
        CHECK(out.y < 0.0f);
        CHECK(DistanceTo(out, -8.0f, 14.0f) >= 12.0f + kWaitStepPackMarginYd);
    }

    // One search a second.
    {
        CHECK(WaitStepSearchDue(0u, 5u));
        CHECK(!WaitStepSearchDue(1000u, 1999u));
        CHECK(WaitStepSearchDue(1000u, 2000u));
    }

    if (failures)
    {
        std::cerr << failures << " assertion(s) failed\n";
        return 1;
    }
    std::cout << "PASS: wait step policy\n";
    return 0;
}
