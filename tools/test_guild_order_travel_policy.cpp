// Standalone test for runtime/GuildOrderTravelPolicy.h: when a guild-order leg
// must fly and when it must refuse the walk instead.
#include "../runtime/GuildOrderTravelPolicy.h"

#include <cstdio>

using namespace TortoiseBots::GuildOrders;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

int main()
{
    // A safe walk with no high start and no approach reroute stays a walk.
    CHECK(!OrderTravelWantsFlight(true, false, false));
    // Unsafe route, high start, and the three-death approach each force a
    // flight attempt.
    CHECK(OrderTravelWantsFlight(false, false, false));
    CHECK(OrderTravelWantsFlight(true, true, false));
    CHECK(OrderTravelWantsFlight(true, false, true));
    CHECK(OrderTravelWantsFlight(false, true, true));

    // A refused point means: unsafe route and no plan to fly it.
    CHECK(!OrderTravelRefused(true, false));   // safe walk
    CHECK(!OrderTravelRefused(true, true));    // safe but a flight was planned
    CHECK(!OrderTravelRefused(false, true));   // unsafe route, flies instead
    CHECK(OrderTravelRefused(false, false));   // unsafe route, no flight: refuse

    // Live w11 shape: level 55/57 bot, Silithus/Winterspring rated 60. The
    // route is unsafe; a taxi plan turns it into a flight, no plan refuses.
    CHECK(OrderTravelWantsFlight(false, false, false));
    CHECK(!OrderTravelRefused(false, true));
    CHECK(OrderTravelRefused(false, false));

    // A bot already standing in the high ground may walk out (route safe)
    // even when no flight is available; it is not refused.
    CHECK(OrderTravelWantsFlight(true, true, false));
    CHECK(!OrderTravelRefused(true, false));

    if (failures)
    {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("All GuildOrderTravelPolicy tests passed.\n");
    return 0;
}
