// The player's last movement order to a bot: one value per bot in the host (BotMgr), with no game type (forever/tools/test_engine_map.cpp).
// Written only by an order of a player (chat word, `.bot`, group order, summon) that was carried out, and cleared when his master changes.
// Never by a run's hold, a pull, a placement, a role change or a loaded strategy, and never used up: whoever needs to know how the player
// wants the bot to move (a new engine, a dungeon door, a run's or a placement's end, a settings save) reads it here.
#pragma once

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace TortoiseBots
{
struct MovementOrder
{
    std::string word;           // empty (none: as the bot's saved settings have it) | follow | stay | guard
    std::uint32_t map = 0;      // where it was given; the point is the guard's
    float x = 0.0f, y = 0.0f, z = 0.0f;

    bool Holds() const { return word == "stay" || word == "guard"; }

    // `verb`: a chat word, a host order's verb or a list of strategy edits ("-follow,+stay"). One that moves nobody changes nothing.
    void Given(std::string const& verb, std::uint32_t atMap, float atX, float atY, float atZ)
    {
        if (std::size_t const comma = verb.find(','); comma != std::string::npos)
        {
            Given(verb.substr(0, comma), atMap, atX, atY, atZ);
            Given(verb.substr(comma + 1), atMap, atX, atY, atZ);
            return;
        }
        auto const in = [&verb](std::initializer_list<char const*> words)
        { return std::any_of(words.begin(), words.end(), [&verb](char const* w) { return verb == w; }); };
        if (in({ "stay", "+stay", "come", "move-direct" }))
            word = "stay";
        else if (in({ "guard", "+guard" }))
            word = "guard";
        else if (in({ "follow", "+follow", "free", "freemove", "+free", "wander", "+wander", "flee", "goaway", "grind" }) ||
            (word == "stay" && in({ "-stay", "attack", "assist", "focus", "pull", "pullback" })) || (word == "guard" && verb == "-guard"))
            word = "follow";
        else if (verb != "landed" || !Holds())      // "landed": a summon it was told to hold after
            return;
        map = atMap; x = atX; y = atY; z = atZ;
    }

    // Alive on another map than the one it was told to hold on, it went along with its player: that hold is over for good.
    void WentAlong(std::uint32_t botMap, bool alive)
    {
        if (alive && Holds() && map != botMap)
            word = "follow";
    }

    // The word on that map: told to hold on another one, it follows.
    std::string On(std::uint32_t botMap) const { return Holds() && map != botMap ? "follow" : word; }
};

// Whether an order is the player's own word: not the run's, not a placement's walk or its upkeep, and one that worked.
inline bool PlayersMovementOrder(bool fromRun, bool placement, std::string const& result)
{
    return !fromRun && !placement && result == "ok";
}

// What a host order says about movement: an edit of the non-combat strategies is its text, any other its verb.
inline std::string const& OrderWord(std::string const& verb, std::string const& arg)
{
    return verb == "nc" ? arg : verb;
}

// Whether the bot stays outside its player's dungeon: an order its engine has not run yet is the newest word, else a placement or the kept word.
inline bool StaysOutside(std::string const& lastOrder, bool queued, bool placed, std::string const& word)
{
    bool const newer = queued && (lastOrder == "follow" || lastOrder == "stay" || lastOrder == "guard");
    std::string const& newest = newer ? lastOrder : word;
    return (placed && !newer) || newest == "stay" || newest == "guard";
}

// The movement modes a settings save writes: the player's word. `lent`: a run or a placement holds the bot, so a stay in the engine is not his.
inline void SavedMovement(std::vector<std::string>& modes, std::string const& word, bool lent)
{
    if (word == "stay" || word == "guard")
    {
        modes.erase(std::remove_if(modes.begin(), modes.end(), [](std::string const& s)
            { return s == "follow" || s == "wander" || s == "stay" || s == "guard"; }), modes.end());
        modes.push_back(word);
    }
    else if (lent || word == "follow")
        std::replace(modes.begin(), modes.end(), std::string("stay"), std::string("follow"));
}
}
