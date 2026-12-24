// The boss plan of a live fight: whose plan counts, which target, spell and crowd control it allows, and the tank's walk to the
// player's spot. The AI asks through runtime/BossPlanQuery.h; this header is for the command side. World thread.
#pragma once

#include "Define.h"
#include "host/TbBossPlanPure.h"

#include <string>

class Player;
class WorldPacket;
class WorldSession;

namespace TortoiseBots
{
namespace bossplan
{
struct ActivePlan
{
    bool active = false;    // the player's own plans are the ones his group fights by
    std::string owner;      // whose plans those are, empty: nobody's
};
ActivePlan ActiveFor(Player* player);

// Whether the tank of this boss may be sent to where the player stands now.
SpotRefusal CheckSpot(Player* player, uint32 map, uint32 key);

// ServerScript::OnPacketReceive: a real player who sets or takes off a raid icon takes it from the run: the unit he marks and
// the one that loses that icon are no longer the run's own marks.
void OnRaidTargetPacket(WorldSession* session, WorldPacket const& packet);
}
}
