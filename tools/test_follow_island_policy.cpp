#include "../ai/playerbot/policy/dungeon/LedgeStepDownPolicy.h"
#include "../ai/playerbot/policy/move/OwnerTrailPolicy.h"
#include "../ai/playerbot/RouteReplayPolicy.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

static bool ClearsRim(ai::LedgePoint from, ai::LedgePoint landing, float rimZ)
{
    auto const clear = [&](ai::LedgePoint a, ai::LedgePoint b)
    {
        if (ai::LedgeHorizontalDistance(a, b) < 0.01f)
            return true;
        return (a.z + b.z) * 0.5f > rimZ;
    };
    CHECK(!clear(from, landing));
    return ai::FollowIslandRimClear(from, landing, clear);
}

int main()
{
    CHECK(ClearsRim({946.9f, -118.5f, -59.8f}, {948.9f, -118.5f, -62.4f}, -58.4f));
    CHECK(ClearsRim({914.1f, -70.4f, -55.3f}, {912.1f, -70.4f, -59.1f}, -54.3f));
    CHECK(ClearsRim({-192.6f, -470.3f, 56.6f}, {-191.5f, -471.5f, 54.3f}, 56.6f));
    CHECK(!ClearsRim({0, 0, 0}, {2, 0, -3}, 3));
    CHECK(!ClearsRim({0, 0, 0}, {2, 0, -5.1f}, 1));
    CHECK(!ClearsRim({0, 0, 0}, {4.1f, 0, -3}, 1));
    CHECK(!ai::FollowIslandRimClear(ai::LedgePoint{0, 0, 0}, ai::LedgePoint{2, 0, -3},
        [](ai::LedgePoint a, ai::LedgePoint b) { return a.z <= b.z; }));

    ai::LedgePoint const bot{0, 0, 83}, leader{10, 18, 83};
    int floorReads = 0;
    auto const floor = [&](ai::LedgePoint& point)
    {
        ++floorReads;
        point.z = point.y > 2.5f ? 80.0f : 83.0f;
        return true;
    };
    auto const trailDistance = [](ai::LedgePoint const& point)
    {
        return ai::LedgeHorizontalDistance(point, {0, 4, 80});
    };
    auto const safe = [](ai::LedgePoint const& point) { return point.y < 5.0f; };

    int pathReads = 0;
    auto const tryLanding = [&](ai::LedgePoint const& point)
    {
        if (!safe(point))
            return false;
        ++pathReads;
        return point.z == 80.0f;
    };
    CHECK(ai::TryFollowIslandLanding(bot, leader, false, floor, trailDistance, tryLanding));
    CHECK(floorReads == 24 && pathReads == 1);

    auto const wall = [](ai::LedgePoint const& point) { return point.y <= 2.5f; };
    auto const blockedLanding = [&](ai::LedgePoint const& point)
    {
        if (!wall(point))
            return false;
        ++pathReads;
        return point.z == 80.0f;
    };
    pathReads = 0;
    CHECK(!ai::TryFollowIslandLanding(bot, leader, false, floor, trailDistance, blockedLanding));
    CHECK(pathReads > 0 && pathReads < 24);

    pathReads = 0;
    auto const otherIsland = [&](ai::LedgePoint const&) { ++pathReads; return false; };
    CHECK(!ai::TryFollowIslandLanding(bot, leader, false, floor, trailDistance, otherIsland));
    CHECK(pathReads == 24);

    floorReads = pathReads = 0;
    CHECK(!ai::TryFollowIslandLanding(bot, leader, true, floor, trailDistance, tryLanding));
    CHECK(floorReads == 0 && pathReads == 0);

    ai::LedgeStepDownClock stalled;
    pathReads = 0;
    for (uint32_t now = 1000; now <= 6000; now += 250)
    {
        if (stalled.Due(now, bot.x, bot.y, 1))
        {
            stalled.Probed(now, ai::LedgeProbeResult::NotStuck);
            ++pathReads;
            stalled.Probed(now, ai::LedgeProbeResult::NoFloor);
        }
        CHECK(pathReads == (now >= 3000) + (now >= 6000));
    }

    ai::OwnerTrail bridge;
    bridge.steps = {{2048, 1541, 78}, {2051.5f, 1541.3f, 78.1f}, {2054, 1541.5f, 78.1f},
        {2056.5f, 1542.5f, 78.2f}, {2060.3f, 1547, 78.7f}, {2061.8f, 1552.5f, 79}, {2070.4f, 1565.6f, 80}};
    std::vector<float> walked;
    auto const deck = [](ai::TrailStep const&, ai::TrailStep const&) { return true; };
    auto const distance = [](auto const& a, auto const& b) { return ai::TrailDist(a.x, a.y, a.z, b.x, b.y, b.z); };
    auto const walkAll = [&](ai::OwnerTrail const& trail)
    {
        auto here = trail.steps.front();
        auto const& goal = trail.steps.back();
        int pieces = 0;
        walked.clear();
        while (distance(here, goal) > 0.001f)
        {
            CHECK(++pieces <= 6);
            float length = 0;
            auto const append = [&](ai::TrailStep const& step)
            {
                CHECK(step.x > here.x);
                length += distance(here, step);
                here = step;
                if (std::any_of(trail.steps.begin(), trail.steps.end(),
                    [&](auto const& p) { return distance(p, step) == 0; }))
                    walked.push_back(step.x);
            };
            CHECK(ai::FollowGroundTrailWalk(trail, here, goal, deck, append));
            CHECK(length > 0 && length <= 7.001f);
        }
        return pieces;
    };
    CHECK(walkAll(bridge) == 6);
    CHECK((walked == std::vector<float>{2051.5f, 2054, 2056.5f, 2060.3f, 2061.8f, 2070.4f}));
    auto const hole = [](ai::TrailStep const& from, ai::TrailStep const& to)
    {
        return !(from.y < 1545 && to.y > 1545);
    };
    walked.clear();
    auto const append = [&](ai::TrailStep const& step) { walked.push_back(step.x); };
    CHECK(!ai::FollowGroundTrailWalk(bridge, bridge.steps[2], bridge.steps.back(), hole, append));
    CHECK((walked == std::vector<float>{2056.5f}));

    ai::FollowRefusalRetry retry;
    retry.Probed(1000, 0, 0, 0);
    CHECK(!retry.SupportRefusalDue(5000));
    retry.unsupportedSinceMs = 5000;
    retry.Probed(6000, 1, 0, 0);
    CHECK(!retry.SupportRefusalDue(6999));
    CHECK(retry.SupportRefusalDue(7000));
    retry = {};
    CHECK(!retry.SupportRefusalDue(7000));

    ai::OwnerTrail withJump;
    withJump.steps = {{0, 0, 80}, {12, 0, 80}, {24, 0, 80}, {33, 0, 80}, {36, 0, 80, 0, true}, {42, 0, 80}};
    auto here = withJump.steps.front();
    auto const advance = [&](ai::TrailStep const& step) { here = step; };
    for (float x : {7.0f, 14.0f, 21.0f, 28.0f, 33.0f})
    {
        CHECK(ai::FollowGroundTrailWalk(withJump, here, withJump.steps.back(), deck, advance));
        CHECK(here.x == x);
    }
    CHECK(!ai::FollowGroundTrailWalk(withJump, here, withJump.steps.back(), deck, advance));
    CHECK(here.x == 33.0f);
    CHECK(ai::FollowGroundTrailWalk(withJump, withJump.steps[4], withJump.steps.back(), deck, advance));
    CHECK(here.x == 42.0f);

    ai::OwnerTrail passedJump;
    passedJump.steps = {{-5, 0, 80}, {-2, 0, 80}, {3.5f, 0, 80, 0, true}, {14.5f, 0, 80}};
    ai::TrailStep const middle{0, 0, 80};
    here = middle;
    auto const forward = [&](ai::TrailStep const& step)
    {
        CHECK(step.x >= 3.5f && step.x > here.x);
        here = step;
    };
    for (float x : {7.0f, 14.0f, 14.5f})
    {
        CHECK(ai::FollowGroundTrailWalk(passedJump, here, passedJump.steps.back(), deck, forward));
        CHECK(here.x == x);
    }

    auto const behindOnly = [](ai::TrailStep const&, ai::TrailStep const& to) { return to.x <= -2.0f; };
    walked.clear();
    for (int attempt = 0; attempt < 2; ++attempt)
        CHECK(!ai::FollowGroundTrailWalk(passedJump, middle, passedJump.steps.back(), behindOnly, append));
    CHECK(walked.empty());

    auto const clearLanding = [](ai::TrailStep const&, ai::TrailStep const& to) { return to.x != 3.5f; };
    for (float landing : {14.5f, 15.5f})
    {
        passedJump.steps.back().x = landing;
        here = middle;
        CHECK(ai::FollowGroundTrailWalk(passedJump, here, passedJump.steps.back(), clearLanding, advance) ==
            (landing <= 15.0f));
        CHECK(here.x == (landing <= 15.0f ? 7.0f : 0.0f));
    }

    ai::OwnerTrail dip;
    dip.steps = {{0, 0, 80}, {8, 0, 72}, {14, 0, 72}, {24, 0, 76}, {35, 0, 80}};
    auto const blockedAhead = [](ai::TrailStep const& from, ai::TrailStep const& to)
    {
        return !(from.x < 9 && to.x >= 9);
    };
    CHECK(ai::FollowGroundTrailWalk(dip, dip.steps.front(), dip.steps.back(), blockedAhead, advance));
    CHECK(ai::FollowFallbackTooLow(dip.steps.front().z, dip.steps.back().z, here.z, true));
    CHECK(!ai::FollowGroundTrailWalk(dip, here, dip.steps.back(), blockedAhead, append));

    CHECK(ai::FollowFallbackTooLow(80, 80, 66, false));
    CHECK(ai::FollowFallbackTooLow(80, 88, 66, true));
    CHECK(!ai::FollowFallbackTooLow(80, 88, 66, false));
    CHECK(!ai::FollowFallbackTooLow(80, 80, 76, true));

    ai::OwnerTrail stairs;
    stairs.steps = {{0, 0, 80}, {4, 0, 76}, {8, 0, 72}, {12, 0, 68}};
    CHECK(walkAll(stairs) == 3);
    CHECK((walked == std::vector<float>{4, 8, 12}));
    CHECK(!ai::FollowFallbackTooLow(80, 68, 66, true));

    std::cout << "Follow island policy tests: OK\n";
}
