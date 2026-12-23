// The engine rule for a bot that stands on another map than its master, with no game type (a pure function: forever/tools/test_engine_map.cpp).
// TbBotMgr::Think asks it before it drops the brain of an alive bot.
#pragma once

#include <cstdint>
#include <string>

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

// What the engine was told to hold when it was dropped (its player changed maps, or left): "stay" or "guard" by order or chat word, "travel"
// for a trip of its own, empty for a bot that follows. The engine alone knows a chat word, so without this the word went with it.
struct HeldMovement
{
    std::string movement;
    std::uint32_t mapId = 0;

    void Dropped(std::string const& engineHolds, std::uint32_t botMap)
    {
        movement = engineHolds;
        mapId = botMap;
    }

    // The mode the bot's next engine starts with, given once. Empty (it follows) on another map than the one it was told to hold.
    std::string Rebuilt(std::uint32_t botMap)
    {
        std::string const back = botMap == mapId && movement != "travel" ? movement : std::string();
        movement.clear();
        return back;
    }
};

// Whether the bot stays outside its player's dungeon. An order the engine has not run yet is the newest word; else what the engine holds, or
// held when it was dropped. An order it has run says nothing: a chat word after it is known to the engine only.
inline bool StaysOutside(std::string const& lastOrder, bool queued, std::string const& held)
{
    if (queued && (lastOrder == "follow" || lastOrder == "stay" || lastOrder == "guard"))
        return lastOrder != "follow";
    return !held.empty();
}

// Of the portals within reach of the bot, the one whose far side is nearest the player: two doors of one building can stand closer to each
// other than the bot stands to the one he used (Scarlet Monastery's Library and Armory, 23 yd apart, one map).
inline bool BetterPortal(float botYd, float playerFromFarSideYd, float bestFarSideYd)
{
    return botYd <= kPortalFollowYd && playerFromFarSideYd < bestFarSideYd;
}

// Whether a party's record of a dungeon copy is written (TbPartyCopy.h): only for a party with a real player, only the copy the
// party itself owns (never another group's), and only when the record says otherwise.
inline bool RemembersCopy(bool partyHasPlayer, bool ownedByParty, std::uint32_t instanceId, std::uint32_t recentId)
{
    return partyHasPlayer && ownedByParty && instanceId != 0 && instanceId != recentId;
}
}
