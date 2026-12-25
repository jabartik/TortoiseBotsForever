// The fake world of the bring-dead summon check: what TbHostSummon.cpp asks of the core and of the bot manager.
#pragma once
#include "Define.h"
#include "ObjectGuid.h"
#include "WorldSession.h"
#include "GridDefines.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

struct Player;

struct FakeTeleport
{
    Player* bot = nullptr;
    Player* origin = nullptr;
    bool allowCombat = false;
    bool allowDeadDestination = false;
    bool joinDestParty = false;
    bool hasLanding = false;
    uint32 mapId = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

namespace fake
{
inline std::map<std::uint64_t, Player*> players;
inline std::vector<FakeTeleport> teleports;
}

struct Player
{
    ObjectGuid guid;
    WorldSession* session = nullptr;
    std::string name;
    uint32 mapId = 0;
    float posX = 0.0f;
    float posY = 0.0f;
    float posZ = 0.0f;
    float orientation = 0.0f;
    bool inWorld = true;
    bool beingTeleported = false;
    bool inFlight = false;
    bool alive = true;
    bool inCombat = false;
    bool onTransport = false;
    bool groundFound = true;
    float groundZ = 0.0f;
    bool losOk = true;

    int resurrections = 0;
    int corpseBones = 0;
    bool corpsePresent = false;

    struct MovementTransport
    {
        ObjectGuid guid;
        void Reset() { guid = ObjectGuid(); }
    };
    struct MovementInfo
    {
        MovementTransport transport;
    } m_movementInfo;

    Player() = default;
    Player(std::uint64_t counter, WorldSession* worldSession, std::string characterName)
        : guid(counter), session(worldSession), name(std::move(characterName))
    {
    }

    ObjectGuid GetGUID() const { return guid; }
    WorldSession* GetSession() const { return session; }
    std::string const& GetName() const { return name; }
    uint32 GetMapId() const { return mapId; }
    float GetPositionX() const { return posX; }
    float GetPositionY() const { return posY; }
    float GetPositionZ() const { return posZ; }
    float GetOrientation() const { return orientation; }
    bool IsInWorld() const { return inWorld; }
    bool IsBeingTeleported() const { return beingTeleported; }
    bool IsInFlight() const { return inFlight; }
    bool IsAlive() const { return alive; }
    bool IsInCombat() const { return inCombat; }
    void* GetTransport() const { return onTransport ? reinterpret_cast<void*>(1) : nullptr; }

    float GetMapHeight(float x, float y, float z) const
    {
        (void)x;
        (void)y;
        (void)z;
        return groundFound ? groundZ : INVALID_HEIGHT;
    }

    bool IsWithinLOS(float x, float y, float z, int checks) const
    {
        (void)x;
        (void)y;
        (void)z;
        (void)checks;
        return losOk;
    }

    void ResurrectPlayer(float, bool)
    {
        ++resurrections;
        alive = true;
    }

    void SpawnCorpseBones() { ++corpseBones; }
    void DurabilityRepairAll(bool, float, bool) {}
};
