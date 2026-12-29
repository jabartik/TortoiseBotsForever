#include "../ai/playerbot/policy/move/RunFollowTrailPolicy.h"
#include "../ai/playerbot/policy/combat/RunnerLiquidPolicy.h"
#include "../ai/playerbot/DungeonFollowStallPolicy.h"
#include "../runtime/RunTraceRecords.h"

#include <array>
#include <cstdlib>
#include <iostream>
#include <string_view>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Check failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

namespace
{
// Half-second lead positions from the entrance descent.
constexpr std::array<ai::ApproachPoint, 20> slope{{
    {-5914.0f, -977.2f, 63.4f}, {-5913.4f, -978.1f, 61.8f}, {-5912.4f, -979.7f, 58.9f},
    {-5911.3f, -981.3f, 56.0f}, {-5910.2f, -982.9f, 53.1f}, {-5909.1f, -984.5f, 50.2f},
    {-5908.0f, -986.1f, 47.2f}, {-5907.0f, -987.7f, 44.4f}, {-5905.9f, -989.4f, 41.4f},
    {-5904.8f, -991.0f, 38.5f}, {-5903.8f, -992.6f, 35.6f}, {-5902.7f, -994.2f, 32.7f},
    {-5901.6f, -995.8f, 29.8f}, {-5900.5f, -997.4f, 26.9f}, {-5899.4f, -999.0f, 23.9f},
    {-5898.4f, -1000.6f, 21.0f}, {-5897.3f, -1002.2f, 18.1f}, {-5896.2f, -1003.9f, 15.2f},
    {-5895.1f, -1005.5f, 12.3f}, {-5894.6f, -1006.3f, 10.8f}
}};
constexpr std::array<ai::ApproachPoint, 4> stalled{{
    {-5904.0f, -989.0f, 43.1f}, {-5908.0f, -989.0f, 46.1f},
    {-5905.0f, -988.0f, 45.1f}, {-5909.0f, -990.0f, 44.7f}
}};
constexpr auto safe = [](ai::ApproachPoint const&) { return true; };
constexpr auto clear = [](ai::ApproachPoint const& from, ai::ApproachPoint const& to)
{
    return std::fabs(from.z - to.z) <= 2.5f;
};
constexpr auto noFloor = [](ai::ApproachPoint const&) { return false; };
constexpr std::uint32_t now = 15500;

void TestRecordedEntranceDescent()
{
    struct Frame
    {
        ai::ApproachPoint point;
        std::uint32_t atMs;
    };
    constexpr std::array<Frame, 20> frames{{
        {{-5914.0f, -977.2f, 63.4f}, 5500}, {{-5913.0f, -978.7f, 60.7f}, 6000},
        {{-5911.9f, -980.3f, 57.8f}, 6500}, {{-5910.9f, -981.9f, 54.9f}, 7001},
        {{-5909.8f, -983.5f, 52.0f}, 7500}, {{-5908.7f, -985.1f, 49.1f}, 8000},
        {{-5907.6f, -986.7f, 46.1f}, 8500}, {{-5906.6f, -988.4f, 43.2f}, 9000},
        {{-5905.5f, -990.0f, 40.3f}, 9500}, {{-5904.4f, -991.6f, 37.4f}, 10000},
        {{-5903.3f, -993.2f, 34.5f}, 10500}, {{-5902.2f, -994.8f, 31.5f}, 11000},
        {{-5901.2f, -996.4f, 28.7f}, 11500}, {{-5900.1f, -998.0f, 25.7f}, 12000},
        {{-5899.0f, -999.7f, 22.8f}, 12501}, {{-5898.0f, -1001.3f, 19.9f}, 13000},
        {{-5896.9f, -1002.9f, 17.0f}, 13500}, {{-5895.8f, -1004.5f, 14.1f}, 14001},
        {{-5894.7f, -1006.1f, 11.2f}, 14500}, {{-5894.6f, -1006.3f, 10.8f}, 15000},
    }};
    constexpr std::array<ai::ApproachPoint, 3> starts{{
        {-5905.3f, -987.6f, 46.1f}, {-5903.9f, -988.6f, 43.6f}, {-5905.5f, -987.7f, 46.1f},
    }};
    constexpr ai::ApproachPoint lead{-5837.5f, -1043.4f, 12.9f};
    auto const landing = [](ai::ApproachPoint const& p) { return std::fabs(p.z - 10.8f) <= 2.5f; };
    ai::RunFollowTrail trail;
    for (auto const& frame : frames)
        trail.NoteFoot(frame.atMs, frame.point);
    trail.NoteFoot(100000, lead);

    for (auto const& start : starts)
    {
        auto const join = ai::FindRunFollowJoin(trail, 100000, start);
        CHECK(join && join->distance > 2.0f && join->distance < 3.0f);
        CHECK(std::fabs(join->point.z - start.z) < 1.0f);
        auto const route = ai::RunFollowGroundRoute(trail, 100000, start, lead, safe, clear, landing);
        CHECK(route.size() > 2);
        CHECK(ai::RunFollowDistance(route.back(), frames[18].point) < 0.01f);
        CHECK(ai::RunFollowDistance(start, lead) - ai::RunFollowDistance(route.back(), lead) > 20.0f);
        float yards = 0.0f;
        for (std::size_t i = 1; i < route.size(); ++i)
            yards += ai::RunFollowDistance(route[i - 1], route[i]);
        CHECK(yards > 40.0f && yards < 44.0f);
    }
}

void TestUnevenEntranceDescent()
{
    constexpr std::array<ai::ApproachPoint, 19> descent{{
        {-5913.8f, -977.5f, 62.8f}, {-5912.7f, -979.2f, 59.8f}, {-5911.6f, -980.8f, 57.0f},
        {-5910.6f, -982.4f, 54.1f}, {-5909.5f, -984.0f, 51.1f}, {-5908.4f, -985.6f, 48.2f},
        {-5907.3f, -987.2f, 45.3f}, {-5906.3f, -988.8f, 42.4f}, {-5905.2f, -990.4f, 39.5f},
        {-5904.1f, -992.0f, 36.6f}, {-5903.0f, -993.7f, 33.6f}, {-5902.0f, -995.3f, 30.7f},
        {-5900.9f, -996.9f, 27.8f}, {-5899.8f, -998.5f, 24.9f}, {-5898.7f, -1000.1f, 22.0f},
        {-5897.7f, -1001.7f, 19.1f}, {-5896.6f, -1003.3f, 16.1f}, {-5895.5f, -1004.9f, 13.3f},
        {-5894.6f, -1006.3f, 10.8f}
    }};
    ai::RunFollowTrail trail, legacy;
    auto const note = [&](std::uint32_t atMs, ai::ApproachPoint p)
    {
        trail.NoteFoot(atMs, p);
        legacy.NoteFoot(atMs, p, false);
    };
    note(14500, descent.front());
    for (std::size_t i = 1; i < descent.size(); ++i)
    {
        auto const& from = descent[i - 1];
        auto const& to = descent[i];
        std::uint32_t const begin = 14500 + static_cast<std::uint32_t>(i - 1) * 500;
        for (std::uint32_t offset : {50u, 100u, 400u, 500u})
        {
            if (begin == 22500 && offset == 400)
                continue;
            // One late position update catches up by 2.1 yd in 100 ms.
            std::uint32_t const positionMs = begin == 21000 && offset == 400 ? 200 : offset;
            float const t = positionMs / 500.0f;
            note(begin + offset, {from.x + t * (to.x - from.x), from.y + t * (to.y - from.y),
                from.z + t * (to.z - from.z)});
        }
    }
    ai::ApproachPoint const resumed{-5894.2f, -1006.6f, 10.8f};
    ai::ApproachPoint const landing{-5892.5f, -1008.2f, 10.8f};
    for (std::uint32_t atMs = 24500; atMs <= 25300; atMs += 200)
        trail.NoteFoot(atMs, descent.back(), true, ai::RunFollowFootRead::Standing);
    note(25500, resumed);
    note(26000, landing);
    auto const floor = [](ai::ApproachPoint const& p) { return p.z == 10.8f; };
    auto const afterRest = [&](ai::ApproachPoint const& p) { return ai::RunFollowDistance(p, landing) < 0.1f; };
    constexpr ai::ApproachPoint lead{-5874.5f, -1025.3f, 10.8f};
    for (ai::ApproachPoint const& start : {ai::ApproachPoint{-5912.9f, -982.3f, 59.6f},
                                        ai::ApproachPoint{-5900.6f, -997.3f, 27.1f}})
    {
        CHECK(ai::FindRunFollowJoin(legacy, 31300, start));
        CHECK(!ai::RunFollowRequiresFoot(legacy, 31300, start, true, true, noFloor));
        CHECK(ai::RunFollowGroundRoute(legacy, 31300, start, lead, safe, clear, floor).empty());
        CHECK(ai::RunFollowGroundRoute(trail, 31300, start, lead, safe, clear, floor).size() > 2);
        CHECK(ai::RunFollowGroundRoute(trail, 31300, start, lead, safe, clear, afterRest).size() > 2);
    }

    ai::ApproachPoint const start{-5907.1f, -981.1f, 57.1f};
    auto const join = ai::FindRunFollowJoin(trail, 27300, start);
    CHECK(join && join->distance > 4.0f && join->distance < 6.0f);
    CHECK(!ai::FindRunFollowJoin(legacy, 27300, start));
    CHECK(ai::RunFollowGroundRoute(trail, 27300, start, lead, safe, clear, floor).size() > 2);
}

void TestTrailKeepsTheFootOfTheSlope()
{
    using ai::RunFollowFootRead;
    constexpr ai::ApproachPoint beforeStepEnd{-5896.7f, -1003.1f, 16.6f};
    constexpr ai::ApproachPoint stepEnd{-5895.8f, -1004.5f, 14.1f};
    constexpr ai::ApproachPoint belowStepEnd{-5894.8f, -1006.0f, 11.3f};
    constexpr ai::ApproachPoint foot{-5894.6f, -1006.3f, 10.8f};
    constexpr ai::ApproachPoint nextLeg{-5890.6f, -1012.3f, 10.8f};
    ai::RunFollowTrail trail;
    auto const walk = [&](std::uint32_t begin, std::uint32_t duration, ai::ApproachPoint const& from,
                          ai::ApproachPoint const& to)
    {
        for (std::uint32_t offset : {50u, 100u, duration - 100u, duration})
        {
            if (begin + offset == 14400)
            {
                trail.NoteFoot(14400, std::nullopt);
                continue;
            }
            float const t = static_cast<float>(offset) / duration;
            trail.NoteFoot(begin + offset, ai::ApproachPoint{from.x + t * (to.x - from.x),
                from.y + t * (to.y - from.y), from.z + t * (to.z - from.z)});
        }
    };
    trail.NoteFoot(5000, slope.front());
    for (std::size_t i = 1; i <= 16; ++i)
        walk(5000 + 500 * static_cast<std::uint32_t>(i - 1), 500, slope[i - 1], slope[i]);
    walk(13000, 600, slope[16], beforeStepEnd);
    walk(13600, 400, beforeStepEnd, stepEnd);
    walk(14000, 500, stepEnd, belowStepEnd);
    trail.NoteFoot(15000, foot, true, RunFollowFootRead::Standing);
    CHECK(trail.samples.back().linked && ai::RunFollowDistance(trail.samples.back().point, foot) == 0.0f);
    CHECK(!trail.samples.back().rested);

    constexpr std::array<ai::ApproachPoint, 2> starts{{
        {-5909.6f, -982.5f, 57.0f}, {-5900.6f, -997.3f, 27.1f}
    }};
    for (auto const& start : starts)
    {
        auto const route = ai::RunFollowGroundRoute(trail, 15000, start, foot, safe, clear, noFloor);
        CHECK(route.size() > 2 && ai::RunFollowDistance(route.back(), foot) <= 1.5f);
    }

    for (std::uint32_t atMs = 15200; atMs <= 17000; atMs += 200)
    {
        trail.NoteFoot(atMs, foot, true, RunFollowFootRead::Standing);
        CHECK(trail.samples.back().rested == (atMs >= 16000));
    }
    ai::ApproachPoint const midway{-5892.6f, -1009.3f, 10.8f};
    walk(17000, 500, foot, midway);
    walk(17500, 500, midway, nextLeg);
    for (auto const& start : starts)
    {
        auto const route = ai::RunFollowGroundRoute(trail, 18000, start, nextLeg, safe, clear, noFloor);
        CHECK(route.size() > 2 && ai::RunFollowDistance(route.back(), foot) == 0.0f);
    }
}

void TestShallowEntrancePool()
{
    using ai::RunFollowFootRead;
    using ai::RunFollowLiquid;
    constexpr ai::ApproachPoint start{-5907.3f, -980.7f, 57.8f};
    constexpr ai::ApproachPoint lip{-5895.2f, -1005.4f, 12.4f};
    constexpr ai::ApproachPoint surface{-5894.6f, -1006.3f, 10.8f};
    constexpr ai::ApproachPoint across{-5870.1f, -1029.5f, 10.8f};
    constexpr ai::ApproachPoint shore{-5855.0f, -1038.6f, 12.7f};
    constexpr float bed = 8.1f;
    constexpr std::array<ai::ApproachPoint, 19> descent{{
        {-5913.8f, -977.5f, 62.9f}, {-5912.7f, -979.1f, 59.9f}, {-5911.8f, -980.4f, 57.6f},
        {-5911.7f, -980.7f, 57.1f}, {-5910.6f, -982.3f, 54.1f}, {-5909.5f, -983.9f, 51.2f},
        {-5908.4f, -985.5f, 48.3f}, {-5907.4f, -987.1f, 45.4f}, {-5906.3f, -988.8f, 42.5f},
        {-5905.2f, -990.4f, 39.6f}, {-5904.1f, -992.0f, 36.7f}, {-5903.1f, -993.6f, 33.8f},
        {-5902.0f, -995.2f, 30.8f}, {-5900.9f, -996.8f, 27.9f}, {-5899.8f, -998.4f, 25.0f},
        {-5898.8f, -1000.1f, 22.1f}, {-5897.7f, -1001.7f, 19.2f}, {-5896.6f, -1003.3f, 16.2f},
        {-5895.5f, -1004.9f, 13.4f}
    }};
    constexpr std::array<ai::ApproachPoint, 8> exit{{
        {-5868.5f, -1031.0f, 11.5f}, {-5866.8f, -1032.6f, 12.0f}, {-5865.1f, -1034.2f, 12.0f},
        {-5863.4f, -1035.9f, 12.0f}, {-5861.5f, -1037.0f, 12.1f}, {-5859.2f, -1037.6f, 12.3f},
        {-5856.9f, -1038.3f, 12.6f}, shore
    }};
    ai::RunFollowTrail dry;
    for (std::size_t i = 0; i < descent.size(); ++i)
    {
        std::uint32_t const offset = i >= 3 ? 500u : 0u;
        dry.NoteFoot(14500 + 500 * static_cast<std::uint32_t>(i) + offset, descent[i]);
    }
    dry.NoteFoot(24200, lip);
    CHECK(ai::RunFollowGroundRoute(dry, 27290, start, across, safe, clear, noFloor).empty());

    auto const replay = [&](bool water, float floor, bool dive)
    {
        auto trail = dry;
        // Use the measured surface endpoints over the full gap in the foot trail.
        for (std::uint32_t i = 0; i <= 24; ++i)
        {
            float const t = i / 24.0f;
            ai::ApproachPoint const point{surface.x + t * (across.x - surface.x),
                surface.y + t * (across.y - surface.y), surface.z - (dive && i == 0 ? 2.1f : 0.0f)};
            auto const liquid = ai::RunFollowLiquidOf(0x02, point.z, surface.z, floor, water);
            trail.NoteFoot(24500 + 500 * i, point, true, RunFollowFootRead::Moving, liquid);
        }
        for (std::size_t i = 0; i < exit.size(); ++i)
            trail.NoteFoot(37000 + 500 * static_cast<std::uint32_t>(i), exit[i]);
        return trail;
    };
    auto const wet = replay(true, bed, false);
    CHECK(ai::RunFollowDistance(wet.samples.back().point, shore) < 1.5f);
    for (std::size_t i = 1; i < wet.samples.size(); ++i)
        CHECK(ai::RunFollowFootLink(40500, wet.samples[i - 1], wet.samples[i], true));
    auto const dryFloorOnly = [&](ai::ApproachPoint const& p)
    {
        CHECK(p.z != surface.z);
        return false;
    };
    auto const route = ai::RunFollowGroundRoute(wet, 40500, start, shore, safe, clear, dryFloorOnly);
    CHECK(route.size() > 2 && ai::RunFollowDistance(route.front(), start) == 0.0f);
    CHECK(route.back().z == surface.z && route.back().y < lip.y);

    auto const magma = replay(false, bed, false);
    auto const dive = replay(true, bed, true);
    auto const deep = replay(true, 0.0f, false);
    for (auto const* trail : {&magma, &dive, &deep})
    {
        ai::RunFollowRouteFailure failure;
        CHECK(ai::RunFollowGroundRoute(*trail, 40500, start, shore, safe, clear, noFloor, &failure).empty());
        CHECK(std::string_view(failure.reason) == "link");
    }
    auto const poolRefused = [&](ai::ApproachPoint const& p) { return p.y > surface.y; };
    CHECK(ai::RunFollowGroundRoute(wet, 40500, start, shore, poolRefused, clear, noFloor).empty());
}

void TestShallowWaterRest()
{
    using ai::RunFollowFootRead;
    using ai::RunFollowLiquid;
    ai::RunFollowTrail trail;
    constexpr ai::ApproachPoint start{0.0f, 0.0f, 2.0f}, water{9.0f, 0.0f, 0.0f};
    trail.NoteFoot(0, start);
    trail.NoteFoot(500, ai::ApproachPoint{3.0f, 0.0f, 1.0f});
    trail.NoteFoot(1000, ai::ApproachPoint{6.0f, 0.0f, 1.0f});
    auto const rest = [&](std::uint32_t t)
    {
        trail.NoteFoot(t, water, true, RunFollowFootRead::Standing, RunFollowLiquid::Shallow);
    };
    rest(1500);
    CHECK(ai::RunFollowGroundRoute(trail, 1500, start, water, safe, clear, noFloor).empty());
    rest(2499);
    CHECK(ai::RunFollowGroundRoute(trail, 2499, start, water, safe, clear, noFloor).empty());
    rest(2500);
    auto const route = ai::RunFollowGroundRoute(trail, 2500, start, water, safe, clear, noFloor);
    CHECK(route.size() == 4 && ai::RunFollowDistance(route.back(), water) == 0.0f);

    CHECK(ai::RunFollowLiquidOf(0, 0.0f, 0.0f, 0.0f, false) == RunFollowLiquid::Dry);
    CHECK(ai::RunFollowLiquidOf(0x11, 4.0f, 0.0f, -7.0f, false) == RunFollowLiquid::Dry);
    CHECK(ai::RunFollowLiquidOf(0x14, 0.0f, 2.0f, 0.0f, true) == RunFollowLiquid::Shallow);
    CHECK(ai::RunFollowLiquidOf(0x18, -0.01f, 2.0f, -0.5f, true) == RunFollowLiquid::Refused);
    // Measured in the map file along the lead's way: surface 12.03, he swims at 10.8, the ground is 4.54 to 9.65.
    for (float bed : {6.85f, 6.09f, 4.96f, 4.54f, 5.51f, 7.09f, 8.06f, 8.94f, 9.65f})
        CHECK(ai::RunFollowLiquidOf(0x02, 10.8f, 12.03f, bed, true) == RunFollowLiquid::Shallow);
    CHECK(ai::RunFollowLiquidOf(0x02, 10.8f, 12.03f, 1.9f, true) == RunFollowLiquid::Refused);
    CHECK(ai::RunFollowLiquidOf(0x02, 8.9f, 12.03f, 4.54f, true) == RunFollowLiquid::Refused);
}

void TestMealKeepsTrailLinked()
{
    using ai::RunFollowFootRead;
    constexpr ai::ApproachPoint start{0.0f, 0.0f, 0.0f}, meal{4.0f, 0.0f, 0.0f}, lead{8.0f, 0.0f, 0.0f};
    ai::RunFollowTrail trail;
    trail.NoteFoot(0, start);
    trail.NoteFoot(500, ai::ApproachPoint{2.0f, 0.0f, 0.0f});
    trail.NoteFoot(1000, meal, true, RunFollowFootRead::Sitting);
    trail.NoteFoot(1999, meal, true, RunFollowFootRead::Sitting);
    CHECK(!trail.samples.back().rested);
    trail.NoteFoot(2000, meal, true, RunFollowFootRead::Sitting);
    CHECK(trail.samples.back().rested);
    for (std::uint32_t atMs = 2500; atMs <= 21000; atMs += 500)
        trail.NoteFoot(atMs, meal, true, RunFollowFootRead::Sitting);
    CHECK(trail.samples.size() == 3 && trail.samples.back().stoodAtMs == 21000u);

    auto interrupted = trail;
    interrupted.NoteFoot(21100, std::nullopt, true, RunFollowFootRead::Break);
    interrupted.NoteFoot(21200, ai::ApproachPoint{5.0f, 0.0f, 0.0f}, true, RunFollowFootRead::Sitting);
    CHECK(!interrupted.samples.back().linked);
    interrupted.NoteFoot(21500, lead);
    CHECK(interrupted.samples.back().linked);
    ai::RunFollowRouteFailure failure;
    CHECK(ai::RunFollowGroundRoute(interrupted, 21500, meal, lead, safe, clear, noFloor, &failure).empty());
    CHECK(std::string_view(failure.reason) == "link");

    trail.NoteFoot(21500, ai::ApproachPoint{6.0f, 0.0f, 0.0f});
    trail.NoteFoot(22000, lead);
    for (std::size_t i = 1; i < trail.samples.size(); ++i)
        CHECK(ai::RunFollowFootLink(22000, trail.samples[i - 1], trail.samples[i], trail.botsOnly));
    auto const toMeal = ai::RunFollowGroundRoute(trail, 22000, start, lead, safe, clear, noFloor);
    CHECK(toMeal.size() == 3 && ai::RunFollowDistance(toMeal.back(), meal) == 0.0f);
    auto const toLead = ai::RunFollowGroundRoute(trail, 22000, meal, lead, safe, clear, noFloor);
    CHECK(toLead.size() == 3 && ai::RunFollowDistance(toLead.back(), lead) == 0.0f);
}

void TestRestAfterDropRequiresFloorOrShallowWater()
{
    using ai::RunFollowFootRead;
    using ai::RunFollowLiquid;
    constexpr ai::ApproachPoint start{0.0f, 0.0f, 2.0f}, rest{4.0f, 0.0f, 0.0f}, lead{10.0f, 0.0f, 0.0f};
    ai::RunFollowTrail dry;
    dry.NoteFoot(0, start);
    dry.NoteFoot(500, ai::ApproachPoint{2.0f, 0.0f, 2.0f});
    auto wet = dry;
    for (std::uint32_t atMs : {1000u, 1500u, 2000u})
    {
        dry.NoteFoot(atMs, rest, true, RunFollowFootRead::Standing);
        wet.NoteFoot(atMs, rest, true, RunFollowFootRead::Sitting, RunFollowLiquid::Shallow);
    }

    CHECK(dry.samples.back().rested);
    CHECK(ai::RunFollowGroundRoute(dry, 2000, start, lead, safe, clear, noFloor).empty());
    auto const floorAtRest = [&](ai::ApproachPoint const& p) { return ai::RunFollowDistance(p, rest) == 0.0f; };
    auto const dryRoute = ai::RunFollowGroundRoute(dry, 2000, start, lead, safe, clear, floorAtRest);
    CHECK(dryRoute.size() == 3 && ai::RunFollowDistance(dryRoute.back(), rest) == 0.0f);
    auto const wetRoute = ai::RunFollowGroundRoute(wet, 2000, start, lead, safe, clear, noFloor);
    CHECK(wetRoute.size() == 3 && ai::RunFollowDistance(wetRoute.back(), rest) == 0.0f);
}

void TestFootRouteRefusals()
{
    constexpr ai::ApproachPoint start{1.0f, 1.0f, 0.0f}, lead{100.0f, 0.0f, 0.0f};
    ai::RunFollowRouteFailure failure;
    ai::RunFollowTrail trail;
    trail.NoteFoot(100, ai::ApproachPoint{0.0f, 0.0f, 0.0f});
    trail.NoteFoot(400, ai::ApproachPoint{2.0f, 0.0f, 0.0f});
    CHECK(ai::RunFollowGroundRoute(trail, 400, start, lead, safe, clear, noFloor, &failure).empty());
    CHECK(std::string_view(failure.reason) == "no-floor");

    auto teleported = trail;
    teleported.NoteFoot(500, ai::ApproachPoint{12.0f, 0.0f, 0.0f});
    CHECK(ai::RunFollowGroundRoute(teleported, 500, start, lead, safe, clear, noFloor, &failure).empty());
    CHECK(std::string_view(failure.reason) == "link");
    CHECK(failure.fromZ == 0.0f && failure.toZ == 0.0f && failure.gapYd == 10.0f && failure.gapMs == 100);

    auto charged = trail;
    charged.NoteFoot(450, std::nullopt, true, ai::RunFollowFootRead::Break);
    charged.NoteFoot(500, ai::ApproachPoint{3.0f, 0.0f, 0.0f});
    CHECK(ai::RunFollowGroundRoute(charged, 500, start, lead, safe, clear, noFloor, &failure).empty());
    CHECK(std::string_view(failure.reason) == "link" && failure.gapYd == 1.0f);

    for (std::uint32_t i = 2; i <= 43; ++i)
        trail.NoteFoot(100 + i * 300, ai::ApproachPoint{2.0f * i, 0.0f, 0.0f});
    CHECK(ai::RunFollowGroundRoute(trail, 13000, start, lead, safe, clear, noFloor, &failure).empty());
    CHECK(std::string_view(failure.reason) == "too-long");
}

void TestTrackLiquidHeight()
{
    constexpr std::uint32_t contact = 0x08 | 0x10;
    CHECK(!ai::LiquidPresentAtTrackHeight(contact, 12.0f, 46.1f));
    CHECK(ai::LiquidPresentAtTrackHeight(contact, 46.1f, 46.1f));
    CHECK(ai::LiquidPresentAtTrackHeight(0x01, 46.0f, 46.1f));
    CHECK(!ai::LiquidPresentAtTrackHeight(0, 46.1f, 46.1f));
}

void TestTrackStallSurvivesGapBetweenFollowActions()
{
    ai::DungeonFollowStallWatch watch;
    constexpr float x = -5903.9f, y = -988.6f, distance = 77.6f;
    CHECK(!watch.Observe(37323, x, y, distance, 4.0f, false));
    CHECK(!watch.Observe(38323, x, y, distance, 4.0f, false));
    CHECK(watch.Observe(39323, x, y, distance, 4.0f, false));
    CHECK(watch.Observe(42334, x, y, distance, 4.0f, false) && watch.WalkDue(42334));
    CHECK(watch.anchorMs == 42334 && watch.TrackStalled(42334));
    CHECK(watch.Observe(43334, x + 2.0f, y, distance, 4.0f, false));
    CHECK(!watch.TrackStalled(43334));
    CHECK(!watch.Observe(45500, x + 2.0f, y, distance, 4.0f, true));
    CHECK(!watch.TrackStalled(45500));
    watch.Reset();
    CHECK(watch.ArmFar(50000));
    CHECK(watch.Observe(50000, x, y, distance, 4.0f, false) && !watch.TrackStalled(50000));
}

void TestTrackRefusalEvent()
{
    using namespace TortoiseBots::RunTrace;
    auto const event = FollowPlaceEvent(1, kRunTrackRefused, 0, 0, 1, 2, 3, 4, "join-height");
    CHECK(event.ev == "follow_place" && event.s == "run-track-refused");
    CHECK(event.s2 == "to 0.0 0.0 1.0 player 2.0 3.0 4.0 check join-height");
    CHECK(FollowPlaceIntervalMs(kRunTrackRefused) == 5000);
    CHECK(FollowPlaceIntervalMs("follow-run-track") == 1000);
}

ai::RunFollowTrail EntranceTrail()
{
    ai::RunFollowTrail trail;
    for (std::size_t i = 0; i < slope.size(); ++i)
        trail.NoteFoot(static_cast<std::uint32_t>(i * 500), slope[i]);
    return trail;
}

void TestEntranceDescent()
{
    auto const trail = EntranceTrail();
    for (auto const& start : stalled)
    {
        ai::DungeonFollowStallWatch watch;
        float const distance = ai::RunFollowDistance(start, slope.back());
        CHECK(!watch.Observe(now - 2000, start.x, start.y, distance, 4.0f, false));
        CHECK(!watch.Observe(now - 1000, start.x, start.y, distance, 4.0f, false));
        CHECK(watch.Observe(now, start.x, start.y, distance, 4.0f, false) && watch.WalkDue(now));

        auto const route = ai::RunFollowGroundRoute(trail, now, start, slope.back(), safe, clear, noFloor);
        CHECK(route.size() > 2);
        CHECK(ai::RunFollowDistance(route.front(), start) == 0.0f);
        CHECK(ai::RunFollowDistance(route.back(), slope.back()) == 0.0f);
        float yards = 0.0f;
        for (std::size_t i = 1; i < route.size(); ++i)
            yards += ai::RunFollowDistance(route[i - 1], route[i]);
        CHECK(ai::kDungeonFollowStallMs / 1000.0f + yards / 2.5f <= 20.0f);
    }
}

void TestUnsafeTrackRefused()
{
    auto trail = EntranceTrail();
    auto const& start = stalled.front();
    ai::ApproachPoint const beside{start.x + 10.0f, start.y, start.z};
    CHECK(ai::RunFollowGroundRoute(trail, now, beside, slope.back(), safe, clear, noFloor).empty());
    CHECK(ai::RunFollowGroundRoute(trail, now + ai::kRunFollowTrailMs, start, slope.back(), safe, clear, noFloor).empty());

    auto const cloud = [](ai::ApproachPoint const& p) { return p.z < 26.0f || p.z > 30.0f; };
    CHECK(ai::RunFollowGroundRoute(trail, now, start, slope.back(), cloud, clear, noFloor).empty());
    auto const wall = [](ai::ApproachPoint const&, ai::ApproachPoint const&) { return false; };
    CHECK(ai::RunFollowGroundRoute(trail, now, start, slope.back(), safe, wall, noFloor).empty());

    trail.samples[13].linked = false;
    CHECK(ai::RunFollowGroundRoute(trail, now, start, slope.back(), safe, clear, noFloor).empty());
    trail.samples[13].linked = true;
    trail.samples[13].point.z -= 20.0f;
    CHECK(ai::RunFollowGroundRoute(trail, now, start, slope.back(), safe, clear, noFloor).empty());
    trail.samples[13].point.z = slope[12].z + 1.1f;
    CHECK(ai::RunFollowGroundRoute(trail, now, start, slope.back(), safe, clear, noFloor).empty());
    trail.samples[13].point = slope[13];
    trail.samples[13].atMs = trail.samples[12].atMs + 1501;
    CHECK(ai::RunFollowGroundRoute(trail, now, start, slope.back(), safe, clear, noFloor).empty());
}

void TestJoinsAndLandings()
{
    ai::RunFollowTrail trail;
    for (std::uint32_t i = 0; i <= 8; ++i)
        trail.NoteFoot(i * 500, ai::ApproachPoint{3.5f * i, 0.0f, 0.0f});

    ai::ApproachPoint const start{3.5f, 3.9f, 0.0f}, above{3.5f, 0.0f, 4.1f}, lead{28.0f, 0.0f, 0.0f};
    auto const join = ai::FindRunFollowJoin(trail, 5000, start);
    CHECK(join && join->next == 1 && join->point.x == start.x);
    CHECK(!ai::FindRunFollowJoin(trail, 5000, above));
    CHECK(ai::FindRunFollowJoin(trail, 5000, {3.5f, 6.0f, 0.0f}));
    CHECK(!ai::FindRunFollowJoin(trail, 5000, {3.5f, 6.01f, 0.0f}));
    CHECK(ai::FindRunFollowJoin(trail, 5000, {3.5f, 0.0f, -2.5f}));
    CHECK(!ai::FindRunFollowJoin(trail, 5000, {3.5f, 0.0f, -2.51f}));
    CHECK(!ai::FindRunFollowJoin(trail, 5000, {3.5f, 0.0f, 2.51f}));
    auto const floor = [](ai::ApproachPoint const&) { return true; };
    auto const route = ai::RunFollowGroundRoute(trail, 5000, start, lead, safe, clear, floor);
    CHECK(route.size() == 5);
    CHECK(route.back().x == 14.0f);

    CHECK(ai::RunFollowRequiresFoot(trail, 5000, start, true, false, floor));
    CHECK(ai::RunFollowRequiresFoot(trail, 5000, start, false, true, noFloor));
    CHECK(!ai::RunFollowRequiresFoot(trail, 5000, start, false, true, floor));
    CHECK(!ai::RunFollowRequiresFoot(trail, 5000, start, false, false, noFloor));
    CHECK(!ai::RunFollowRequiresFoot(trail, 5000, above, true, true, noFloor));
    CHECK(!ai::RunFollowRequiresFoot(trail, 126000, start, true, true, noFloor));
}

void TestDropJoins()
{
    constexpr std::array<ai::ApproachPoint, 13> wholeRun{{
        {-5907.2f, -987.4f, 45.0f}, {-5906.1f, -989.0f, 42.1f}, {-5905.1f, -990.6f, 39.1f},
        {-5904.0f, -992.2f, 36.2f}, {-5902.9f, -993.8f, 33.3f}, {-5901.8f, -995.5f, 30.4f},
        {-5900.7f, -997.1f, 27.5f}, {-5899.7f, -998.7f, 24.6f}, {-5898.6f, -1000.3f, 21.7f},
        {-5897.5f, -1001.9f, 18.7f}, {-5896.5f, -1003.5f, 15.8f}, {-5895.4f, -1005.1f, 12.9f},
        {-5894.6f, -1006.3f, 10.8f},
    }};
    constexpr std::array<ai::ApproachPoint, 13> entranceRun{{
        {-5907.3f, -987.2f, 45.3f}, {-5906.3f, -988.8f, 42.4f}, {-5905.2f, -990.4f, 39.5f},
        {-5904.1f, -992.0f, 36.6f}, {-5903.0f, -993.7f, 33.6f}, {-5902.0f, -995.3f, 30.7f},
        {-5900.9f, -996.9f, 27.8f}, {-5899.8f, -998.5f, 24.9f}, {-5898.7f, -1000.1f, 22.0f},
        {-5897.7f, -1001.7f, 19.1f}, {-5896.6f, -1003.3f, 16.1f}, {-5895.5f, -1004.9f, 13.3f},
        {-5894.6f, -1006.3f, 10.8f},
    }};
    constexpr auto clearDrop = [](ai::ApproachPoint const&, ai::ApproachPoint const&) { return true; };
    constexpr auto wall = [](ai::ApproachPoint const&, ai::ApproachPoint const&) { return false; };
    auto const floor = [](ai::ApproachPoint const& p) { return p.z <= 12.3f; };
    ai::RunFollowRouteFailure failure;
    auto const replay = [&](auto const& samples, ai::ApproachPoint const& start, float expectedDrop)
    {
        ai::RunFollowTrail trail;
        for (std::uint32_t i = 0; i < samples.size(); ++i)
            trail.NoteFoot(500 * i, samples[i]);
        CHECK(!ai::FindRunFollowJoin(trail, now, start));
        auto const route = ai::RunFollowGroundRoute(trail, now, start, samples.back(), safe, clear, floor,
            &failure, &clearDrop);
        CHECK(route.size() > 2);
        CHECK(ai::RunFollowDistance(route.front(), start) == 0.0f);
        CHECK(std::hypot(route[1].x - start.x, route[1].y - start.y) <= 3.0f);
        CHECK(std::fabs(start.z - route[1].z - expectedDrop) < 0.02f);
        CHECK(floor(route.back()));
        CHECK(ai::RunFollowGroundRoute(trail, now, start, samples.back(), safe, clear, safe, &failure, &clearDrop).empty());
        CHECK(ai::RunFollowGroundRoute(trail, now, start, samples.back(), safe, clear, floor, &failure, &wall).empty());
        CHECK(std::string_view(failure.reason) == "drop-blocked");
        CHECK(ai::RunFollowGroundRoute(trail, now, start, {0, 0, 0}, safe, clear, noFloor, &failure, &clearDrop).empty());
    };
    replay(wholeRun, {-5903.6f, -990.4f, 49.1f}, 11.02f);
    replay(entranceRun, {-5901.5f, -994.7f, 45.3f}, 14.0f);

    ai::RunFollowTrail level;
    level.NoteFoot(0, ai::ApproachPoint{0, 0, 0});
    level.NoteFoot(500, ai::ApproachPoint{3, 0, 0});
    constexpr std::array<ai::ApproachPoint, 3> outOfRange{{{0, 0, 15}, {0, 0, -10}, {0, 3.01f, 10}}};
    for (auto const& start : outOfRange)
    {
        CHECK(ai::RunFollowGroundRoute(level, now, start, {3, 0, 0}, safe, clear, noFloor, &failure, &clearDrop).empty());
        CHECK(std::string_view(failure.reason) == "drop-far");
    }
    CHECK(!ai::RunFollowGroundRoute(level, now, {0, 0, 2}, {3, 0, 0}, safe, clear, noFloor, &failure, &wall).empty());
    CHECK(ai::RunFollowGroundRoute(level, now, {0, 0, 10}, {3, 0, 0}, noFloor, clear, noFloor,
        &failure, &clearDrop).empty());
    level.botsOnly = false;
    CHECK(ai::RunFollowGroundRoute(level, now, {0, 0, 10}, {3, 0, 0}, safe, clear, noFloor, &failure, &clearDrop).empty());
}

void TestTrailContinuity()
{
    ai::RunFollowTrail trail;
    trail.Note(7600, slope[0]);
    trail.Note(8500, slope[1]);
    trail.Note(9400, slope[2]);
    CHECK(trail.samples.size() == 3 && trail.samples.back().linked);
    trail.Note(9450, std::nullopt);
    trail.Note(9500, slope[3]);
    CHECK(trail.samples.size() == 4 && !trail.samples.back().linked);
    trail.Note(9550, slope[3]);
    CHECK(trail.samples.size() == 4);
    trail.Note(127600, std::nullopt);
    CHECK(trail.samples.size() == 4);
    trail.Note(127601, std::nullopt);
    CHECK(trail.samples.size() == 3);
    CHECK(trail.samples.front().point.z == slope[1].z);

    ai::RunFollowTrail foot;
    foot.NoteFoot(0, ai::ApproachPoint{0.0f, 0.0f, 0.0f});
    foot.NoteFoot(800, ai::ApproachPoint{0.0f, 0.0f, 0.0f});
    foot.NoteFoot(850, ai::ApproachPoint{5.0f, 0.0f, 0.0f});
    CHECK(foot.samples.size() == 2 && !foot.samples.back().linked);

    for (std::uint32_t interval : {50u, 400u, 2000u})
    {
        ai::RunFollowTrail jump;
        jump.NoteFoot(0, ai::ApproachPoint{0.0f, 0.0f, 0.0f});
        jump.NoteFoot(interval, ai::ApproachPoint{5.0f, 0.0f, 0.0f});
        CHECK(jump.samples.size() == 2 && !jump.samples.back().linked);
    }
    ai::RunFollowTrail airborne;
    airborne.NoteFoot(0, ai::ApproachPoint{0.0f, 0.0f, 0.0f});
    airborne.NoteFoot(50, std::nullopt, true, ai::RunFollowFootRead::Break);
    airborne.NoteFoot(100, ai::ApproachPoint{1.0f, 0.0f, 0.0f});
    CHECK(airborne.samples.size() == 2 && !airborne.samples.back().linked);
}
}

int main()
{
    TestRecordedEntranceDescent();
    TestUnevenEntranceDescent();
    TestTrailKeepsTheFootOfTheSlope();
    TestShallowEntrancePool();
    TestShallowWaterRest();
    TestMealKeepsTrailLinked();
    TestRestAfterDropRequiresFloorOrShallowWater();
    TestFootRouteRefusals();
    TestTrackLiquidHeight();
    TestTrackStallSurvivesGapBetweenFollowActions();
    TestTrackRefusalEvent();
    TestEntranceDescent();
    TestUnsafeTrackRefused();
    TestJoinsAndLandings();
    TestDropJoins();
    TestTrailContinuity();
    std::cout << "Run slope follow policy passed\n";
}
