#include "../ai/playerbot/policy/dungeon/LedgeStepDownPolicy.h"

#include <cstdlib>
#include <iostream>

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

    std::cout << "Follow island policy tests: OK\n";
}
