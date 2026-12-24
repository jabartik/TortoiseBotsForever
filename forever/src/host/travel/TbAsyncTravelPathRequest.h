#pragma once

// The bot's side of the travel path workers (TbAsyncTravelPath.h): ask for a long route, get it on a later turn.

#include "host/travel/TbAsyncTravelPath.h"
#include "playerbot/TravelNode.h"

#include <string>
#include <vector>

class Player;

namespace tbhost::travel::asyncpath
{
struct Answer
{
    ai::TravelPath path;       // RouteKind::FullPath
    // RouteKind::NodeRoute: TravelNodeMap::getRoute's node route and its walk legs. The route may own temporary nodes:
    // whoever takes it calls cleanTempNodes.
    ai::TravelNodeRoute route;
    std::vector<ai::WorldPosition> beginPath, endPath;
    std::string routeFail;     // TravelNodeMap::LastRouteFail of the search
    uint32_t pathStepType = 0; // WorldPosition::LastPathStepType of the search
};

enum class Ask
{
    Ready,     // `out` holds this bot's route for this start and end
    Pending,   // queued or being searched: ask again on a later turn
    Inline,    // not for the workers (pool off, a grouped bot, a bot on a transport): build it in the turn
};

// What a search builds: the whole walkable route (TravelNodeMap::getFullPath), or only the node route with its walk legs
// (TravelNodeMap::getRoute), which the travel pick judges before it commits to a target. A bot has at most one search of
// each kind.
enum class RouteKind : uint8_t
{
    FullPath = 0,
    NodeRoute = 1,
};

// The route from `start` to `end` for `bot`. A grouped bot's route reads its party members, so it stays inline. A
// finished route that still fits is handed out once; anything else queues a search (at most one per bot) and answers
// Pending.
Ask Request(Player* bot, ai::WorldPosition const& start, ai::WorldPosition const& end, Answer& out,
    RouteKind kind = RouteKind::FullPath, float maxLegYd = 0.0f);
}
