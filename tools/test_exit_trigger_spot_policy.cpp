// Spots beside an instance exit (ai/playerbot/ExitTriggerSpotPolicy.h).
// Build: g++ -std=c++17 -I. tools/test_exit_trigger_spot_policy.cpp

#include "ai/playerbot/ExitTriggerSpotPolicy.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <vector>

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

    // A running follow beside an exit: the leader's back 3 yd from the exit's centre, the bot in front of him. The spot behind
    // him lies in it, the moved slot and both straight ways are clear, yet the follow keeps its angle: nearness alone decides.
    {
        float x = 3.0f, y = 0.0f; // the raw slot behind the leader
        assert(ai::ExitSpotHit(x, y, 0.0f, inExit));
        assert(ai::SpotOutsideExit(0.0f, 0.0f, x, y, [&](float cx, float cy)
        {
            if (!free(cx, cy))
                return false;
            x = cx;
            y = cy;
            return true;
        }));
        assert(!ai::ExitLineCrosses(-8.0f, 0.0f, 0.0f, x, y, 0.0f, inExit));
        assert(!ai::ExitLineCrosses(-8.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, inExit));
        assert(ai::ExitWithinFollow(0.0f, 0.0f, 3.0f, 4.0f, 0.0f, 2.0f, 1.5f));
    }

    // The path a bot is about to walk is judged whole: a long line through the exit, and a detour whose ends lie clear.
    {
        struct P
        {
            float x, y, z;
        };
        std::vector<P> const through{ { 28.0f, 0.0f, 0.0f } };
        assert(ai::ExitPathCrosses(-20.0f, 0.0f, 0.0f, through, inExit));
        std::vector<P> const detour{ { 0.0f, 8.0f, 0.0f }, { 4.0f, 8.0f, 0.0f }, { 4.0f, -8.0f, 0.0f } };
        assert(ai::ExitPathCrosses(0.0f, 0.0f, 0.0f, detour, inExit));
        std::vector<P> const past{ { 0.0f, 8.0f, 0.0f }, { 20.0f, 8.0f, 0.0f } };
        assert(!ai::ExitPathCrosses(0.0f, 0.0f, 0.0f, past, inExit));
        assert(!ai::ExitPathCrosses(4.0f, 0.0f, 0.0f, through, inExit)); // already inside: the core's to take
    }

    // The whole disc a core follow can reach: a small exit 7 yd from the leader counts, well inside a 10 yd ring. Away from
    // every exit (as anywhere outside an instance, where none is looked up) the follow is left alone.
    assert(ai::ExitWithinFollow(0.0f, 0.0f, 7.0f, 7.0f, 0.0f, 1.5f, 0.0f));
    assert(ai::ExitWithinFollow(0.0f, 0.0f, 7.0f, 19.0f, 0.0f, 1.5f, 0.0f)); // a moving leader's spline runs ahead
    assert(!ai::ExitWithinFollow(0.0f, 0.0f, 7.0f, 20.0f, 0.0f, 1.5f, 0.0f));
    // Raw shape sizes: a follow reach of 10 and a sphere of radius 2 centred 20.25 away. The core adds the bot's combat
    // reach to the sphere, so that counts too.
    assert(ai::ExitWithinFollow(0.0f, 0.0f, 10.0f, 20.25f, 0.0f, 2.0f, 1.5f));
    assert(ai::ExitWithinFollow(0.0f, 0.0f, 10.0f, 24.0f, 0.0f, 2.0f, 1.5f));
    assert(!ai::ExitWithinFollow(0.0f, 0.0f, 10.0f, 24.0f, 0.0f, 2.0f, 0.0f));
    assert(!ai::ExitWithinFollow(0.0f, 0.0f, 10.0f, 25.0f, 0.0f, 2.0f, 1.5f));

    // City of Dalaran, the live numbers: the leader on the sewer landing, the exit trigger (world.areatrigger spawn 2959)
    // 7.1 yd beside him. Its radius is not known here: every size that leaves the leader clear is tried, with 1.5 yd of
    // combat reach as the core's test adds it. No spot a follow may ask for ends in it.
    float const leadX = 309.8f, leadY = 384.0f, z = 67.5f;
    float const exitX = 315.0f, exitY = 388.9f, exitZ = 67.8f;
    for (float const size : { 2.0f, 3.0f, 4.0f })
    {
        auto const exit = [&](float px, float py, float pz)
        {
            float const dx = px - exitX, dy = py - exitY, dz = pz - exitZ;
            float const r = size + 1.5f;
            return dx * dx + dy * dy + dz * dz <= r * r;
        };
        assert(!ai::ExitSpotHit(leadX, leadY, z, exit));
        assert(ai::ExitWithinFollow(leadX, leadY, 4.5f, exitX, exitY, size, 1.5f));
        int moved = 0;
        for (float const distance : { 1.5f, 3.0f, 4.5f, 6.0f, 8.0f })
        {
            for (int degrees = 0; degrees < 360; degrees += 5)
            {
                float const angle = static_cast<float>(degrees) * 3.14159265f / 180.0f;
                float spotX = leadX + std::cos(angle) * distance, spotY = leadY + std::sin(angle) * distance;
                auto const takes = [&](float cx, float cy)
                {
                    return ai::ExitSpotHit(cx, cy, z, exit) || ai::ExitWalkCrosses(leadX, leadY, z, cx, cy, z, exit);
                };
                if (takes(spotX, spotY))
                {
                    ++moved;
                    assert(ai::SpotOutsideExit(leadX, leadY, spotX, spotY, [&](float cx, float cy)
                    {
                        if (takes(cx, cy))
                            return false;
                        spotX = cx;
                        spotY = cy;
                        return true;
                    }));
                }
                assert(!exit(spotX, spotY, z));
            }
        }
        assert(moved > 0); // the case bites: some wanted spots did lie in the exit
    }

    std::printf("exit trigger spot policy: PASS\n");
    return 0;
}
