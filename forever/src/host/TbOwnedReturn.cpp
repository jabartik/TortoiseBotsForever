// See TbOwnedReturn.h.
#include "host/TbCoreGlue.h"
#include "host/TbOwnedReturn.h"
#include "host/TbOwnedReturnPure.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "TbBotMgr.h"
#include "host/player/TbPlayerCmd.h"

#include "CharacterCache.h"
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
    std::map<ObjectGuid, MovementOrder> moves;      // what he last told each: it stands when they are back
    uint32 lostMs = 0;
    bool added = false;             // he is back and the bots were asked for
};

std::map<ObjectGuid, Memory> g_memories;      // by the player's character

uint32 Minutes()
{
    return uint32(std::clamp<int32>(sConfigMgr->GetIntDefault("TortoiseBots.Player.ReturnBotsMinutes", 10), 0, 1440));
}

bool Due(Memory const& memory)
{
    return StillDue(Minutes(), getMSTimeDiff(memory.lostMs, GameTime::GetGameTimeMS()));
}

// His bot now: an owned bot of his account that he (or a run's tank of his) masters, and not on its way out.
bool StillHis(BotMgr& mgr, ObjectGuid bot, ObjectGuid player, uint32 bnet)
{
    ObjectGuid const master = mgr.MasterOf(bot);   // his, or a run's follower of his tank: not his second client's
    return mgr.IsOwnedBot(bot) && !mgr.LogoutRequested(bot) && mgr.AddingOwnerBnetOf(bot) == bnet &&
        (master == player || mgr.MasterOf(master) == player);
}
}

void Forget(ObjectGuid bot)
{
    for (auto itr = g_memories.begin(); itr != g_memories.end();)
    {
        Memory& memory = itr->second;
        memory.bots.erase(std::remove(memory.bots.begin(), memory.bots.end(), bot), memory.bots.end());
        memory.moves.erase(bot);
        itr = memory.bots.empty() ? g_memories.erase(itr) : std::next(itr);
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
    // Lost again before all of them were back: this record replaces the older one. Of that one only the bots still his (the ones not
    // in the party yet) are kept, each with the word the host holds for it now, never the word noted then.
    if (auto const old = g_memories.find(guid); old != g_memories.end() && old->second.added)
        for (ObjectGuid const& bot : old->second.bots)
            if (StillHis(mgr, bot, guid, session->GetBattlenetAccountId()))
            {
                memory.bots.push_back(bot);
                memory.moves[bot] = mgr.MovementOrderOf(bot);
            }
    g_memories.erase(guid);
    if (Group* group = player->GetGroup())
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (StillHis(mgr, slot.guid, guid, session->GetBattlenetAccountId()) &&
                std::find(memory.bots.begin(), memory.bots.end(), slot.guid) == memory.bots.end())
            {
                memory.bots.push_back(slot.guid);
                memory.moves[slot.guid] = mgr.MovementOrderOf(slot.guid);
            }
    if (!Remembers(Minutes(), false, session->PlayerDisconnected(), memory.bots.size()))
        return;                     // a `/logout` forgets what was remembered
    memory.lostMs = GameTime::GetGameTimeMS();
    memory.added = false;
    g_memories[guid] = memory;
}

void NoteLogin(Player* player)
{
    // A bot logs in too: a remembered character added as a bot from another of his must not add the rest in its own name.
    if (BotMgr::Instance().IsBot(player->GetGUID()))
        return;
    auto const itr = g_memories.find(player->GetGUID());
    if (itr == g_memories.end())
        return;                     // another character of his, or nothing lost
    if (!Due(itr->second))
    {
        g_memories.erase(itr);
        return;
    }
    // `.bot add` itself, with its checks (limit, already online, ownership, a party led by someone else). A bot it refuses is said
    // with the refusal and not waited for.
    std::vector<ObjectGuid> asked;
    std::vector<std::string> refusals;
    std::string names;
    for (ObjectGuid const& bot : itr->second.bots)
    {
        std::string name;
        if (!sCharacterCache->GetCharacterNameByGuid(bot, name))
            continue;
        std::vector<std::string> replies;
        TortoiseBots::player::SetReplySink(&replies);
        TortoiseBots::player::Dispatch(player, "add " + name);
        TortoiseBots::player::SetReplySink(nullptr);
        auto const refused = std::find_if(replies.begin(), replies.end(),
            [](std::string const& reply) { return reply.find(": refused ") != std::string::npos; });
        if (refused != replies.end())
        {
            refusals.push_back(*refused + " (" + name + ")");
            continue;
        }
        asked.push_back(bot);
        BotMgr::Instance().SetMovementOrder(bot, itr->second.moves[bot]);
        names += (names.empty() ? "" : ", ") + name;
    }
    if (!asked.empty())
        TortoiseBots::player::Say(player, "TortoiseBots: you are back: adding your bots again: " + names);
    for (std::string const& refusal : refusals)
        TortoiseBots::player::Say(player, refusal);
    itr->second.bots = asked;
    itr->second.added = true;
    if (asked.empty())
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
        Memory& memory = itr->second;
        if (!Due(memory))
        {
            itr = g_memories.erase(itr);
            continue;
        }
        // A bot seen in his party again is waited for no longer: put out of it later, the next lost connection does not bring it back.
        Player* const player = memory.added ? ObjectAccessor::FindPlayer(itr->first) : nullptr;
        if (player && player->GetGroup())
            memory.bots.erase(std::remove_if(memory.bots.begin(), memory.bots.end(), [player](ObjectGuid const& guid)
                {
                    Player* const bot = ObjectAccessor::FindPlayer(guid);
                    return bot && bot->GetGroup() == player->GetGroup();
                }), memory.bots.end());
        // All of them in his party.
        if (!player || !memory.bots.empty())
        {
            ++itr;
            continue;
        }
        TortoiseBots::player::Say(player, kBackLine);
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
void Forget(ObjectGuid) { }
void Update(std::uint32_t) { }
}
}

#endif
