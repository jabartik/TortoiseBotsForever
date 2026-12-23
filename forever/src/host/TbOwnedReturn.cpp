// See TbOwnedReturn.h.
#include "host/TbCoreGlue.h"
#include "host/TbOwnedReturn.h"
#include "host/TbOwnedReturnPure.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "TbBotMgr.h"
#include "host/player/TbPlayerCmd.h"
#include "host/run/TbRun.h"

#include "CharacterCache.h"
#include "Chat.h"
#include "Config.h"
#include "GameTime.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Timer.h"
#include "WorldSession.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace ownedreturn
{
namespace
{
struct Memory
{
    std::vector<ObjectGuid> bots;
    std::string plan;               // his own run's plan (empty: none), the step it stood at (from 1) and its copy
    uint32 step = 0, map = 0, instance = 0;
    uint32 lostMs = 0;
    bool added = false;             // he is back and the bots were asked for
};

std::map<ObjectGuid, Memory> g_memories;      // by the player's character

uint32 Minutes()
{
    return uint32(std::clamp<int32>(sConfigMgr->GetIntDefault("TortoiseBots.Player.ReturnBotsMinutes", 0), 0, 1440));
}

bool Due(Memory const& memory)
{
    return StillDue(Minutes(), getMSTimeDiff(memory.lostMs, GameTime::GetGameTimeMS()));
}
}

void NoteLogout(Player* player)
{
    BotMgr& mgr = BotMgr::Instance();
    ObjectGuid const guid = player->GetGUID();
    WorldSession* const session = player->GetSession();
    if (mgr.IsBot(guid) || !session)
        return;
    Memory memory;
    // Lost again before all of them were back: the ones not in yet stay remembered.
    if (auto const old = g_memories.find(guid); old != g_memories.end() && old->second.added)
        memory = old->second;
    g_memories.erase(guid);
    if (Group* group = player->GetGroup())
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (mgr.IsOwnedBot(slot.guid) && mgr.AddingOwnerBnetOf(slot.guid) == session->GetBattlenetAccountId() &&
                std::find(memory.bots.begin(), memory.bots.end(), slot.guid) == memory.bots.end())
                memory.bots.push_back(slot.guid);
    if (!Remembers(Minutes(), false, session->PlayerDisconnected(), memory.bots.size()))
        return;                     // a `/logout` forgets what was remembered
    run::OwnRunOf(guid, memory.plan, memory.step, memory.map, memory.instance);
    memory.lostMs = GameTime::GetGameTimeMS();
    memory.added = false;
    g_memories[guid] = memory;
}

void NoteLogin(Player* player)
{
    auto const itr = g_memories.find(player->GetGUID());
    if (itr == g_memories.end())
        return;                     // another character of his, or nothing lost
    if (!Due(itr->second))
    {
        g_memories.erase(itr);
        return;
    }
    // `.bot add` itself, with its checks (limits, ownership, a party led by someone else); only its refusals are passed on.
    std::vector<std::string> replies;
    std::string names;
    TortoiseBots::player::SetReplySink(&replies);
    for (ObjectGuid const& bot : itr->second.bots)
    {
        std::string name;
        if (!sCharacterCache->GetCharacterNameByGuid(bot, name))
            continue;
        TortoiseBots::player::Dispatch(player, "add " + name);
        names += (names.empty() ? "" : ", ") + name;
    }
    TortoiseBots::player::SetReplySink(nullptr);
    TortoiseBots::player::Say(player, "TortoiseBots: you are back: adding your bots again: " + names);
    for (std::string const& reply : replies)
        if (reply.find(": refused ") != std::string::npos)
            TortoiseBots::player::Say(player, reply);
    itr->second.added = true;
    if (itr->second.plan.empty())
        g_memories.erase(itr);
}

void Update(std::uint32_t diffMs)
{
    static uint32 clockMs = 0;
    clockMs += diffMs;
    if (g_memories.empty() || clockMs < 1000)
        return;
    clockMs = 0;
    for (auto itr = g_memories.begin(); itr != g_memories.end();)
    {
        Memory const& memory = itr->second;
        if (!Due(memory))
        {
            itr = g_memories.erase(itr);
            continue;
        }
        // All of them in his party, and he and they in the run's copy.
        Player* const player = memory.added ? ObjectAccessor::FindPlayer(itr->first) : nullptr;
        if (!player || !player->GetGroup() || player->GetMapId() != memory.map || player->GetInstanceId() != memory.instance ||
            !std::all_of(memory.bots.begin(), memory.bots.end(), [player](ObjectGuid const& guid)
            {
                Player* const bot = ObjectAccessor::FindPlayer(guid);
                return bot && bot->GetGroup() == player->GetGroup() && bot->GetMap() == player->GetMap();
            }))
        {
            ++itr;
            continue;
        }
        ChatHandler(player->GetSession()).SendSysMessage(GoOnLine(memory.plan, memory.step,
            sConfigMgr->GetBoolDefault("TortoiseBots.Run.MidBindResume", false)).c_str());
        itr = g_memories.erase(itr);
    }
}
}
}

#else   // no engine: no `.bot add`, nothing to bring back

namespace TortoiseBots
{
namespace ownedreturn
{
void NoteLogout(Player*) { }
void NoteLogin(Player*) { }
void Update(std::uint32_t) { }
}
}

#endif
