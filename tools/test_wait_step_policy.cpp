// The walk a member makes while the party waits after a pull (WaitStepPolicy.h): never to a point, or along a path, that wakes
// an enemy which is not in the fight.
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
}

int main()
{
    // The member stands 8 yd west of the target; the straight line is its path.
    StandPullWalkPoint const member{-8.0f, 0.0f, 0.0f};
    auto straight = [&member](StandPullWalkPoint const& to, std::vector<StandPullWalkPoint>& route)
    {
        route = {member, to};
        return true;
    };

    // An idle pack 30 yd east of the target with 20 yd reach, the party's side toward it: no point on that side.
    {
        std::vector<WaitStepPack> const packs{Pack(30.0f, 0.0f, 20.0f)};
        StandPullWalkPoint out;
        CHECK(ChooseWaitStep(0.0f, packs, RingPoint, straight, out));
        CHECK(DistanceTo(out, 30.0f, 0.0f) >= 20.0f + kWaitStepPackMarginYd);
    }

    // No pack: the party's side wins.
    {
        std::vector<WaitStepPack> const packs;
        StandPullWalkPoint out;
        float const south = -1.5707963f;
        CHECK(ChooseWaitStep(south, packs, RingPoint, straight, out));
        CHECK(DistanceTo(out, 0.0f, -kRing) < 1.0f);
    }

    // Every point of the ring is inside some pack's reach: the member stays.
    {
        std::vector<WaitStepPack> const packs{Pack(30.0f, 0.0f, 30.0f), Pack(-30.0f, 0.0f, 30.0f),
            Pack(0.0f, 30.0f, 30.0f), Pack(0.0f, -30.0f, 30.0f)};
        StandPullWalkPoint out;
        CHECK(!ChooseWaitStep(0.0f, packs, RingPoint, straight, out));
    }

    // Already safe (outside melee reach, not the target's victim, no idle reach on the member): no step.
    {
        std::vector<WaitStepPack> const none;
        std::vector<WaitStepPack> const onMember{Pack(-20.0f, 0.0f, 14.0f)};
        CHECK(WaitStepSafeHere(false, 12.0f, 10.0f, member, none));
        CHECK(!WaitStepSafeHere(true, 12.0f, 10.0f, member, none));
        CHECK(!WaitStepSafeHere(false, 8.0f, 10.0f, member, none));
        CHECK(!WaitStepSafeHere(false, 12.0f, 10.0f, member, onMember));
    }

    // A path that crosses an idle pack's reach is refused, though its end point is clear.
    {
        std::vector<WaitStepPack> const packs{Pack(0.0f, 45.0f, 10.0f)};
        auto detourNorth = [&member](StandPullWalkPoint const& to, std::vector<StandPullWalkPoint>& route)
        {
            route = {member, StandPullWalkPoint{0.0f, 40.0f, 0.0f}, to};
            return true;
        };
        StandPullWalkPoint out;
        CHECK(!ChooseWaitStep(0.0f, packs, RingPoint, detourNorth, out));
        CHECK(ChooseWaitStep(0.0f, packs, RingPoint, straight, out));
    }

    // Only the pack's own floor counts.
    {
        std::vector<WaitStepPack> const below{Pack(25.0f, 0.0f, 20.0f, -12.0f)};
        StandPullWalkPoint out;
        CHECK(ChooseWaitStep(0.0f, below, RingPoint, straight, out));
        CHECK(DistanceTo(out, kRing, 0.0f) < 1.0f);
    }

    // A member a pack's reach already covers may walk out of it, never deeper in.
    {
        std::vector<WaitStepPack> const packs{Pack(-18.0f, 0.0f, 12.0f)};
        StandPullWalkPoint out;
        CHECK(ChooseWaitStep(3.14159265f, packs, RingPoint, straight, out));
        CHECK(DistanceTo(out, -18.0f, 0.0f) >= 12.0f + kWaitStepPackMarginYd);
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
