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

static void TestSearchPlaces()
{
    float const botX = -697.0f, botY = -80.0f;
    float const goalX = -716.0f, goalY = -83.0f;
    float const straight = Distance(botX, botY, -36.0f, goalX, goalY, -29.0f);
    auto const places = UnderwaterShortcutPlaces(botX, botY, goalX, goalY, straight);
    CHECK(!places.empty());
    int rings = 0;
    for (float r = kUnderwaterShortcutRingYd; r <= straight + kUnderwaterShortcutRingSlackYd + 0.001f;
         r += kUnderwaterShortcutRingYd)
        ++rings;
    CHECK(places.size() == static_cast<std::size_t>(rings * 7));
    float const dx = goalX - botX, dy = goalY - botY;
    float const length = std::sqrt(dx * dx + dy * dy);
    CHECK(std::fabs(places[0].x - (botX + dx / length * kUnderwaterShortcutRingYd)) < 0.01f);
    CHECK(std::fabs(places[0].y - (botY + dy / length * kUnderwaterShortcutRingYd)) < 0.01f);
    for (int ring = 0; ring < rings; ++ring)
    {
        for (int i = 0; i < 7; ++i)
        {
            auto const& p = places[ring * 7 + i];
            float const px = p.x - botX, py = p.y - botY;
            float const radius = std::sqrt(px * px + py * py);
            float const want = (ring + 1) * kUnderwaterShortcutRingYd;
            CHECK(std::fabs(radius - want) < 0.02f);
            CHECK(radius <= straight + kUnderwaterShortcutRingSlackYd + 0.01f);
            float const along = (px * dx + py * dy) / (radius * length);
            CHECK(along >= -0.001f); // within 90 degrees either side of the straight line
        }
    }
    float const expectedDeg[] = { 0.0f, -30.0f, 30.0f, -60.0f, 60.0f, -90.0f, 90.0f };
    for (int i = 0; i < 7; ++i)
    {
        float const px = places[i].x - botX, py = places[i].y - botY;
        float const deg = std::atan2(dx * py - dy * px, dx * px + dy * py) * 180.0f / 3.14159265f;
        CHECK(std::fabs(deg - expectedDeg[i]) < 0.5f);
    }
}

static void TestAttemptBudgetAndRetry()
{
    float const botX = -697.0f, botY = -80.0f, botZ = -36.0f;
    float const goalX = -716.0f, goalY = -83.0f, goalZ = -29.0f;
    float const straight = Distance(botX, botY, botZ, goalX, goalY, goalZ);
    // Worst case: every place passes the cheap tests and no edge is reachable. One floor path plus four edge paths.
    int bottomCalls = 0, placeCalls = 0, searches = 0;
    bool const found = UnderwaterShortcutAttempt(true, true, false, false, botX, botY, goalX, goalY,
        straight, [&]() { ++bottomCalls; ++searches; return 500.0f; },
        [&](UnderwaterShortcutPlace const&)
        {
            ++placeCalls; ++searches;
            return UnderwaterPlaceVerdict::Searched;
        });
    CHECK(!found);
    CHECK(bottomCalls == 1);
    CHECK(placeCalls == 4);
    CHECK(searches == 5);
    // Places that fail the cheap tests cost no path search and do not use the four-search budget.
    int skipped = 0, tried = 0;
    UnderwaterShortcutAttempt(true, true, false, false, botX, botY, goalX, goalY, straight,
        [&]() { return 500.0f; },
        [&](UnderwaterShortcutPlace const&)
        {
            if (skipped < 10) { ++skipped; return UnderwaterPlaceVerdict::Skip; }
            ++tried;
            return UnderwaterPlaceVerdict::Searched;
        });
    CHECK(skipped == 10);
    CHECK(tried == 4);
    // The floor path is read once and no edge is tried when the path is not over three times as long.
    int shortSearches = 0, shortTries = 0;
    CHECK(!UnderwaterShortcutAttempt(true, true, false, false, botX, botY, goalX, goalY, straight,
        [&]() { ++shortSearches; return 10.0f; },
        [&](UnderwaterShortcutPlace const&) { ++shortTries; return UnderwaterPlaceVerdict::Searched; }));
    CHECK(shortSearches == 1);
    CHECK(shortTries == 0);
    int hopSearches = 0, hopTries = 0;
    CHECK(UnderwaterShortcutAttempt(true, true, false, false, botX, botY, goalX, goalY, straight,
        [&]() { ++hopSearches; return 500.0f; },
        [&](UnderwaterShortcutPlace const&)
        {
            ++hopTries;
            return hopTries == 3 ? UnderwaterPlaceVerdict::Found : UnderwaterPlaceVerdict::Searched;
        }));
    CHECK(hopSearches == 1);
    CHECK(hopTries == 3);

    UnderwaterShortcutWatch watch;
    CHECK(UnderwaterShortcutWaitOver(watch, 1000));
    CHECK(UnderwaterShortcutRetryDue(watch, 1000, botX, botY, botZ, goalX, goalY, goalZ));
    UnderwaterShortcutRecordAttempt(watch, 1000, botX, botY, botZ, goalX, goalY, goalZ);
    auto const next = 1000u + kUnderwaterShortcutProbeMs;
    CHECK(!UnderwaterShortcutWaitOver(watch, next - 1));
    CHECK(!UnderwaterShortcutRetryDue(watch, next - 1, botX + 20.0f, botY, botZ, goalX, goalY, goalZ));
    CHECK(UnderwaterShortcutWaitOver(watch, next));
    CHECK(!UnderwaterShortcutRetryDue(watch, next, botX, botY, botZ, goalX, goalY, goalZ));
    CHECK(!UnderwaterShortcutRetryDue(watch, next, botX + 5.0f, botY, botZ, goalX + 5.0f, goalY, goalZ));
    CHECK(UnderwaterShortcutRetryDue(watch, next, botX + 5.01f, botY, botZ, goalX, goalY, goalZ));
    CHECK(UnderwaterShortcutRetryDue(watch, next, botX, botY, botZ, goalX, goalY + 5.01f, goalZ));
    CHECK(!UnderwaterShortcutRetryDue(watch, next - 1, botX, botY, botZ, goalX + 10.0f, goalY, goalZ));
}

int main()
{
    TestRecordedDetour();
    TestGuards();
    TestEdgeBand();
    TestSearchPlaces();
    TestAttemptBudgetAndRetry();
}
