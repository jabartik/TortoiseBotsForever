#include "../ai/playerbot/policy/dungeon/LedgeStepDownPolicy.h"

#include <cstdlib>
#include <iostream>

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

    std::cout << "Follow island policy tests: OK\n";
}
