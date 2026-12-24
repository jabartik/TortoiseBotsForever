// The fake world of the return check: what TbOwnedReturn.cpp asks of the core and of the bot manager.
#pragma once
#include "Define.h"
#include "ObjectGuid.h"
#include <map>
#include <set>
#include <string>
#include <vector>

struct MovementOrder { int word = 0; };

struct Group;
struct Player;

struct WorldSession
{
    uint32 bnet = 0;
    bool disconnected = false;
    uint32 GetBattlenetAccountId() const { return bnet; }
    bool PlayerDisconnected() const { return disconnected; }
};

struct Player
{
    ObjectGuid guid;
    WorldSession* session = nullptr;
    Group* group = nullptr;
    ObjectGuid GetGUID() const { return guid; }
    WorldSession* GetSession() const { return session; }
    Group* GetGroup() const { return group; }
};

struct Group
{
    struct MemberSlot { ObjectGuid guid; };
    std::vector<MemberSlot> slots;
    std::vector<MemberSlot> const& GetMemberSlots() const { return slots; }
};

namespace fake
{
struct Bot { bool owned = true; bool leaving = false; uint32 bnet = 0; ObjectGuid master; MovementOrder move; };
inline std::map<ObjectGuid, Bot> bots;
inline std::map<ObjectGuid, Player*> players;
inline std::map<ObjectGuid, std::string> names;
inline std::vector<std::string> commands;   // every `.bot` text dispatched
inline std::vector<std::string> said;
inline uint32 nowMs = 1000;
}

namespace TortoiseBots
{
class BotMgr
{
public:
    static BotMgr& Instance() { static BotMgr mgr; return mgr; }
    bool IsBot(ObjectGuid guid) const { return fake::bots.count(guid) != 0; }
    bool IsOwnedBot(ObjectGuid guid) const { return IsBot(guid) && fake::bots[guid].owned; }
    bool LogoutRequested(ObjectGuid guid) const { return IsBot(guid) && fake::bots[guid].leaving; }
    uint32 AddingOwnerBnetOf(ObjectGuid guid) const { return IsBot(guid) ? fake::bots[guid].bnet : 0; }
    ObjectGuid MasterOf(ObjectGuid guid) const { return IsBot(guid) ? fake::bots[guid].master : ObjectGuid(); }
    MovementOrder MovementOrderOf(ObjectGuid guid) const { return IsBot(guid) ? fake::bots[guid].move : MovementOrder(); }
    void SetMovementOrder(ObjectGuid guid, MovementOrder const& order) { if (IsBot(guid)) fake::bots[guid].move = order; }
};

namespace player
{
inline void SetReplySink(std::vector<std::string>*) { }
inline void Dispatch(Player*, std::string const& command) { fake::commands.push_back(command); }
inline void Say(Player*, std::string const& line) { fake::said.push_back(line); }
}
}

struct CharacterCacheFake
{
    bool GetCharacterNameByGuid(ObjectGuid guid, std::string& name) const
    {
        auto const it = fake::names.find(guid);
        if (it == fake::names.end())
            return false;
        name = it->second;
        return true;
    }
};
inline CharacterCacheFake g_cacheFake;
#define sCharacterCache (&g_cacheFake)

struct ConfigFake { int GetIntDefault(char const*, int def) const { return def; } };
inline ConfigFake g_configFake;
#define sConfigMgr (&g_configFake)

namespace ObjectAccessor
{
inline Player* FindPlayer(ObjectGuid guid)
{
    auto const it = fake::players.find(guid);
    return it == fake::players.end() ? nullptr : it->second;
}
}

namespace GameTime
{
inline uint32 GetGameTimeMS() { return fake::nowMs; }
}

inline uint32 getMSTimeDiff(uint32 from, uint32 to) { return to - from; }
