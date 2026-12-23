// Spots beside an instance exit (ai/playerbot/ExitTriggerSpotPolicy.h).
// Build: g++ -std=c++17 -I. tools/test_exit_trigger_spot_policy.cpp

#include "ai/playerbot/ExitTriggerSpotPolicy.h"

#include <cassert>
#include <cmath>
#include <cstdio>

int main()
{
    // A sphere exit 4 yd east of a leader at the origin.
    auto const inExit = [](float x, float y, float) { return (x - 4.0f) * (x - 4.0f) + y * y <= 4.0f; };
    auto const free = [&](float x, float y) { return !ai::ExitSpotHit(x, y, 0.0f, inExit); };

    // The margin refuses a spot just outside the shape.
    assert(ai::ExitSpotHit(1.5f, 0.0f, 0.0f, inExit));
    assert(!ai::ExitSpotHit(0.5f, 0.0f, 0.0f, inExit));

    // The wanted spot lies in the exit: the nearest bearing outside it takes its place, at the same distance.
    float x = 0.0f, y = 0.0f;
    bool const found = ai::SpotOutsideExit(0.0f, 0.0f, 3.0f, 0.0f, [&](float cx, float cy)
    {
        if (!free(cx, cy))
            return false;
        x = cx;
        y = cy;
        return true;
    });
    assert(found);
    assert(free(x, y));
    assert(std::fabs(std::sqrt(x * x + y * y) - 3.0f) < 0.01f);
    assert(x > 0.0f); // the nearest one, not the far side

    // Only the leader's inner side is free: the last ring finds it.
    bool const beside = ai::SpotOutsideExit(0.0f, 0.0f, 3.0f, 0.0f, [&](float cx, float cy)
    {
        x = cx;
        y = cy;
        return cx < -0.9f && std::sqrt(cx * cx + cy * cy) < 1.1f;
    });
    assert(beside);
    assert(std::fabs(std::sqrt(x * x + y * y) - ai::kExitSpotBesideYd) < 0.01f);
    assert(!ai::SpotOutsideExit(0.0f, 0.0f, 3.0f, 0.0f, [](float, float) { return false; }));

    // A walk through the exit is refused, one past it is not; a long walk and a unit already inside are not judged.
    assert(ai::ExitWalkCrosses(0.0f, 0.0f, 0.0f, 8.0f, 0.0f, 0.0f, inExit));
    assert(!ai::ExitWalkCrosses(0.0f, 0.0f, 0.0f, 0.0f, 8.0f, 0.0f, inExit));
    assert(!ai::ExitWalkCrosses(-20.0f, 0.0f, 0.0f, 8.0f, 0.0f, 0.0f, inExit));
    assert(!ai::ExitWalkCrosses(4.0f, 0.0f, 0.0f, 8.0f, 0.0f, 0.0f, inExit));

    // The core follow's ring: near the exit it is judged, away from it the follow is left alone.
    assert(ai::ExitOnFollowRing(0.0f, 0.0f, 0.0f, 3.0f, inExit));
    assert(!ai::ExitOnFollowRing(-20.0f, 0.0f, 0.0f, 3.0f, inExit));

    std::printf("exit trigger spot policy: PASS\n");
    return 0;
}
