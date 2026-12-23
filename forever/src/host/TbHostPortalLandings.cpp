#include "host/TbHostPortalLandings.h"

#include "playerbot/PlayerbotAI.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/TravelNode.h"

#include "DB2Stores.h"
#include "Log.h"
#include "TerrainMgr.h"

#include <chrono>
#include <map>
#include <memory>
#include <vector>

namespace tbhost
{
namespace portals
{
namespace
{
ai::isolated_portal::LandingCache& Landings()
{
    static ai::isolated_portal::LandingCache landings;
    return landings;
}
}

ai::isolated_portal::Landing LandingOf(ai::TravelPortalExit const& portal, Team team)
{
    ai::isolated_portal::LandingKey const key{ portal.destMapId, portal.destX, portal.destY, portal.destZ,
        uint32(team) };
    return Landings().Get(key, [&]()
    {
        ai::WorldPosition const destination(portal.destMapId, portal.destX, portal.destY, portal.destZ, portal.destO);
        ai::isolated_portal::Landing landing;
        landing.capital = destination.HasAreaFlag(AreaFlags::LinkedChat);
        // A capital's own guards stand up to ~190 yd from where its portal lands, and only the other side's are
        // hostile: the level tells the bot's own capital from the enemy's, which the area's faction mask does not.
        landing.hostileLevel = destination.getHighestHostileLevelNear(250.0f, team);
        return landing;
    });
}

void ReadLandingsAtBoot()
{
    auto const started = std::chrono::steady_clock::now();
    // By destination map, so that each map's terrain is built once for all the portals that land on it.
    std::map<uint32, std::vector<ai::TravelPortalExit const*>> byDestination;
    for (MapEntry const* source : sMapStore)
        for (ai::TravelPortalExit const& portal : sTravelNodeMap.GetPortalExits(source->ID))
        {
            MapEntry const* destination = sMapStore.LookupEntry(portal.destMapId);
            bool const instance = destination && (destination->IsDungeon() || destination->IsRaid());
            if (ai::isolated_portal::LandingMatters(source->ID, portal.destMapId, instance))
                byDestination[portal.destMapId].push_back(&portal);
        }

    for (auto const& [mapId, arrivals] : byDestination)
    {
        // Held over the reads below: they would otherwise each build it again. Released with the loop turn.
        std::shared_ptr<TerrainInfo> const terrain = TerrainMgr::Instance().LoadTerrain(mapId);
        for (ai::TravelPortalExit const* portal : arrivals)
            for (Team team : { ALLIANCE, HORDE })
                LandingOf(*portal, team);
    }

    uint32 const ms = uint32(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - started).count());
    TC_LOG_INFO("server.loading", "TortoiseBots: portal landings read at boot: {} landings on {} maps in {} ms",
        Landings().Size(), byDestination.size(), ms);
}

} // namespace portals
} // namespace tbhost
