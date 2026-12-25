#pragma once

#include "ObjectGuid.h"
#include "WorldPacket.h"

class Player;

namespace ai
{
    class Event
	{
	public:
        // Penqle's WorldPacket has a deleted copy operator= (it has a user-defined
        // move ctor, which implicitly deletes copy=). Use the member init list for
        // the copy ctor (WorldPacket's copy CTOR IS available) and an explicit
        // operator= that copy-constructs + move-assigns.
        Event(Event const& other)
            : source(other.source)
            , param(other.param)
            , packet(other.packet)
            , owner(other.owner)
            , playerOrder(other.playerOrder)
            , playerOrderDecided(other.playerOrderDecided)
            , fromAddon(other.fromAddon)
        {}
        Event& operator=(Event const& other)
        {
            if (this == &other) return *this;
            source = other.source;
            param = other.param;
            packet = WorldPacket(other.packet);  // copy-construct + move-assign
            owner = other.owner;
            playerOrder = other.playerOrder;
            playerOrderDecided = other.playerOrderDecided;
            fromAddon = other.fromAddon;
            return *this;
        }
        Event() {}
        Event(std::string source) : source(source) {}
        Event(std::string source, std::string param, Player* owner = NULL, bool fromAddon = false)
            : source(source), param(param), owner(owner), fromAddon(fromAddon) {}
        Event(std::string source, WorldPacket &packet, Player* owner = NULL) : source(source), packet(packet), owner(owner) {}
        Event(std::string source, ObjectGuid object, Player* owner = NULL) : source(source), owner(owner) { packet << object; }
        virtual ~Event() {}

	public:
        std::string getSource() const { return source; }
        std::string getParam() { return param; }
        WorldPacket& getPacket() { return packet; }
        ObjectGuid getObject();
        Player* getOwner() { return owner; }
        // Decided once when the event is queued, while the owner is valid: a
        // queued drop lives up to 60 s and its raw owner may log out before
        // the pop. Copies, loans and retries carry this bool, never re-read.
        bool IsPlayerOrder() const { return playerOrder; }
        bool HasPlayerOrder() const { return playerOrderDecided; }
        bool IsAddonCommand() const { return fromAddon; }
        void SetPlayerOrder(bool ordered) { playerOrder = ordered; playerOrderDecided = true; }
        std::string GetParam() { return getParam(); }
        WorldPacket& GetPacket() { return getPacket(); }
        Player* GetOwner() { return getOwner(); }
        bool operator! () const { return source.empty(); }

    protected:
        std::string source;
        std::string param;
        WorldPacket packet;
        Player* owner = nullptr;
        bool playerOrder = false;
        bool playerOrderDecided = false;
        bool fromAddon = false;
	};
}

using ai::Event;
