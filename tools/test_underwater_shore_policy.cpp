// SPDX-License-Identifier: GPL-2.0-or-later
// A follower below water in a dungeon climbs out to the dry side when the path round by the floor is far longer:
// ai/playerbot/policy/move/UnderwaterShorePolicy.h. The positions are the recorded Blackfathom Deeps detour and the
// live climb-out.
//
// Build and run:
//   g++ -std=c++17 tools/test_underwater_shore_policy.cpp -o /tmp/test_underwater_shore_policy
//   /tmp/test_underwater_shore_policy

#include "../ai/playerbot/policy/move/UnderwaterShorePolicy.h"
#include "../ai/playerbot/policy/move/OwnerShorePolicy.h"
#include "../ai/playerbot/policy/move/RunSwimFollowPolicy.h"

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
    CHECK(tankLoop > 2.0f * tankStraight);
    CHECK(UnderwaterShortcutWanted(true, true, false, false, tankStraight, tankLoop));
    float const rogueStraight = Distance(-700, -74, -39, -716, -83, -29);
    CHECK(rogueStraight > 20.0f && rogueStraight < 21.0f);
    CHECK(UnderwaterShortcutWanted(true, true, false, false, rogueStraight, tankLoop));
    // Already on the loop (live 28 December): (-724,-55,-37) to the dry side is 30.2 yd straight, 62.0 yd on foot.
    float const loopStraight = Distance(-724, -55, -37, -716, -83, -29);
    CHECK(loopStraight > 30.0f && loopStraight < 30.4f);
    CHECK(UnderwaterShortcutWanted(true, true, false, false, loopStraight, 62.0f));
    // Live t=665: the priest at (-709,-40,-30) on the loop, dry members at (-716,-83,-29), 43.6 yd straight.
    float const liveStraight = Distance(-709, -40, -30, -716, -83, -29);
    CHECK(liveStraight > 43.0f && liveStraight < 44.0f);
    CHECK(UnderwaterShortcutWanted(true, true, false, false, liveStraight, 170.9f));
    // Limits: up to 60 yd straight, and the way on foot more than twice as long.
    CHECK(UnderwaterShortcutWanted(true, true, false, false, 59.9f, 200.0f));
    CHECK(UnderwaterShortcutWanted(true, true, false, false, 60.0f, 200.0f));
    CHECK(!UnderwaterShortcutWanted(true, true, false, false, 60.1f, 500.0f));
    CHECK(!UnderwaterShortcutWanted(true, true, false, false, 40.0f, 80.0f));
    CHECK(UnderwaterShortcutWanted(true, true, false, false, 40.0f, 80.1f));
}

static void TestGuards()
{
    float const straight = 20.47f, path = 168.9f;
    CHECK(!UnderwaterShortcutWanted(false, true, false, false, straight, path));   // not a real player's follower
    CHECK(!UnderwaterShortcutWanted(true, false, false, false, straight, path));   // not under water
    CHECK(!UnderwaterShortcutWanted(true, true, true, false, straight, path));     // in combat
    CHECK(!UnderwaterShortcutWanted(true, true, false, true, straight, path));     // a bot-led run
    CHECK(!UnderwaterShortcutWanted(true, true, false, false, 60.1f, 500.0f));     // straight way over 60 yd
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
    // The floor path is read once and no edge is tried when the path is not over twice as long.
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
    CHECK(kUnderwaterShortcutProbeMs == 3000);
    CHECK(!UnderwaterShortcutWaitOver(watch, next - 1));
    CHECK(!UnderwaterShortcutRetryDue(watch, next - 1, botX + 20.0f, botY, botZ, goalX, goalY, goalZ));
    CHECK(UnderwaterShortcutWaitOver(watch, next));
    CHECK(!UnderwaterShortcutRetryDue(watch, next, botX, botY, botZ, goalX, goalY, goalZ));
    CHECK(!UnderwaterShortcutRetryDue(watch, next, botX + 5.0f, botY, botZ, goalX + 5.0f, goalY, goalZ));
    CHECK(UnderwaterShortcutRetryDue(watch, next, botX + 5.01f, botY, botZ, goalX, goalY, goalZ));
    CHECK(UnderwaterShortcutRetryDue(watch, next, botX, botY, botZ, goalX, goalY + 5.01f, goalZ));
    CHECK(!UnderwaterShortcutRetryDue(watch, next - 1, botX, botY, botZ, goalX + 10.0f, goalY, goalZ));
}

