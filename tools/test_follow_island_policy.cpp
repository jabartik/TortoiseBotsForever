#include "../ai/playerbot/policy/dungeon/LedgeStepDownPolicy.h"
#include "../ai/playerbot/policy/move/OwnerTrailPolicy.h"

#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

int main()
{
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

    ai::OwnerTrail bridge;
    bridge.steps = {{2048, 1541, 78}, {2051.5f, 1541.3f, 78.1f}, {2054, 1541.5f, 78.1f},
        {2056.5f, 1542.5f, 78.2f}, {2060.3f, 1547, 78.7f}, {2061.8f, 1552.5f, 79}, {2070.4f, 1565.6f, 80}};
    auto const& start = bridge.steps.front();
    auto const& goal = bridge.steps.back();
    std::vector<float> walked;
    auto const append = [&](ai::TrailStep const& step) { walked.push_back(step.x); };
    auto const deck = [](ai::TrailStep const&, ai::TrailStep const&) { return true; };
    CHECK(ai::FollowGroundTrailWalk(bridge, start, goal, deck, append));
    CHECK((walked == std::vector<float>{2051.5f, 2054, 2056.5f, 2060.3f, 2061.8f, 2070.4f}));
    auto const hole = [](ai::TrailStep const& from, ai::TrailStep const& to)
    {
        return !(from.y < 1545 && to.y > 1545);
    };
    walked.clear();
    CHECK(!ai::FollowGroundTrailWalk(bridge, start, goal, hole, append));
    CHECK((walked == std::vector<float>{2051.5f, 2054, 2056.5f}));

    CHECK(ai::FollowFallbackTooLow(80, 80, 66, false));
    CHECK(ai::FollowFallbackTooLow(80, 88, 66, true));
    CHECK(!ai::FollowFallbackTooLow(80, 88, 66, false));
    CHECK(!ai::FollowFallbackTooLow(80, 80, 76, true));

    ai::OwnerTrail stairs;
    stairs.steps = {{0, 0, 80}, {4, 0, 76}, {8, 0, 72}, {12, 0, 68}};
    walked.clear();
    CHECK(ai::FollowGroundTrailWalk(stairs, stairs.steps.front(), stairs.steps.back(), deck, append));
    CHECK((walked == std::vector<float>{4, 8, 12}));
    CHECK(!ai::FollowFallbackTooLow(80, 68, 66, true));

    std::cout << "Follow island policy tests: OK\n";
}
