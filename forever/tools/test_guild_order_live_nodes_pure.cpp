// Pure unit tests for the live-node filter (TbHostGuildOrderFarmPure.h).
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_guild_order_live_nodes_pure.cpp -o /tmp/test_guild_order_live_nodes_pure && /tmp/test_guild_order_live_nodes_pure
#include "forever/src/host/TbHostGuildOrderFarmPure.h"

#include <cstdio>

using tbhost::guild_order_farm::FarmNodeLive;

namespace
{
int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)
} // namespace

int main()
{
    // A non-node point (skin/drop spawn) has no gameobject spawn id.
    CHECK(FarmNodeLive(0, false, false, 100, 50));
    CHECK(FarmNodeLive(0, true, false, 100, 50));

    // An unpooled node is live while its respawn time has passed.
    CHECK(FarmNodeLive(7, false, false, 0, 50));
    CHECK(FarmNodeLive(7, false, false, 50, 50));
    CHECK(!FarmNodeLive(7, false, false, 51, 50));

    // A pooled node is live only while the pool currently holds it spawned.
    CHECK(FarmNodeLive(7, true, true, 0, 50));
    CHECK(!FarmNodeLive(7, true, false, 0, 50));
    // Waiting to respawn leaves the spot empty even when the pool still counts
    // it as its spawned member.
    CHECK(!FarmNodeLive(7, true, true, 51, 50));
    CHECK(!FarmNodeLive(7, true, false, 51, 50));

    if (failures)
        std::printf("FAIL: test_guild_order_live_nodes_pure (%d failed)\n", failures);
    else
        std::printf("PASS: test_guild_order_live_nodes_pure\n");
    return failures ? 1 : 0;
}