static void TestClimbHold()
{
    CHECK(kUnderwaterShortcutClimbMs == 10000);
    CHECK(UnderwaterShortcutClimbRunning(7, 7, false, 1000, 1000));
    CHECK(UnderwaterShortcutClimbRunning(7, 7, false, 1000, 10999));
    CHECK(!UnderwaterShortcutClimbRunning(7, 7, false, 1000, 11000));
    CHECK(!UnderwaterShortcutClimbRunning(7, 8, false, 1000, 2000));
    CHECK(!UnderwaterShortcutClimbRunning(7, 7, true, 1000, 2000));
    CHECK(!UnderwaterShortcutClimbRunning(0, 0, false, 1000, 2000));
    // Recorded live climb-out at t=679.5 s: held for the ten-second cap.
    CHECK(UnderwaterShortcutClimbRunning(7, 7, false, 679549, 679549 + 2000));
    CHECK(UnderwaterShortcutClimbRunning(7, 7, false, 679549, 689548));
    CHECK(!UnderwaterShortcutClimbRunning(7, 7, false, 679549, 689549));
}

static void TestTrackedBlackfathomExit()
{
    FollowTrailPoint const wet{-718.5f, -86.3f, -33.6f};
    FollowTrailPoint const dry{-716.0f, -83.0f, -29.0f};
    FollowTrailPoint const bot{-704.0f, -78.0f, -38.0f};
    FollowTrailPoint const onLoop{-691.0f, -58.0f, -37.0f};
    FollowTrailPoint const firstSlot{-705.9f, -79.4f, -39.1f};
    FollowTrailPoint const secondSlot{-692.8f, -82.7f, -36.5f};
    TrackedShoreExit trail;
    // Both formation orders ran while the player was still swimming.
    trail.Record(wet, true, 4000);
    CHECK(!trail.Nearby(firstSlot, wet));
    trail.Record(wet, true, 6900);
    CHECK(!trail.Nearby(secondSlot, wet));
    CHECK(!trail.Try(true, 6900));

    // The trace gives the bot's submerged goal. Use it as a nearby wet sample for this fixture.
    trail.Record(wet, true, 10500);
    CHECK(!trail.Try(true, 10500));
    trail.Record(dry, false, 10900);
    CHECK(trail.Nearby(bot, dry));
    CHECK(trail.Nearby(onLoop, dry));
    CHECK(trail.Try(true, 10900));
    CHECK(!trail.Try(true, 11000));    // Add all loot.
    CHECK(!trail.Try(true, 11300));    // Failed follow.
    CHECK(trail.Try(true, 12500));     // Follow aimed back underwater: one look a second.
    CHECK(trail.Try(true, 14500));     // Free move range rescue can retry if the spline was interrupted.
    CHECK(!trail.Try(false, 17500));   // A dry follower never probes.

    FollowTrailPoint const rise{wet.x, wet.y, -30.77f};
    float const shore = trail.Distance(bot, wet) + trail.Distance(wet, rise) + trail.Distance(rise, dry);
    CHECK(shore < 30.0f && 120.0f > 2.0f * shore);
    // Live, 28 December: 3 s after the exit the player stood at (-731,-100), then at (-738,-104).
    CHECK(trail.Nearby(bot, {-731.0f, -100.0f, -30.0f}));
    CHECK(trail.Nearby({-694.0f, -63.0f, -37.0f}, {-738.0f, -104.0f, -30.0f}));
    CHECK(!trail.Nearby(bot, {-778.0f, -106.0f, -33.0f})); // The player has moved far on.
    CHECK(!trail.Nearby({-655.0f, -83.0f, -29.0f}, dry));
    CHECK(!trail.Try(true, 28500));   // The swim is too old.
    trail.Record(wet, true, 30000);   // The player went back into the water.
    CHECK(!trail.Nearby(bot, wet));
    // Measured on 28 December: up to x -714 the ground lies 8 yd under the surface, the shore begins at -716.
    TrackedShoreExit steep;
    steep.Record({-706.0f, -81.9f, -32.3f}, true, 1000);
    steep.RecordAir({-710.0f, -82.5f, -30.9f}, 1500);
    steep.RecordAir({-714.0f, -83.0f, -29.5f}, 2000);
    CHECK(!steep.firstDry && steep.overWater && steep.overWater->x == -714.0f);
    steep.Record({-717.0f, -86.0f, -29.8f}, false, 2500);
    CHECK(steep.firstDry && steep.Try(true, 2600));
    steep.RecordAir({-731.0f, -100.0f, -20.0f}, 2700);
    CHECK(steep.overWater->x == -714.0f);
    steep.Record({-706.0f, -81.9f, -32.3f}, true, 9000);
    CHECK(!steep.overWater && !steep.firstDry);
    trail.Record(dry, false, 33100);  // Too late to be the crossing of that swim.
    CHECK(!trail.Try(true, 33100));
    CHECK(!TrackedShoreExit{}.Try(true, 31100));
}

