// A party bot of a real player that was just added (`.bot add`) and waits for its placement: when the player stands in
// a dungeon, BotMgr::Think brings the bot in through the existing summon, once per login. When the rules do not allow
// it, the player reads one line with the reason and what to do, and the bot keeps its controller where it stands.
// Pure: no core types, tested by forever/tools/test_added_dungeon_join.cpp.
#pragma once

#include <cstdint>
#include <string>

namespace tbhost
{
namespace addedjoin
{
enum class Action : std::uint8_t
{
    None,               // not a just-added bot waiting for placement, or the player is not in a dungeon
    Wait,               // one side is loading, teleporting or not in the world yet
    Summon,             // call the existing summon into the player's copy
    RefuseBattleground, // the player or the bot is in a battleground or arena
    RefuseBench,        // an arena or dummy bench fight holds the bot
    RefusePartyFight,   // somebody of the party is fighting in the player's copy
    RefuseStay,         // a movement order keeps the bot outside the player's dungeon
};

struct Facts
{
    bool justAdded = false;             // an owned bot the player added
    bool placed = false;                // moved next to the player already
    bool inPartyOfRealPlayer = false;   // bot and real-player master are in the same party
    bool masterInDungeon = false;       // the master stands in a dungeon copy
    bool sameCopy = false;              // the bot already stands on the master's Map (the same instance)
    bool ready = false;                 // both in the world, neither teleporting, the bot is not in an entry
    bool battlegroundOrArena = false;
    bool benchFight = false;
    bool partyFighting = false;         // PartyInFight(master): somebody of the party fights in that copy
    bool staysOutside = false;          // PortalStaysOutside: a stay/guard order or a placement keeps it outside
};

inline Action Decide(Facts const& f)
{
    if (f.placed || !f.justAdded || !f.inPartyOfRealPlayer || !f.masterInDungeon || f.sameCopy)
        return Action::None;
    if (!f.ready)
        return Action::Wait;
    if (f.staysOutside)
        return Action::RefuseStay;
    if (f.battlegroundOrArena)
        return Action::RefuseBattleground;
    if (f.benchFight)
        return Action::RefuseBench;
    if (f.partyFighting)
        return Action::RefusePartyFight;
    return Action::Summon;
}

// What a refused entry can tell the player to do. The codes are the summon's own refusal codes (host/TbH4.cpp).
inline std::string SummonAction(std::string const& bot, std::string const& code)
{
    if (code == "already-on-map")
        return "Leave that dungeon copy first, then use .bot summon " + bot;
    if (code == "full")
        return "Use .bot summon " + bot + " when a place in the copy is free";
    if (code == "locked")
        return "Use .bot summon " + bot + " on a character not locked to another copy";
    if (code == "level" || code == "difficulty")
        return "Use .bot summon " + bot + " on a character that can enter that dungeon";
    return "Use .bot summon " + bot + " when it can enter";
}

struct Outcome
{
    bool message = false;     // one chat line to the player
    std::string reason;       // the rest of "TortoiseBots: <bot> did not follow you in: ..."
    bool controller = true;   // the bot keeps its default controller where it stands (or builds it on landing)
};

inline Outcome Resolve(Action action, bool summonStarted, std::string const& summonText, std::string const& summonCode,
    std::string const& bot)
{
    Outcome out;
    if (action == Action::None || action == Action::Wait)
        return out;
    if (action == Action::Summon && summonStarted)
        return out;   // it is brought in; the controller builds on landing
    out.message = true;
    switch (action)
    {
        case Action::RefuseBattleground:
            out.reason = "you or the bot are in a battleground or arena. Bring it out first, then use .bot summon " + bot;
            break;
        case Action::RefuseBench:
            out.reason = "an arena or bench fight holds the bot. Use .bot summon " + bot + " after the fight";
            break;
        case Action::RefusePartyFight:
            out.reason = "someone in your party is fighting in that copy. Use .bot summon " + bot + " after the fight";
            break;
        case Action::RefuseStay:
            out.reason = "a movement order keeps it outside. Use .bot summon " + bot + " when you want it inside";
            break;
        case Action::Summon:
        {
            std::string const why = summonText.empty() ? std::string("it cannot enter your dungeon") : summonText;
            out.reason = why + ". " + SummonAction(bot, summonCode);
            break;
        }
        default:
            break;
    }
    return out;
}
}
}
