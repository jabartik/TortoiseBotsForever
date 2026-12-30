// Step into an area trigger the way a client reports it, through the core's own handler.
#pragma once

#include "AreaTriggerPackets.h"
#include "Player.h"
#include "WorldSession.h"

namespace tbhost
{

// A headless bot sends no CMSG_AREA_TRIGGER, so a trigger teleport (the Rut'theran portal up to Darnassus) never fires
// when it walks in. The handler checks the trigger's zone, its conditions and the entry rules itself. True when the
// core started the teleport.
inline bool EnterAreaTrigger(Player* bot, uint32 triggerId)
{
    if (!bot || !bot->GetSession() || bot->IsBeingTeleported())
        return false;
    WorldPackets::AreaTrigger::AreaTrigger packet{ WorldPacket(CMSG_AREA_TRIGGER) };
    packet.AreaTriggerID = int32(triggerId);
    packet.Entered = true;
    packet.FromClient = false;
    bot->GetSession()->HandleAreaTriggerOpcode(packet);
    return bot->IsBeingTeleported();
}

}
