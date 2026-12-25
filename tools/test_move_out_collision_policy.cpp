// Standalone check for ai/playerbot/policy/combat/MoveOutCollisionPolicy.h: a crowd sidestep must not walk into the
// waking range (plus 2 yd) of an idle hostile; a bot already inside may only step farther away; no good point is no move.
//   g++ -std=c++17 -O0 -I. -Iruntime tools/test_move_out_collision_policy.cpp -o /tmp/test_move_out_collision_policy
#include "../ai/playerbot/policy/combat/MoveOutCollisionPolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

namespace
{
StandPullWalkPoint P(float x, float y, float z = 0.0f)
{
    return StandPullWalkPoint{x, y, z};
}

StandPullIdlePack Pack(float x, float y, float radius, float z = 0.0f)
{
    return StandPullIdlePack{x, y, radius, z};
}

std::vector<StandPullWalkPoint> Route(std::initializer_list<StandPullWalkPoint> points)
{
    return std::vector<StandPullWalkPoint>(points);
}

bool Refused(std::vector<StandPullWalkPoint> const& route, std::vector<StandPullIdlePack> const& packs)
{
    return MoveOutCollisionRouteRefused(route, packs.data(), packs.size());
}
}

int main()
{
    std::cout << "Starting TortoiseBots move-out-of-collision wake tests...\n";

    // Scholomance step 377/378: the hunter rested at 212.5, stepped 215.8 -> 219.1 toward the next pack and a corpse at
    // 12.7 yd woke the pack. Points toward that pack are refused; a point away from it is accepted.
    {
        std::vector<StandPullIdlePack> const packs = {Pack(231.8f, 0.0f, 15.0f)};
        // 212.5 is 19.3 yd from the pack, outside its 15 + 2 yd refusal range.
        CHECK(Refused(Route({P(212.5f, 0.0f), P(215.8f, 0.0f)}), packs));  // 16.0 yd: inside 17
        CHECK(Refused(Route({P(215.8f, 0.0f), P(219.1f, 0.0f)}), packs));  // 12.7 yd: the measured step that woke it
        CHECK(Refused(Route({P(212.5f, 0.0f), P(219.1f, 0.0f)}), packs));
        CHECK(Refused(Route({P(212.5f, 0.0f), P(215.8f, 0.0f), P(219.1f, 0.0f)}), packs));
        CHECK(!Refused(Route({P(212.5f, 0.0f), P(205.9f, 0.0f)}), packs)); // away: 25.9 yd
        // The walk may pass the range even when its end point is safe.
        std::vector<StandPullIdlePack> const near = {Pack(220.0f, 0.0f, 5.0f)};
        CHECK(Refused(Route({P(210.0f, 0.0f), P(230.0f, 0.0f)}), near));
        CHECK(!Refused(Route({P(210.0f, 0.0f), P(210.0f, 20.0f)}), near));
    }

    // A bot already inside the range (15 + 2 yd) may only move farther from that enemy.
    {
        std::vector<StandPullIdlePack> const packs = {Pack(0.0f, 0.0f, 10.0f)};
        CHECK(Refused(Route({P(5.0f, 0.0f), P(4.0f, 0.0f)}), packs));   // closer
        CHECK(Refused(Route({P(5.0f, 0.0f), P(5.0f, 0.0f)}), packs));   // not farther
        CHECK(Refused(Route({P(5.0f, 0.0f), P(-5.0f, 0.0f)}), packs));  // through the pack
        CHECK(!Refused(Route({P(5.0f, 0.0f), P(6.0f, 0.0f)}), packs));  // farther, still inside: allowed
        CHECK(!Refused(Route({P(5.0f, 0.0f), P(15.0f, 0.0f)}), packs)); // farther, out of the range: allowed
        CHECK(Refused(Route({P(5.0f, 0.0f), P(6.0f, 0.0f), P(4.0f, 0.0f)}), packs)); // a farther point, then closer: refused
        CHECK(Refused(Route({P(15.0f, 0.0f), P(10.0f, 0.0f)}), packs)); // outside to inside
    }

    // No point left = no move, and a failed search is not repeated until 2 s have passed.
    {
        std::vector<StandPullIdlePack> const packs = {Pack(0.0f, 0.0f, 10.0f)};
        bool anyClear = false;
        for (int i = 1; i <= 9; ++i)
            anyClear = anyClear || !Refused(Route({P(5.0f, 0.0f), P(5.0f - 0.5f * i, 0.0f)}), packs);
        CHECK(!anyClear);
        CHECK(MoveOutCollisionSearchDue(false, 0, 1000));
        CHECK(!MoveOutCollisionSearchDue(true, 5000, 5000));
        CHECK(!MoveOutCollisionSearchDue(true, 5000, 6999));
        CHECK(MoveOutCollisionSearchDue(true, 5000, 7000));
    }

    // Every pack in the read is asked, not only the first or nearest; an empty read refuses nothing.
    {
        std::vector<StandPullIdlePack> const packs = {
            Pack(200.0f, 200.0f, 10.0f), Pack(-200.0f, -200.0f, 10.0f), Pack(26.0f, 0.0f, 10.0f)};
        CHECK(Refused(Route({P(40.0f, 0.0f), P(35.0f, 0.0f)}), packs)); // only the third pack covers this route
        CHECK(!Refused(Route({P(40.0f, 0.0f), P(45.0f, 0.0f)}), packs)); // clear of all three
        CHECK(!Refused(Route({P(40.0f, 0.0f), P(35.0f, 0.0f)}), {}));   // open world / empty read
        std::vector<StandPullIdlePack> const zero = {Pack(20.0f, 0.0f, 0.0f)};
        CHECK(!Refused(Route({P(20.0f, 0.0f), P(18.0f, 0.0f)}), zero));
    }

    // Raid: forty bots around several packs. No five-man assumption, every bot and every pack read.
    {
        std::vector<StandPullIdlePack> packs;
        for (int p = 0; p < 5; ++p)
            packs.push_back(Pack(50.0f * p, 0.0f, 8.0f));
        int refusedToward = 0, acceptedAway = 0, bots = 0;
        for (int p = 0; p < 5; ++p)
        {
            float const cx = 50.0f * p;
            for (int k = 0; k < 8; ++k)
            {
                ++bots;
                float const a = 6.28318530718f * static_cast<float>(k) / 8.0f;
                float const bx = cx + std::cos(a) * 11.0f;
                float const by = std::sin(a) * 11.0f;
                // 11 yd from the pack (outside the 10 yd range): 3 yd toward wakes, 3 yd away is clear.
                float const towardX = bx - std::cos(a) * 3.0f;
                float const towardY = by - std::sin(a) * 3.0f;
                float const awayX = bx + std::cos(a) * 3.0f;
                float const awayY = by + std::sin(a) * 3.0f;
                if (Refused(Route({P(bx, by), P(towardX, towardY)}), packs))
                    ++refusedToward;
                if (!Refused(Route({P(bx, by), P(awayX, awayY)}), packs))
                    ++acceptedAway;
            }
        }
        CHECK(bots == 40);
        CHECK(refusedToward == 40);
        CHECK(acceptedAway == 40);
    }

    std::cout << "All move-out-of-collision wake tests passed.\n";
    return 0;
}
