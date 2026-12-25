#pragma once
#include "Player.h"
#include "Position.h"
#include "host/TbH3.h"

#include <string>

namespace TortoiseBots
{
namespace h4
{
struct TeleportResult
{
    bool started = false;
    std::string code;
    std::string text;
    explicit operator bool() const { return started; }
};

inline TeleportResult TeleportBotNextTo(Player* source, Player* dest, bool, h3::Rec&, WorldLocation const* landing,
    bool allowCombat, bool allowDeadDestination, bool, bool joinDestParty)
{
    FakeTeleport call;
    call.bot = source;
    call.origin = dest;
    call.allowCombat = allowCombat;
    call.allowDeadDestination = allowDeadDestination;
    call.joinDestParty = joinDestParty;
    if (landing)
    {
        call.hasLanding = true;
        call.mapId = landing->mapId;
        call.x = landing->x;
        call.y = landing->y;
        call.z = landing->z;
    }
    fake::teleports.push_back(call);
    TeleportResult result;
    result.started = true;
    return result;
}
}
}
