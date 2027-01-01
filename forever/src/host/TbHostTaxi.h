#pragma once

#include "ObjectGuid.h"

#include <cstdint>
#include <string>
#include <vector>

class Creature;
class Player;

namespace tbhost
{
namespace taxi
{

struct TaxiQuote
{
    bool ok = false;
    uint32_t fromNode = 0;
    uint32_t toNode = 0;
    uint32_t pathId = 0;
    uint32_t costCopper = 0;
    std::vector<uint32_t> nodes;
    std::string refuseCode;
};

struct FlightLinkInfo
{
    uint32_t fromNode = 0;
    uint32_t toNode = 0;
    uint32_t pathId = 0;
    uint32_t costCopper = 0;
    float distance = 0.0f;
};

// Finds the nearest alive, non-hostile flight master within range on the bot's current map.
Creature* NearestFlightMaster(Player const* bot, float range = 30.0f);

// The spawn position of the alive, friendly flight master whose taxi node is
// `nodeId`, looked up in the loaded grid around the DBC node position. The
// DBC node can sit a floor or tens of yards below the NPC the bot talks to
// (Everlook: node z 701.6, plaza z 725), so a walk staged at it never reaches
// the master. False when the grid holds no matching NPC: the caller falls
// back to the DBC position and the next tick retries once the grid loads.
bool FlightMasterAtNode(Player const* bot, uint32_t nodeId, uint32_t& mapId,
    float& x, float& y, float& z);

// The DBC position of a taxi node on the bot's map, for walking before its grid loads.
bool NodePosition(Player const* bot, uint32_t nodeId, uint32_t& mapId,
    float& x, float& y, float& z);

// Returns the taxi node id associated with a flight master for the bot's team (0 if none).
uint32_t NodeOfFlightMaster(Player const* bot, Creature const* npc);

// Learns the flight master's node via typed TaxiQueryAvailableNodes into the core handler.
bool Learn(Player* bot, Creature* npc, uint32_t* outNodeId = nullptr);

// Writes every classic-continent node that carries a mount for the bot's team into its taxi mask,
// so the travel layer never has to visit each flight master first. Gated on
// TortoiseBots.World.AllFlightPaths (default on). Idempotent: returns how many nodes it newly set.
uint32_t LearnAllTeamNodes(Player* bot);

// Returns all taxi node ids currently known by the bot.
std::vector<uint32_t> KnownNodes(Player const* bot);

// The nearest taxi node on that map that carries a mount for the bot's team:
// the boarding master a flight plan can actually use. GetNearestTaxiNode
// picks by map visibility, which can name the other faction's master at the
// same hub (Flame Crest: the Horde node 76 yd away, no mount for an Alliance
// bot) and then no plan can board. 0 when the map carries none.
uint32_t NearestBoardingNode(Player const* bot, uint32_t mapId, float x, float y, float z);

// Returns the count of taxi nodes currently known by the bot.
uint32_t KnownNodeCount(Player const* bot);

// The taxi node nearest a position on that map that the bot already knows,
// with a mount for its team. 0 when none is known. A flight leg needs its
// destination known; the boarding master is learned on the spot.
uint32_t NearestKnownNode(Player const* bot, uint32_t mapId, float x, float y, float z);

// The nearest known node whose straight walk to the point does not cross a
// guarded hostile town: an order trip lands where the rest of the walk is
// safe, instead of at the closest node beyond an enemy camp. 0 when none is
// known, the town rule is off, or every known node's walk crosses one.
uint32_t NearestKnownNodeAvoidingTowns(Player const* bot, uint32_t mapId, float x, float y, float z);

// The complete taxi route between two nodes (the core's own multi-hop
// Dijkstra, the route its ActivateTaxi handler boards). Empty when the nodes
// are not connected or are the same.
std::vector<uint32_t> NodeRoute(Player const* bot, uint32_t fromNode, uint32_t toNode);

// Resolves a node argument (numeric id or case-insensitive substring of the node name).
uint32_t ResolveNodeArg(Player const* bot, std::string const& arg);

// Quotes a complete route and fare from the flight master's node to toNode.
TaxiQuote Quote(Player* bot, Creature* npc, uint32_t toNode);

// Activates a flight through the core's HandleActivateTaxiOpcode, paying the core's fare.
bool Fly(Player* bot, Creature* npc, uint32_t toNode, std::string* failCode = nullptr);
void RememberCompanionFlight(Player* bot);
void WaiveCompanionFare(Player* bot, int64& amount);
void SaveCompanionFlight(Player* bot);

// Returns true while the bot is in flight.
bool InFlight(Player const* bot);

// Per-tick landing watch: logs [W5] fly-landed when UNIT_FLAG_ON_TAXI / IsInFlight clears.
void TickLandingWatch(Player* bot);

// Builds runtime flight links from the core's taxi DB2 stores for classic maps (0, 1).
std::vector<FlightLinkInfo> BuildRuntimeFlightLinks(bool forAlliance);

} // namespace taxi
} // namespace tbhost
