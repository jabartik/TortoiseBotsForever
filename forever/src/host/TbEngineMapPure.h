// The engine rule for a bot that stands on another map than its master, with no game type (a pure function: forever/tools/test_engine_map.cpp).
// TbBotMgr::Think asks it before it drops the brain of an alive bot.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace TortoiseBots
{
// An ALIVE bot outside its master's map keeps its engine inside an instance its own party stands in (the engine follows the group's leader there and
// fights, and a party that entered while its commander stayed outside must not stand with its engine off after the worldport), and while a ride order
// holds its movement: the transport's own dock end must run even though the bot crossed the map without its master. Elsewhere the engine goes: its follow
// cannot path across maps, and the host's own catch-up teleport (open world only) is what reunites the bot with its master. A dead bot is not this rule's
// (it has its own, dead-engine one).
// A bot attacked in the open world keeps it too, until that fight ends: without its engine it never hits back and no stale-combat cure
// runs, so catch-up and `.bot summon` are refused `in-combat` for as long as the enemy stays (live 12-23: a priest, over four minutes).
inline bool EngineKeptOnOtherMap(bool alive, bool inInstance, bool partyHere, bool rideHoldsMove = false, bool inCombat = false)
{
    return alive && ((inInstance && partyHere) || rideHoldsMove || (!inInstance && inCombat));
}

// A DEAD bot outside its master's map keeps (or gets) its dead engine inside an instance its own party stands in (the
// dead kit answers a resurrection offered by a living member of the group) and outdoors too while its master is a real
// player still in the bot's group: the dead kit releases the body by the normal rule and accepts the party's
// resurrection. A bot master, a commander outside the group or a bot without a master passes false.
inline bool DeadEngineKeptOnOtherMap(bool dead, bool inInstance, bool partyHere, bool realMasterInGroup)
{
    return dead && ((inInstance && partyHere) || realMasterInGroup);
}

// An ALIVE bot left alone in an instance copy while its player already stands outside (another, non-instance map) keeps its
// controller there (defence, the dead kit's raise, a later summon); the usual exit wait and catch-up still take it out.
inline bool AloneInOldCopyKeepsController(bool alive, bool inInstance, bool partyHere, bool masterInInstance)
{
    return alive && inInstance && !partyHere && !masterInInstance;
}

// "Its party is here" for EngineKeptOnOtherMap, asked of ONE group member: a party stands beside the bot when a member that is ANOTHER character is in
// the world, not between maps, on the bot's exact map (the same Map object, so the same instance of it). The bot's own member row (a bot can lead its own
// group: ObjectAccessor::FindPlayer answers the bot itself) never counts, so a lone leader has no party; who leads the group says nothing about it, and a
// bot that leads its own group keeps its engine beside its members.
inline bool PartyMemberOnMap(bool isTheBot, bool inWorld, bool teleporting, bool sameMap)
{
    return !isTheBot && inWorld && !teleporting && sameMap;
}

// A bot's player went from the open world through a dungeon portal the bot stands by: the bot walks in after him (the host's own entry
// job, so the core's entry rules apply, with the player as its leader: only into his copy). Only a bot of his party: a commander outside
// it walking into a dungeon takes nobody along. Tried once per copy so a refusal is not asked again every pass.
constexpr float kPortalFollowYd = 40.0f;
inline bool PortalReturnAllowed(bool returnEnabled, bool fivePlayerInstance, std::uint32_t returnInstance,
    std::uint32_t playerInstance)
{
    return returnEnabled && fivePlayerInstance && returnInstance != 0 && returnInstance == playerInstance;
}

inline bool FollowsThroughPortal(bool masterIsPlayer, bool inHisParty, bool masterInInstance, bool botInInstance, bool alive,
    bool inCombat, bool stays, bool tried, float portalYd, bool returning = false)
{
    return masterIsPlayer && inHisParty && masterInInstance && !botInInstance && alive && !inCombat && !stays && !tried &&
        (returning || portalYd <= kPortalFollowYd);
}

// Which door a bot takes to its player inside: of all the doors from the bot's map into his, the one whose far side is nearest
// him, once the bot stands at any of them or is returning. The entry takes the bot straight through a door past its reach.
struct PortalDoor
{
    float botYd = 0.0f;                 // the bot to the door outside
    float playerFromFarSideYd = 0.0f;   // the player to where the door lands
};
inline int PickPortalDoor(std::vector<PortalDoor> const& doors, bool returning = false)
{
    int best = -1;
    bool atADoor = false;
    for (std::size_t i = 0; i < doors.size(); ++i)
    {
        atADoor = atADoor || doors[i].botYd <= kPortalFollowYd;
        if (best < 0 || doors[i].playerFromFarSideYd < doors[static_cast<std::size_t>(best)].playerFromFarSideYd)
            best = static_cast<int>(i);
    }
    return (returning || atADoor) ? best : -1;
}

// A joining bot's wing transfer waits while the player's party is in a fight and is tried again when it is quiet: never
// sent into the fight the player just pulled.
inline bool PortalTransferQuiet(bool partyInCombat)
{
    return !partyInCombat;
}

// A bot that came in through a portal to its player and still has a long way to him is summoned next to him, when the summon
// rules allow it: the same copy, the player alive, nobody of the party fighting, no boss fight.
constexpr float kEntrySummonYd = 150.0f;
constexpr std::uint32_t kEntryLoadingWaitMs = 15000;   // a player still loading is waited for this long
inline bool SummonsAfterEntry(float wayYd, bool sameCopy, bool playerAlive, bool partyInCombat, bool bossFight)
{
    return wayYd > kEntrySummonYd && sameCopy && playerAlive && !partyInCombat && !bossFight;
}

// The one line of a run that starts with members far away; empty with none.
inline std::string FarMembersLine(std::vector<std::string> const& names)
{
    std::string list;
    for (std::string const& name : names)
        list += (list.empty() ? "" : ", ") + name;
    return list.empty() ? list : "waiting for " + list + " (over 150 yd away)";
}

// A follower in the player's copy who is left behind: over kBehindYd away and no nearer for kBehindStillMs. The host only
// says so (BehindLine), at most once a minute; it moves nobody.
constexpr float kBehindYd = 150.0f;
constexpr float kBehindNearerYd = 5.0f;                // this much closer counts as coming
constexpr std::uint32_t kBehindStillMs = 20000;
constexpr std::uint32_t kBehindTellEveryMs = 60000;

struct BehindWatch
{
    float bestYd = 0.0f;                               // 0: not watched
    std::uint32_t stillMs = 0;
    bool Behind() const { return stillMs >= kBehindStillMs; }
};

// `stepMs` since the last look; `follows` is false for a bot told to stay, a dead one, or one a run leads.
inline void WatchBehind(BehindWatch& watch, bool follows, float yd, std::uint32_t stepMs)
{
    if (!follows || yd <= kBehindYd)
        watch = BehindWatch();
    else if (watch.bestYd == 0.0f || yd < watch.bestYd - kBehindNearerYd)
        watch = BehindWatch{ yd, 0 };
    else if (watch.stillMs < kBehindStillMs)
        watch.stillMs += stepMs;
}

inline std::string BehindLine(std::vector<std::string> const& names, float yd, bool playerAlive)
{
    std::string const yards = std::to_string(static_cast<int>(yd));
    if (!playerAlive)
        return "Your bots are up to " + yards + " yd behind you.";
    std::string list;
    for (std::string const& name : names)
        list += (list.empty() ? "" : ", ") + name;
    return list + (names.size() == 1 ? " is " : " are ") + yards + " yd behind (.bot summon brings them)";
}

constexpr std::uint32_t kPortalOutsideCollectMs = 2000;

template <class Guid>
struct PortalOutsideBatch
{
    std::vector<Guid> bots;

    void Add(std::uint32_t copy, std::uint32_t nowMs, Guid bot)
    {
        if (copy != _copy)
            bots.clear();
        if (_sent[copy] >= MaxLines)
            return;
        _copy = copy;
        if (bots.empty())
            _sinceMs = nowMs;
        if (std::find(bots.begin(), bots.end(), bot) == bots.end())
            bots.push_back(bot);
    }

    bool Due(std::uint32_t currentCopy, std::uint32_t nowMs)
    {
        if (currentCopy != _copy)
            bots.clear();
        return !bots.empty() && nowMs - _sinceMs >= kPortalOutsideCollectMs;
    }

    void Finish(bool sent, std::uint32_t nowMs)
    {
        if (sent && ++_sent[_copy] >= MaxLines)
            bots.clear();
        _sinceMs = nowMs;
    }

private:
    static constexpr unsigned MaxLines = 2;
    std::uint32_t _copy = 0;
    std::uint32_t _sinceMs = 0;
    std::map<std::uint32_t, unsigned> _sent;
};

inline std::string PortalOutsideLine(std::vector<std::string> const& names)
{
    if (names.empty())
        return {};
    std::string list = names.front();
    for (std::size_t i = 1; i < names.size(); ++i)
        list += (i + 1 == names.size() ? " and " : ", ") + names[i];
    bool const one = names.size() == 1;
    list += one ? " is" : " are";
    list += " still outside because no entrance is within " +
        std::to_string(static_cast<int>(kPortalFollowYd)) + " yd. ";
    return list + (one ? "Bring it" : "Bring them") + " with .bot summon " + names.front() +
        (one ? "." : " (one name at a time).");
}

// Whether a party's record of a dungeon copy is written (TbPartyCopy.h): only for a party with a real player, only the copy the
// party itself owns (never another group's), and only when the record says otherwise.
inline bool RemembersCopy(bool partyHasPlayer, bool ownedByParty, std::uint32_t instanceId, std::uint32_t recentId)
{
    return partyHasPlayer && ownedByParty && instanceId != 0 && instanceId != recentId;
}
}
