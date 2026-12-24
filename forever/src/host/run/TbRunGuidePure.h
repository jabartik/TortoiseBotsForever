// The player-tank guide (TortoiseBots.Run.PlayerTankGuide, default 0): the player is the party's tank and pulls, the bots
// follow, assist and heal him as outside a run, and the run only says which step is next and marks steps done. It gives no
// pull and no walk. Pure half; forever/tools/test_run_playerled.cpp runs it standalone, the host is TbRun.cpp.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace guide
{
constexpr std::size_t kNone = static_cast<std::size_t>(-1);

// Who gets the guide, asked only of the player who leads his own party and types the start: he names himself as tank, or
// names nobody, no bot can tank and he is a tank by role or talents. Everything else starts, or is refused, as before.
inline bool Wanted(bool keyOn, bool leadsParty, bool ownBinding, bool namesSelf, bool namesOther, bool botCanTank,
    bool classCanTank, bool playerIsTank)
{
    // leadsParty: a party he stands in and leads. ownBinding: he commanded it before this start, so only his name asks.
    if (!keyOn || !leadsParty || !classCanTank || namesOther)
        return false;
    return namesSelf || (!ownBinding && !botCanTank && playerIsTank);
}

// One plan step as the world reads this tick.
struct Sight
{
    bool shown = false;  // a pack, boss or object step of the party's team (moves and rests are his own walking)
    bool fight = false;  // a pack or boss
    bool needed = false; // a door, lever or key something later needs: never passed by a kill
    bool done = false;
    bool named = false;  // a boss or an object: said by name when a kill passes it
};

enum class Mark : std::uint8_t { Open, Done, Passed, Skipped };

struct State
{
    std::vector<Mark> mark;
    std::size_t current = kNone;
    bool read = false;
    // The host's: what it has said once.
    bool saidDead = false, saidSkip = false;
    std::string line; // the named step's chat line, the status note between waits
};

struct News
{
    std::size_t current = kNone; // the first open step
    bool changed = false;        // ... it is not the one of the last read
    std::size_t passed = 0;      // steps this read closed because he killed past them
    std::vector<std::size_t> named; // ... of them, the bosses and objects
    bool finished = false;
};

// A step is done when the world reads it done, whoever did it. A pack or boss that dies passes the open steps before it
// (never a `needed` one), so a pack he walked by hides nothing later. The first read passes nothing. While anybody of the
// party is dead nothing moves: the same step stays.
inline News Update(State& s, std::vector<Sight> const& steps, bool anyDead)
{
    News n;
    if (s.mark.size() != steps.size())
    {
        s = State();
        s.mark.assign(steps.size(), Mark::Open);
    }
    if (anyDead)
    {
        n.current = s.current;
        return n;
    }
    std::size_t killed = kNone;
    for (std::size_t i = 0; i < steps.size(); ++i)
        if (steps[i].shown && steps[i].done && s.mark[i] != Mark::Done)
        {
            if (s.read && steps[i].fight && s.mark[i] == Mark::Open)
                killed = i;
            s.mark[i] = Mark::Done;
        }
    if (killed != kNone)
        for (std::size_t i = 0; i < killed; ++i)
            if (steps[i].shown && !steps[i].needed && s.mark[i] == Mark::Open)
            {
                s.mark[i] = Mark::Passed;
                ++n.passed;
                if (steps[i].named)
                    n.named.push_back(i);
            }
    for (std::size_t i = 0; i < steps.size() && n.current == kNone; ++i)
        if (steps[i].shown && s.mark[i] == Mark::Open)
            n.current = i;
    n.changed = !s.read || n.current != s.current;
    n.finished = n.current == kNone;
    s.current = n.current;
    s.read = true;
    return n;
}

// `.bot run skip`: the named step is left out. False when none is named.
inline bool Skip(State& s)
{
    if (s.current >= s.mark.size() || s.mark[s.current] != Mark::Open)
        return false;
    s.mark[s.current] = Mark::Skipped;
    return true;
}

inline std::size_t Passed(State const& s)
{
    std::size_t n = 0;
    for (Mark const m : s.mark)
        n += m == Mark::Passed ? 1u : 0u;
    return n;
}

// Why the guide ends this tick, or null. Stop, the last step and the time limit end it elsewhere.
inline char const* EndReason(bool keyOn, bool playerHere, bool leadsHisParty, bool botInParty)
{
    if (!keyOn)
        return "the player-tank guide was switched off (TortoiseBots.Run.PlayerTankGuide)";
    if (!playerHere)
        return "you logged out";
    if (!leadsHisParty)
        return "the party no longer has you as its leader";
    if (!botInParty)
        return "the bot the run was started with left the party";
    return nullptr;
}

// What a kill passed, by name: at most three, then how many more.
inline std::string PassedLine(std::vector<std::string> const& names)
{
    std::string out = "TortoiseBots: passed: ";
    for (std::size_t i = 0; i < names.size() && i < 3; ++i)
        out += (i ? ", " : "") + names[i];
    if (names.size() > 3)
        out += " and " + std::to_string(names.size() - 3) + " more";
    return out + ".";
}

// What he has to do at a step: nothing to say for a pack or boss; an object is his, with the item it takes or gives
// (by name, empty for none).
inline std::string Todo(bool fight, bool loot, std::string const& item)
{
    if (fight)
        return std::string();
    std::string const with = item.empty() ? std::string() : std::string(loot ? " (take " : " (needs ") + item + ")";
    return "yours to do" + with + "; .bot run skip once done";
}

// The one chat line of a step. `where` is "30 yd NE", `count` the units of a pack (0: an object), `todo` what he has to do.
inline std::string Line(std::string const& what, std::size_t step, std::size_t count, std::string const& where, std::string const& todo)
{
    std::string out = "TortoiseBots: next: " + what;
    if (count > 1)
        out += ", " + std::to_string(count) + " of them";
    out += " (step " + std::to_string(step + 1) + "), " + where;
    if (!todo.empty())
        out += ": " + todo;
    return out + ".";
}
} // namespace guide
} // namespace run
} // namespace TortoiseBots
