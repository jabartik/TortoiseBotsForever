// SPDX-License-Identifier: GPL-2.0-or-later
// A follower below water in a dungeon climbs out to the dry side when the path round by the floor is far longer:
// ai/playerbot/policy/move/UnderwaterShorePolicy.h. The positions are the recorded Blackfathom Deeps detour.
//
// Build and run:
//   g++ -std=c++17 tools/test_underwater_shore_policy.cpp -o /tmp/test_underwater_shore_policy
//   /tmp/test_underwater_shore_policy

#include "../ai/playerbot/policy/move/UnderwaterShorePolicy.h"

#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <utility>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

static float Distance(float ax, float ay, float az, float bx, float by, float bz)
{
    float const dx = ax - bx, dy = ay - by, dz = az - bz;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

static float Length(std::initializer_list<std::pair<float, std::pair<float, float>>> points)
{
    auto it = points.begin();
    float length = 0.0f;
    std::pair<float, std::pair<float, float>> const* prev = &*it;
    for (++it; it != points.end(); ++it)
    {
        length += Distance(prev->first, prev->second.first, prev->second.second,
            it->first, it->second.first, it->second.second);
        prev = &*it;
    }
    return length;
}

static void TestRecordedDetour()
{
    // Brief: water surface -31.8 (map model liquid -31.77); tank (-697,-80,-36), rogue (-700,-74,-39),
    // dry members (-716,-83,-29).
    float const surfaceZ = -31.77f;
    CHECK(surfaceZ > -31.8f && surfaceZ < -31.7f);
    float const tankStraight = Distance(-697, -80, -36, -716, -83, -29);
    CHECK(tankStraight > 20.0f && tankStraight < 20.6f);
    // The tank's recorded loop along the pool floor before it reaches the dry side.
    float const tankLoop = Length({
        {-697, {-80, -36}}, {-694, {-70, -37}}, {-688, {-48, -37}}, {-688, {-22, -35}},
        {-703, {-1, -34}}, {-724, {-55, -37}}, {-747, {-64, -30}},
    });
    CHECK(tankLoop > 3.0f * tankStraight);
    CHECK(UnderwaterShortcutWanted(true, true, false, false, tankStraight, tankLoop));
    float const rogueStraight = Distance(-700, -74, -39, -716, -83, -29);
    CHECK(rogueStraight > 20.0f && rogueStraight < 21.0f);
    CHECK(UnderwaterShortcutWanted(true, true, false, false, rogueStraight, tankLoop));
    // Just under the straight limit, and the ratio boundary at exactly three times.
    CHECK(UnderwaterShortcutWanted(true, true, false, false, 39.9f, 119.8f));
    CHECK(!UnderwaterShortcutWanted(true, true, false, false, 20.0f, 60.0f));
}

static void TestGuards()
{
    float const straight = 20.47f, path = 168.9f;
    CHECK(!UnderwaterShortcutWanted(false, true, false, false, straight, path));   // not a real player's follower
    CHECK(!UnderwaterShortcutWanted(true, false, false, false, straight, path));   // not under water
    CHECK(!UnderwaterShortcutWanted(true, true, true, false, straight, path));    // in combat
    CHECK(!UnderwaterShortcutWanted(true, true, false, true, straight, path));    // a bot-led run
    CHECK(!UnderwaterShortcutWanted(true, true, false, false, 40.0f, 500.0f));    // straight way not under 40 yd
    CHECK(!UnderwaterShortcutWanted(true, true, false, false, 0.0f, 100.0f));
}

static void TestEdgeBand()
{
    float const surfaceZ = -31.77f;
    CHECK(UnderwaterEdgeInBand(-30.0f, surfaceZ));      // 1.77 yd above the surface
    CHECK(UnderwaterEdgeInBand(surfaceZ, surfaceZ));
    CHECK(!UnderwaterEdgeInBand(-29.0f, surfaceZ));     // the dry members' floor, 2.77 yd above
    CHECK(!UnderwaterEdgeInBand(-31.78f, surfaceZ));    // still under the surface
    CHECK(!UnderwaterEdgeInBand(-32.5f, surfaceZ));
}

int main()
{
    TestRecordedDetour();
    TestGuards();
    TestEdgeBand();
}
