// Pure checks for the travel path leg policy (pathfind detail=move_to_travel_target).
//
// A bot player's PathGenerator allows 2048 yd per search while the core
// default path is 74 polygons / 296 yd. One search leg is capped to the
// default length; the next leg continues from there. A failed or long search
// is not repeated for 10 s.
#include "../ai/playerbot/policy/travel/TravelPathLegPolicy.h"

#include <cassert>
#include <cmath>
#include <cstdint>

int main()
{
    using namespace ai;

    // A far travel leg is capped to one core-default path length.
    TravelPathLeg far = TravelPathLegTo(0.0f, 0.0f, 0.0f, 2000.0f, 0.0f, 0.0f);
    assert(far.clamped);
    assert(std::fabs(far.x - kTravelPathLegYd) < 0.01f);
    assert(std::fabs(far.y) < 0.01f);
    assert(std::fabs(far.z) < 0.01f);

    // Inside the leg length the target itself is asked, as before.
    TravelPathLeg near = TravelPathLegTo(0.0f, 0.0f, 0.0f, 100.0f, 50.0f, 3.0f);
    assert(!near.clamped);
    assert(near.x == 100.0f && near.y == 50.0f && near.z == 3.0f);

    // Z follows the same fraction of the way.
    TravelPathLeg up = TravelPathLegTo(0.0f, 0.0f, 10.0f, 0.0f, 1000.0f, 210.0f);
    assert(up.clamped);
    assert(std::fabs(up.y - kTravelPathLegYd) < 0.01f);
    assert(std::fabs(up.z - (10.0f + (kTravelPathLegYd / 1000.0f) * 200.0f)) < 0.01f);

    // The next leg continues from the first leg's end toward the same target.
    TravelPathLeg second = TravelPathLegTo(far.x, far.y, far.z, 2000.0f, 0.0f, 0.0f);
    assert(second.clamped);
    assert(std::fabs(second.x - 2.0f * kTravelPathLegYd) < 0.01f);
    TravelPathLeg third = TravelPathLegTo(second.x, second.y, second.z, 500.0f, 0.0f, 0.0f);
    assert(!third.clamped);
    assert(third.x == 500.0f);

    // A quick successful search leaves no lock.
    std::uint32_t lock = TravelPathLegLockAfter(true, 50, 1000);
    assert(lock == 0);
    assert(TravelPathLegAllowed(lock, 1001));

    // A failed search is not repeated at once.
    lock = TravelPathLegLockAfter(false, 10, 1000);
    assert(lock == 1000 + kTravelPathLockMs);
    assert(!TravelPathLegAllowed(lock, 1000 + kTravelPathLockMs - 1));
    assert(TravelPathLegAllowed(lock, 1000 + kTravelPathLockMs));

    // A long search (even one that returned true) is not repeated at once.
    lock = TravelPathLegLockAfter(true, kTravelPathSlowMs, 5000);
    assert(lock == 5000 + kTravelPathLockMs);
    assert(!TravelPathLegAllowed(lock, 5001));
    assert(TravelPathLegAllowed(lock, lock));

    // 32-bit wrap is handled by the signed millisecond difference.
    assert(!TravelPathLegAllowed(100, 50));
    assert(TravelPathLegAllowed(100, 100));
    return 0;
}
