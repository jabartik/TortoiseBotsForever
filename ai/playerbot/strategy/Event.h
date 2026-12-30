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
            , ownerGuid(other.ownerGuid)
            , diagnosticReason(other.diagnosticReason)
            , playerOrder(other.playerOrder)
            , playerOrderDecided(other.playerOrderDecided)
        {}
        Event& operator=(Event const& other)
        {
            if (this == &other) return *this;
            source = other.source;
            param = other.param;
            packet = WorldPacket(other.packet);  // copy-construct + move-assign
            ownerGuid = other.ownerGuid;
            diagnosticReason = other.diagnosticReason;
            playerOrder = other.playerOrder;
            playerOrderDecided = other.playerOrderDecided;
            return *this;
        }
        Event& operator=(Event&& other) = default;
        Event() {}
        Event(std::string source) : source(source) {}
        Event(std::string source, std::string param, Player* owner = nullptr);
        Event(std::string source, std::string param, ObjectGuid ownerGuid);
        Event(std::string source, WorldPacket& packet, Player* owner = nullptr);
        Event(std::string source, ObjectGuid object, Player* owner = nullptr);
        virtual ~Event() {}

	public:
        std::string getSource() const { return source; }
        std::string getParam() { return param; }
        WorldPacket& getPacket() { return packet; }
        ObjectGuid getObject();
        Player* getOwner() const;
        ObjectGuid GetOwnerGuid() const { return ownerGuid; }
        char const* DiagnosticReason() const { return diagnosticReason; }
        void SetDiagnosticReason(char const* reason) { diagnosticReason = reason; }
        bool HasOwner() const { return !ownerGuid.IsEmpty(); }
        bool IsOwnerGone() const { return HasOwner() && !getOwner(); }
        // Copies, loans and retries carry the order classification decided at queue time.
        bool IsPlayerOrder() const { return playerOrder; }
        bool HasPlayerOrder() const { return playerOrderDecided; }
        void SetPlayerOrder(bool ordered) { playerOrder = ordered; playerOrderDecided = true; }
        std::string GetParam() { return getParam(); }
        WorldPacket& GetPacket() { return getPacket(); }
        Player* GetOwner() const { return getOwner(); }
        bool operator! () const { return source.empty(); }

    protected:
        std::string source;
        std::string param;
        WorldPacket packet;
        ObjectGuid ownerGuid;
        char const* diagnosticReason = nullptr;
        bool playerOrder = false;
        bool playerOrderDecided = false;
	};
}

using ai::Event;
