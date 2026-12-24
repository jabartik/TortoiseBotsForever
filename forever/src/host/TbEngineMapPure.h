// The engine rule for a bot that stands on another map than its master, with no game type (a pure function: forever/tools/test_engine_map.cpp).
// TbBotMgr::Think asks it before it drops the brain of an alive bot.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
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
// it walking into a dungeon takes nobody along. Not one told to stay, not from farther off (`.bot summon` brings that one), and tried
// once per copy of the dungeon, so a refusal is not asked again every pass.
constexpr float kPortalFollowYd = 40.0f;
inline bool FollowsThroughPortal(bool masterIsPlayer, bool inHisParty, bool masterInInstance, bool botInInstance, bool alive, bool inCombat,
    bool stays, bool tried, float portalYd)
{
    return masterIsPlayer && inHisParty && masterInInstance && !botInInstance && alive && !inCombat && !stays && !tried &&
        portalYd <= kPortalFollowYd;
}

// Which door a bot takes to its player inside: of all the doors from the bot's map into his, the one whose far side is nearest
// him, once the bot stands at any of them (a dungeon with several wings has its doors in one place outside). A door past the
// bot's reach is not walked to: the entry takes it straight there. -1: the bot stands at no door.
struct PortalDoor
{
    float botYd = 0.0f;                 // the bot to the door outside
    float playerFromFarSideYd = 0.0f;   // the player to where the door lands
};
inline int PickPortalDoor(std::vector<PortalDoor> const& doors)
{
    int best = -1;
    bool atADoor = false;
    for (std::size_t i = 0; i < doors.size(); ++i)
    {
        atADoor = atADoor || doors[i].botYd <= kPortalFollowYd;
        if (best < 0 || doors[i].playerFromFarSideYd < doors[static_cast<std::size_t>(best)].playerFromFarSideYd)
            best = static_cast<int>(i);
    }
    return atADoor ? best : -1;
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

// A following bot far behind its player inside the same copy walks on to him in legs along the real path Outside dungeons nothing changes.
constexpr float kFarFollowYd = 100.0f;                 // nearer is the engine's own follow
constexpr float kFarLegYd = 60.0f;                     // one leg along the path
constexpr std::uint32_t kFarQueryMs = 1000;            // one path query a second and bot
constexpr std::uint32_t kFarCombatTellMs = 20000;
constexpr std::uint32_t kFarTellEveryMs = 60000;
inline bool FarFollowWalks(bool dungeonSameCopy, bool follows, bool alive, bool inCombat, bool busy, float yd)
{
    return dungeonSameCopy && follows && alive && !inCombat && !busy && yd > kFarFollowYd;
}

struct PathPoint3
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

// The point `legYd` along the path (its end when the path is shorter). The path's first point is the bot.
inline PathPoint3 LegOfPath(std::vector<PathPoint3> const& path, float legYd)
{
    float walked = 0.0f;
    for (std::size_t i = 1; i < path.size(); ++i)
    {
        PathPoint3 const& a = path[i - 1];
        PathPoint3 const& b = path[i];
        float const yd = std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y) + (b.z - a.z) * (b.z - a.z));
        if (walked + yd >= legYd && yd > 0.0f)
        {
            float const t = (legYd - walked) / yd;
            return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t };
        }
        walked += yd;
    }
    return path.empty() ? PathPoint3{} : path.back();
}

// The player is told when the bots cannot come (no path) or he fights and they are still behind, at most once a minute.
inline bool TellsBehind(bool noPath, std::uint32_t playerCombatMs, bool saidBefore, std::uint32_t sinceSaidMs)
{
    return (noPath || playerCombatMs > kFarCombatTellMs) && (!saidBefore || sinceSaidMs >= kFarTellEveryMs);
}

inline std::string BehindLine(std::vector<std::string> const& names, float yd)
{
    std::string list;
    for (std::string const& name : names)
        list += (list.empty() ? "" : ", ") + name;
    return list + (names.size() == 1 ? " is " : " are ") + std::to_string(static_cast<int>(yd)) + " yd behind (.bot summon brings them)";
}

// Whether a party's record of a dungeon copy is written (TbPartyCopy.h): only for a party with a real player, only the copy the
// party itself owns (never another group's), and only when the record says otherwise.
inline bool RemembersCopy(bool partyHasPlayer, bool ownedByParty, std::uint32_t instanceId, std::uint32_t recentId)
{
    return partyHasPlayer && ownedByParty && instanceId != 0 && instanceId != recentId;
}
}
