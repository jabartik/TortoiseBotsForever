
#include "playerbot/playerbot.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Event.h"
#include <utility>


using namespace ai;

Event::Event(std::string source, std::string param, Player* owner)
    : source(std::move(source)), param(std::move(param)), ownerGuid(owner ? owner->GetGUID() : ObjectGuid::Empty)
{
}

Event::Event(std::string source, std::string param, ObjectGuid ownerGuid)
    : source(std::move(source)), param(std::move(param)), ownerGuid(ownerGuid)
{
}

Event::Event(std::string source, WorldPacket& packet, Player* owner)
    : source(std::move(source)), packet(packet), ownerGuid(owner ? owner->GetGUID() : ObjectGuid::Empty)
{
}

Event::Event(std::string source, ObjectGuid object, Player* owner)
    : source(std::move(source)), ownerGuid(owner ? owner->GetGUID() : ObjectGuid::Empty)
{
    packet << object;
}

Player* Event::getOwner() const
{
    return HasOwner() ? ObjectAccessor::FindConnectedPlayer(ownerGuid) : nullptr;
}

ObjectGuid Event::getObject()
{
    if (packet.empty())
        return ObjectGuid();

    WorldPacket p(packet);
    p.rpos(0);

    ObjectGuid guid;
    p >> guid;

    return guid;
}
