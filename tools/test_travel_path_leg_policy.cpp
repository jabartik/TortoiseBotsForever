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
#include <vector>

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
    std::uint32_t lock = TravelPathLegLockAfter(true, 1000);
    assert(lock == 0);
    assert(TravelPathLegAllowed(lock, 1001));

    // A failed search is not repeated at once.
    lock = TravelPathLegLockAfter(false, 1000);
    assert(lock == 1000 + kTravelPathLockMs);
    assert(!TravelPathLegAllowed(lock, 1000 + kTravelPathLockMs - 1));
    assert(TravelPathLegAllowed(lock, 1000 + kTravelPathLockMs));

    // A successful search that took 1 s or more is not repeated for 10 s:
    // only a failed search arms the lock.
    lock = TravelPathLegLockAfter(true, 5000);
    assert(lock == 0);
    assert(TravelPathLegAllowed(lock, 5001));

    // 32-bit wrap is handled by the signed millisecond difference.
    assert(!TravelPathLegAllowed(100, 50));
    assert(TravelPathLegAllowed(100, 100));

    // No lock (0) is never locked, even once the clock has passed 2^31.
    assert(TravelPathLegAllowed(0, 0x80000001u));
    assert(TravelPathLegAllowed(0, 0xffffffffu));

    // An old lock value from before the wrap does not lock the bot again:
    // a live lock lies at most kTravelPathLockMs ahead of now.
    assert(TravelPathLegAllowed(0x7ffffff0u, 0x00000010u));
    assert(TravelPathLegAllowed(0xfffff000u, 0x7ffffff0u));

    // A lock set just before the wrap still holds across it.
    std::uint32_t wrapLock = TravelPathLegLockAfter(false, 0xfffffff0u);
    assert(wrapLock == 0xfffffff0u + kTravelPathLockMs);
    assert(!TravelPathLegAllowed(wrapLock, 0xfffffff0u + 1000u));
    assert(!TravelPathLegAllowed(wrapLock, wrapLock - 1u));
    assert(TravelPathLegAllowed(wrapLock, wrapLock));

    // Over the cap the node route is asked first; the direct leg is only the
    // fallback without a node route. A short trip keeps the direct path before
    // and after the cap.
    assert(TravelFullPathChoice(false, true, false) == TravelPathChoice::DirectPath);
    assert(TravelFullPathChoice(false, true, true) == TravelPathChoice::DirectPath);
    assert(TravelFullPathChoice(false, false, true) == TravelPathChoice::NodeRoute);
    assert(TravelFullPathChoice(true, true, true) == TravelPathChoice::NodeRoute);
    assert(TravelFullPathChoice(true, false, true) == TravelPathChoice::NodeRoute);
    assert(TravelFullPathChoice(true, true, false) == TravelPathChoice::DirectPath);
    assert(TravelFullPathChoice(true, false, false) == TravelPathChoice::DirectPath);

    // A capped leg that comes back empty (the cap point lies in a mesh hole)
    // gets one uncapped try to the walkable destination before the walk fails.
    {
        int uncappedTries = 0;
        std::vector<int> walked = TravelPathWithUncappedTry<std::vector<int>>(
            [](std::vector<int> const& path) { return path.empty(); },
            []() { return std::vector<int>{}; },
            [&uncappedTries]() { ++uncappedTries; return std::vector<int>{ 0, 1 }; });
        assert(uncappedTries == 1);
        assert(walked.size() == 2 && walked.back() == 1);

        // A capped leg that found a way never spends the uncapped try.
        int noRetry = 0;
        std::vector<int> direct = TravelPathWithUncappedTry<std::vector<int>>(
            [](std::vector<int> const& path) { return path.empty(); },
            []() { return std::vector<int>{ 0, 1 }; },
            [&noRetry]() { ++noRetry; return std::vector<int>{}; });
        assert(noRetry == 0);
        assert(direct.size() == 2);
    }
    return 0;
}