static void TestTrackedBlackfathomEntry()
{
    FollowTrailPoint const shore{-741.4f, -103.5f, -29.8f};
    FollowTrailPoint const entry{-745.9f, -107.1f, -31.6f};
    FollowTrailPoint const player{-753.0f, -112.0f, -36.0f};
    FollowTrailPoint const tank{-742.2f, -104.6f, -29.3f};
    TrackedShoreEntry trail;
    trail.Record(shore, false, 600077);
    CHECK(!trail.Try(600077));
    trail.Record(entry, true, 601079);
    trail.Record(player, true, 603168);
    CHECK(trail.lastDry && trail.lastDry->x == shore.x);
    CHECK(trail.firstWet && trail.firstWet->x == entry.x);
    CHECK(trail.Nearby(tank, player));
    CHECK(!trail.Nearby({-698.0f, -21.0f, -36.0f}, player));
    CHECK(trail.Try(603168));
    CHECK(!trail.Try(604167));
    CHECK(trail.Try(604168));
    CHECK(!trail.Try(618077));
    trail.Record(shore, false, 620000);
    trail.Record(player, true, 623001);
    CHECK(!trail.firstWet);
    trail.Record(shore, false, 624000);
    trail.Record({-780.0f, -112.0f, -36.0f}, true, 624500);
    CHECK(!trail.firstWet);
    CHECK(TrackedShoreEntry::SafeDrop(shore.z, -31.77f));
    CHECK(TrackedShoreEntry::SafeDrop(-17.0f, -31.0f));
    CHECK(!TrackedShoreEntry::SafeDrop(-16.99f, -31.0f));
    CHECK(!TrackedShoreEntry::SafeDrop(-32.0f, -31.0f));
}

static void TestA2FirstSeconds()
{
    FollowTrailPoint const edge{-743.5f, -105.1f, -30.3f};
    FollowTrailPoint const entering{-744.5f, -106.1f, -31.8f};
    FollowTrailPoint const firstRefusal{-747.9f, -108.4f, -32.8f};
    FollowTrailPoint const goal{-753.0f, -112.0f, -36.0f};
    TrackedShoreEntry trail;
    trail.Record(edge, false, 900);
    trail.Record(entering, true, 990);
    CHECK(!trail.PastEdge(entering));
    CHECK(!trail.PastEdge({edge.x + 4.0f, edge.y, edge.z}));
    CHECK(trail.Try(990, false));
    CHECK(trail.Early(1000, edge) && trail.PastEdge(firstRefusal));
    CHECK(trail.Try(1000, true));
    CHECK(!trail.Try(1100, true));
    CHECK(trail.Early(1100, {-748.4f, -102.8f, -29.5f}));
    CHECK(trail.Early(1500, {-746.5f, -106.0f, -29.5f}));
    CHECK(trail.Early(2000, {-746.4f, -99.3f, -30.2f}));
    CHECK(trail.Early(3300, {-744.8f, -93.6f, -33.0f}));
    CHECK(trail.Early(3800, edge));
    CHECK(trail.Early(5989, {edge.x + 20.0f, edge.y, edge.z}));
    CHECK(!trail.Early(5989, {edge.x + 20.1f, edge.y, edge.z}));
    CHECK(!trail.Early(5990, edge));
    CHECK(TrackedShoreEntry::WalkLengthAllowed(25.0f));
    CHECK(!TrackedShoreEntry::WalkLengthAllowed(25.01f));

    constexpr float waterLevel = -31.77f;
    CHECK(TrackedShoreEntry::DryFloor(edge.z, waterLevel));
    CHECK(TrackedShoreEntry::DryFloor(waterLevel, waterLevel));
    CHECK(TrackedShoreEntry::DryFloor(edge.z, std::nullopt));
    FollowTrailPoint const floodedFloor{-752.9f, -102.7f, -37.8f};
    CHECK(!TrackedShoreEntry::DryFloor(floodedFloor.z, waterLevel));
    if (TrackedShoreEntry::DryFloor(floodedFloor.z, waterLevel))
        trail.Record(floodedFloor, false, 13800);
    trail.Record(goal, true, 13810);
    CHECK(trail.lastDry && trail.lastDry->z == edge.z);
}

