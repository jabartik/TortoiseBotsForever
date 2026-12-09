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

// A zone the death rule asked the leg to leave, where no flight plan could
// be made (no flight master is reachable from the lethal ground), and where
// the bot does not stand yet: walking out retries the same road, zone after
// zone, so the hearthstone is the escape. A planned flight already escapes,
// the bot standing in the zone is not escaping anything, and a healthy zone
// never hears of the stone. `flightPlanned` is the flight decision for the
// current trip, not the stage the travel layer happens to be in.
inline bool HearthEscapeWanted(bool zoneDeathFlight, bool flightPlanned, bool inOrderZone)
{
    return zoneDeathFlight && !flightPlanned && !inOrderZone;
}

// After the hearth starts, the leg waits this long for the cast and the
// teleport before it plans again from wherever the bot now stands.
inline constexpr std::uint32_t kHearthEscapeSettleMs = 30000;

// True while a started hearth still owns the leg. Wrap-safe over the ms
// clock; 0 means the leg never tried one.
inline bool HearthEscapeSettling(std::uint32_t nowMs, std::uint32_t escapeMs)
{
    return escapeMs != 0 && nowMs - escapeMs < kHearthEscapeSettleMs;
}

} // namespace guild_order_farm
} // namespace tbhost
