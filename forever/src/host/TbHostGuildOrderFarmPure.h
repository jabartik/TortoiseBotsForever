// Core-free rule for picking a farm spot whose node is there now. Standalone-
// tested by forever/tools/test_guild_order_live_nodes_pure.cpp and used by
// TbHostGuildOrderFarm.cpp, which supplies the map's pool and respawn facts.
#pragma once

#include <cstdint>

namespace tbhost
{
namespace guild_order_farm
{

// A node spawn point is live when its pool holds it spawned and it is not
// waiting to respawn after a gather. Skin and drop points carry no spawn id
// and always count as live: they are not node spots.
inline bool FarmNodeLive(std::uint64_t spawnId, bool pooled, bool pooledSpawned,
    std::int64_t respawnTime, std::int64_t now)
{
    if (spawnId == 0)
        return true;
    if (pooled && !pooledSpawned)
        return false;
    return respawnTime <= now;
}

} // namespace guild_order_farm
} // namespace tbhost