static void TestStalledRunSwim()
{
    // The recorded lead ascent and first dry point after the fight at step 205.
    RunFollowTrail trail;
    trail.Note(3450000, ApproachPoint{-310.8f, -24.0f, -69.4f}, true);
    trail.Note(3450501, ApproachPoint{-310.8f, -24.0f, -68.0f}, true);
    trail.Note(3451001, ApproachPoint{-310.8f, -24.0f, -65.6f}, true);
    trail.Note(3451500, ApproachPoint{-310.8f, -24.0f, -63.3f}, true);
    trail.Note(3452000, ApproachPoint{-310.8f, -24.0f, -60.9f}, true);
    trail.Note(3452500, ApproachPoint{-310.8f, -24.0f, -59.5f}, true);
    trail.Note(3453000, ApproachPoint{-312.5f, -23.8f, -59.0f}, true);
    ApproachPoint const bank{-313.3f, -23.7f, -58.8f};
    trail.Note(3453500, bank, false);
    ApproachPoint const priest{-318.1f, -17.0f, -69.4f};
    FollowTrailPoint const start{priest.x, priest.y, priest.z};
    RunSwimFollowWatch watch, closing;
    constexpr std::uint32_t bankMs = 3453500;
    constexpr std::uint32_t stalledMs = bankMs + 4000;
    for (auto now = bankMs; now <= stalledMs; now += 1000)
    {
        trail.Note(now, bank, false);
        watch.Observe(now, priest, bank);
        auto closer = priest;
        closer.z += 0.002f * (now - bankMs);
        closing.Observe(now, closer, bank);
        CHECK(watch.Ready(now, false) == (now == stalledMs));
        CHECK(!closing.Ready(now, false));
        CHECK(!watch.Ready(now, true));
    }
    CHECK(RunSwimTrailFresh(trail, stalledMs));
    auto const clear = [](FollowTrailPoint const&) { return true; };
    auto const route = RunSwimFollowRoute(trail, stalledMs, start, clear);
    CHECK(!route.empty());
    CHECK(route.front().z == -69.4f);
    CHECK(route.back().x == bank.x && route.back().y == bank.y && route.back().z == bank.z);
    float length = 0.0f;
    auto from = start;
    for (auto const& to : route)
    {
        length += OwnerShoreTrail::Distance(from, to);
        from = to;
    }
    CHECK(length <= kRunSwimFollowYd);
    auto const arrivalMs = stalledMs + static_cast<std::uint32_t>(std::ceil(1000.0f * length / 4.7f));
    watch.firstAttempt = stalledMs;
    CHECK(watch.HoldBring(stalledMs, true));
    CHECK(watch.HoldBring(arrivalMs, true));
    CHECK(arrivalMs - bankMs < 20000);
    CHECK(!watch.HoldBring(stalledMs + 12000, true));

    auto const aroundRock = RunSwimFollowRoute(trail, stalledMs, start,
        [](FollowTrailPoint const& p) { return p.z > -69.4f; });
    CHECK(!aroundRock.empty() && aroundRock.front().z == -68.0f);
    CHECK(RunSwimFollowRoute(trail, stalledMs, start, [](FollowTrailPoint const&) { return false; }).empty());
    CHECK(RunSwimFollowRoute(trail, stalledMs, {-340.0f, -23.7f, -69.4f}, clear).empty());
    trail.Note(stalledMs + 500, std::nullopt, false);
    trail.Note(stalledMs + 1000, bank, false);
    CHECK(RunSwimFollowRoute(trail, stalledMs + 1000, start, clear).empty());
}

int main()
{
    TestRecordedDetour();
    TestGuards();
    TestEdgeBand();
    TestSearchPlaces();
    TestAttemptBudgetAndRetry();
    TestClimbHold();
    TestTrackedBlackfathomExit();
    TestTrackedBlackfathomEntry();
    TestA2FirstSeconds();
    TestStalledRunSwim();
}
