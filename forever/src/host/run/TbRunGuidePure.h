// The player-tank guide (TortoiseBots.Run.PlayerTankGuide, default 0): the player is the party's tank and pulls, the bots
// follow, assist and heal him as outside a run, and the run only says which step is next and marks steps done. It gives no
// pull and no walk. Pure half; forever/tools/test_run_playerled.cpp runs it standalone, the host is TbRun.cpp.
#pragma once

#include "../../../../ai/playerbot/DungeonPlanPolicy.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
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
    bool absent = false; // a pack or boss that is not there now (not spawned): not named, and not a kill
    bool beside = false; // he stands within kWalkedPastYd of it now, on its floor
    bool room = false;   // a wait_clear row: it closes by itself, at its turn, when `clear`
    bool clear = false;  // ... nothing hostile lives in its radius
};

// A bot the guide may hold or send back to his player: the run's own start roster (its leader or a bound bot) and still a
// member of the party. A bot that joined after the start, or left, is none of the guide's own.
inline bool OwnsBot(bool isLeader, bool inStartRoster, bool inParty)
{
    return (isLeader || inStartRoster) && inParty;
}

// The guide's hold at the door is lifted: the run's hold is always given back, but only a bot the guide owns is sent
// to follow the player (a bot that left or joined later is never sent to him). The player's own movement order stands.
enum class LiftAction : std::uint8_t { None, ClearHold, FollowAndClear };
inline LiftAction Lift(bool owns, bool runHoldActive, bool playerOrderHolds)
{
    if (!runHoldActive || playerOrderHolds)
        return LiftAction::None;
    return owns ? LiftAction::FollowAndClear : LiftAction::ClearHold;
}

// The wait at the door: what to do with one bot while its player is dead or away.
enum class AtDoor : std::uint8_t { Leave, Hold, Lift };
// `playerIn`: alive in the instance; `playerInside`: in the instance, alive or dead. `botUp`: alive in the instance now;
// `botWasOut`: it has been dead or outside since he went; `held`: the guide holds it already.
inline AtDoor Door(bool playerIn, bool playerInside, bool botUp, bool botWasOut, bool held)
{
    if (playerIn)
        return held ? AtDoor::Lift : AtDoor::Leave;
    if (held || !botUp)
        return AtDoor::Leave;
    // He lies inside: the bots that never left him stay with him and raise him.
    return !playerInside || botWasOut ? AtDoor::Hold : AtDoor::Leave;
}

// One pack row as the world reads it (TbRunGuideUnitPure.h StandFor).
struct Unit
{
    std::uint32_t spawnId = 0;  // the spawn that really stands for the row, 0: the row resolves to none
    std::uint32_t entry = 0;    // ... and what it is
    bool alive = false, dead = false, unseen = false;
    bool pooledOut = false;     // its pool picked nothing at its point
};

struct Pack
{
    std::vector<std::uint32_t> living;  // the entry of each distinct spawn that is up, or unseen
    bool known = false;                 // a row resolves to a spawn
    bool anyDead = false;
    bool pooledOut = true;              // every such row is pooled out
};

inline Pack CountPack(std::vector<Unit> const& units)
{
    Pack p;
    std::set<std::uint32_t> seen;       // a patrol row resolves to its pack row's spawn: one mob
    for (Unit const& u : units)
    {
        if (!u.spawnId)
            continue;
        p.known = true;
        p.pooledOut = p.pooledOut && u.pooledOut;
        p.anyDead = p.anyDead || u.dead;
        if ((u.alive || u.unseen) && seen.insert(u.spawnId).second)
            p.living.push_back(u.entry);
    }
    return p;
}

// What a pull's line names: the plan's creature while one of it stands, else what does stand there.
inline std::uint32_t Named(Pack const& p, std::uint32_t planned)
{
    for (std::uint32_t const entry : p.living)
        if (entry == planned)
            return planned;
    return p.living.empty() ? planned : p.living.front();
}

// A pack or boss step from its rows. A pack whose rows are all dead or not spawned closes by itself: with a body it was
// killed, without one it is absent. A boss keeps the world's own done read (`s.done` as given: his adds' bodies are not
// his) and is absent only when his pool picked nothing, never because a script has yet to bring him.
inline void Judge(Sight& s, Pack const& p, bool boss)
{
    if (!p.known)
        return;
    bool const none = p.living.empty();
    if (boss)
    {
        s.absent = none && p.pooledOut && !s.done;
        return;
    }
    s.done = none && p.anyDead;
    s.absent = none && !p.anyDead;
}

constexpr float kWalkedPastYd = 30.0f;        // a step he has been this close to, on its floor, may count as walked past
constexpr std::uint32_t kDeadSettleMs = 3000;  // the dead line waits this long after the last death, to name them all

// Who was down, and whether the line named them.
struct Deaths
{
    std::set<std::string> seen;
    std::uint32_t lastNewMs = 0;
    bool said = false;
};

// Whether the dead line is due: once, kDeadSettleMs after the last death, and again only when somebody else goes down.
inline bool DeadLineDue(Deaths& d, std::vector<std::string> const& names, std::uint32_t nowMs)
{
    if (names.empty())
    {
        d = Deaths();
        return false;
    }
    for (std::string const& name : names)
        if (d.seen.insert(name).second)
        {
            d.lastNewMs = nowMs;
            d.said = false;
        }
    if (d.said || nowMs - d.lastNewMs < kDeadSettleMs)
        return false;
    d.said = true;
    return true;
}

// The names, four at most.
inline std::string DeadNames(std::vector<std::string> const& names)
{
    std::string out;
    for (std::size_t i = 0; i < names.size() && i < 4; ++i)
        out += (i ? ", " : "") + names[i];
    if (names.size() > 4)
        out += " and " + std::to_string(names.size() - 4) + " more";
    return out;
}

// Whether a row asks anything of the player. The rest (walks, rests, holds) are never named and close at once; a loot row
// asks only when something later needs its item.
inline bool Asks(ai::PlanStepKind kind, bool neededLater)
{
    using K = ai::PlanStepKind;
    switch (kind)
    {
        case K::Pull: case K::Boss: case K::Open: case K::UseOn: case K::UseItem: case K::WaitObject: case K::WaitClear:
        case K::Ritual: case K::Gossip: case K::Quest: case K::Lua:
            return true;
        case K::Loot:
            return neededLater;
        default:
            return false;
    }
}

// The player's words for a row, from what it is about (`name`, may be empty): never the row's comment or kind name.
// Every kind has plain words (walks, rests and holds are not named by the guide, but a start line names any step).
inline std::string What(ai::PlanStepKind kind, std::string const& name, bool door)
{
    using K = ai::PlanStepKind;
    auto const of = [&name](char const* verb, char const* unnamed)
    {
        return verb + (name.empty() ? std::string(unnamed) : name);
    };
    switch (kind)
    {
        case K::Pull: return of("pull ", "the pack");
        case K::Boss: return of("boss ", "of this place");
        case K::Open: return of("open ", "the door");
        case K::WaitObject: return door ? of("open ", "the door") : of("use ", "it");
        case K::UseOn: case K::UseItem: case K::Ritual: return of("use ", "it");
        case K::Gossip: case K::Quest: return of("talk to ", "them");
        case K::Loot: return of("loot ", "it");
        case K::WaitClear: return name.empty() ? std::string("clear the room") : "clear the room, " + name + " is left";
        case K::Move: case K::MoveDirect: return std::string("move");
        case K::Rest: return std::string("rest");
        case K::Hold: return std::string("hold");
        case K::Portal: return std::string("portal");
        case K::Lua: return std::string("event");
        case K::Sneak: return std::string("sneak");
        default: return std::string("step");
    }
}

// ---- the plan's levers, talks and events: a bot of his party does them (#1318) ----
enum class Deed : std::uint8_t { None, Open, Talk, UseOn, Use, Ritual, Event, Quest };

inline Deed DeedOf(ai::PlanStepKind kind)
{
    using K = ai::PlanStepKind;
    switch (kind)
    {
        case K::Open: return Deed::Open;
        case K::Gossip: return Deed::Talk;
        case K::UseOn: return Deed::UseOn;
        case K::UseItem: return Deed::Use;
        case K::Ritual: return Deed::Ritual;
        case K::Lua: return Deed::Event;
        case K::Quest: return Deed::Quest;
        default: return Deed::None;
    }
}

// A quest is his own: no bot is sent.
inline bool BotsDo(Deed deed) { return deed != Deed::None && deed != Deed::Quest; }

// The run's own order for it (DungeonRunPolicy.h TaskStep, GossipStep, UseOnStep, RitualStep). `object` is the row's
// "entry:<id>@x,y,z"; `bots` the one sent, a ritual's all of them. "" when there is no order for it.
inline std::string Order(Deed deed, std::uint32_t entry, std::uint32_t item, std::uint32_t param, std::string const& object,
    std::vector<std::string> const& bots)
{
    if (bots.empty())
        return std::string();
    std::string const& bot = bots.front();
    switch (deed)
    {
        case Deed::Open: return "open " + object + " " + bot;
        case Deed::Talk: return "gossip " + std::to_string(entry) + " " + bot + " " + std::to_string(param);
        case Deed::UseOn: return "use " + std::to_string(item) + " " + bot + " " + object;
        case Deed::Use: return "use " + std::to_string(entry) + " " + bot;
        case Deed::Ritual:
        {
            std::string out = "ritual " + object;
            for (std::string const& name : bots)
                out += " " + name;
            return out;
        }
        default: return std::string();
    }
}

constexpr float kActYd = kWalkedPastYd;            // he is at the step: a bot may be sent
constexpr float kActStopYd = 60.0f;                // ... and is called back when he is farther
constexpr float kActBotYd = 40.0f;                 // a bot this near the spot may be sent
constexpr std::uint32_t kAskEveryMs = 30000;
constexpr std::uint32_t kActRetryMs = 5000;
constexpr std::uint32_t kActTries = 3;

enum class Why : std::uint8_t { None, Quest, Locked, NobodyCan, NoneFree, Failed, Enemies, NoScripts };
enum class Act : std::uint8_t { Wait, Start, Stop, Done, Ask };

// The named step as the world reads it for a bot's deed.
struct ActObs
{
    bool near = false;          // he stands at it
    bool left = false;          // ... or has gone on, farther than kActStopYd
    bool fight = false;         // anybody of the party fights
    bool ordered = false;       // the working bot got an order that is not the task's
    bool keyed = false;         // a lock: an item or a skill
    bool keys = false;          // AiPlayerbot.DungeonRunBotKeysForPlayers
    bool able = false;          // a living bot of the party can do it at all
    bool ready = false;         // ... one is near and free (a ritual: enough of them)
    bool enemies = false;       // a sleeping pack would wake at the spot
    bool busy = false;          // the task runs
    int reply = 0;              // 0 none yet, 1 done, 2 failed
    bool scripts = false;       // Event: the run hooks are up
    bool skipNoScripts = false; // ... the row goes on without them
    std::uint32_t eventMs = 0;  // ... and how long its event takes
};

struct ActState
{
    std::size_t step = kNone;
    bool running = false;
    bool said = false;              // the line that says what happens, once a step
    std::uint32_t tries = 0;
    std::uint32_t startedMs = 0;
    std::uint32_t failedMs = 0;
    std::uint32_t idleMs = 0;       // since when he has stood there with no bot free (0: not so)
    bool asked = false;
    std::uint32_t askedMs = 0;
    Why why = Why::None;
    std::set<std::size_t> once;     // rows started once a run: a second use of a Gong summons a second boss
    // The host's: the bot sent ("" for an event), its order, and why the last try failed (the order's code).
    std::string bot, order, code;
};

// Another step is named: the deed starts over. The host has called the bot of the old one back.
inline void Retarget(ActState& a, std::size_t step)
{
    std::set<std::size_t> once;
    once.swap(a.once);
    a = ActState();
    a.once.swap(once);
    a.step = step;
}

inline void Failed(ActState& a, std::uint32_t nowMs)
{
    a.running = false;
    ++a.tries;
    a.failedMs = nowMs;
}

// An order the executor refused: nothing was sent, so a row that is started once may be asked again.
inline void Refused(ActState& a, std::uint32_t nowMs)
{
    a.once.erase(a.step);
    Failed(a, nowMs);
}

inline Act Decide(ActState& a, Deed deed, ActObs const& o, std::uint32_t nowMs)
{
    if (deed == Deed::None)
        return Act::Wait;
    if (a.running)
    {
        if (deed == Deed::Event)    // the script's own: its fights do not stop it
        {
            if (o.reply != 2 && nowMs - a.startedMs < o.eventMs)
                return Act::Wait;
            a.running = false;
            return Act::Done;
        }
        if (o.reply == 1)
        {
            a.running = false;
            return Act::Done;
        }
        if (o.reply == 2)
        {
            Failed(a, nowMs);
            return Act::Wait;
        }
        if (o.fight || o.left || o.ordered)
        {
            a.running = false;
            if (o.ordered)
                Failed(a, nowMs);       // else it would take the bot from his order again and again
            return Act::Stop;
        }
        if (!o.busy)
            a.running = false;          // cancelled by the run (a pause): no try
        return Act::Wait;
    }
    if (o.ready || !o.near || o.fight)
        a.idleMs = 0;
    if (!o.near || o.fight)
        return Act::Wait;
    Why why = Why::None;
    if (deed == Deed::Quest)
        why = Why::Quest;
    else if (deed == Deed::Event)
    {
        if (a.once.count(a.step))
            return Act::Done;
        if (!o.scripts)
        {
            if (o.skipNoScripts)
                return Act::Done;
            why = Why::NoScripts;
        }
    }
    else if (o.keyed && !o.keys)
        why = Why::Locked;
    else if (!o.able)
        why = Why::NobodyCan;
    else if (a.tries >= kActTries || a.once.count(a.step))
        why = Why::Failed;
    else if (o.enemies)
        why = Why::Enemies;
    if (why == Why::None && !o.ready)   // told to stay, or left behind: not for ever without a word
    {
        if (!a.idleMs)
            a.idleMs = nowMs ? nowMs : 1;
        if (nowMs - a.idleMs >= kAskEveryMs)
            why = Why::NoneFree;
    }
    if (why != Why::None)
    {
        if (a.asked && nowMs - a.askedMs < kAskEveryMs)
            return Act::Wait;
        a.asked = true;
        a.askedMs = nowMs;
        a.why = why;
        return Act::Ask;
    }
    if (!o.ready || (a.tries && nowMs - a.failedMs < kActRetryMs))
        return Act::Wait;
    a.running = true;
    a.startedMs = nowMs;
    if (deed == Deed::UseOn || deed == Deed::Event)
        a.once.insert(a.step);
    return Act::Start;
}

// The one line that says what happens. `name`: the object, creature or item the step is about; `item`: what is used on it.
inline std::string DoingLine(Deed deed, std::vector<std::string> const& bots, std::string const& name, std::string const& item,
    std::size_t step)
{
    std::string const at = " (step " + std::to_string(step + 1) + ").";
    if (deed == Deed::Event || bots.empty())
        return "TortoiseBots: the event of step " + std::to_string(step + 1) + " starts.";
    std::string who = bots.front();
    for (std::size_t i = 1; i < bots.size(); ++i)
        who += (i + 1 == bots.size() ? " and " : ", ") + bots[i];
    std::string const thing = name.empty() ? std::string("it") : name;
    switch (deed)
    {
        case Deed::Open: return "TortoiseBots: " + who + " opens " + (name.empty() ? std::string("the door") : name) + at;
        case Deed::Talk: return "TortoiseBots: " + who + " talks to " + (name.empty() ? std::string("them") : name) + at;
        case Deed::UseOn: return "TortoiseBots: " + who + " uses " + (item.empty() ? std::string("an item") : item) + " on " + thing + at;
        default: return "TortoiseBots: " + who + (bots.size() > 1 ? " use " : " uses ") + thing + at;
    }
}

// No bot can: what he has to click and where. `item`: the key or the item used; `carrier`: a bot that holds it ("" none).
inline std::string AskLine(Deed deed, Why why, std::string const& name, std::string const& item, std::string const& carrier,
    std::string const& where, std::size_t step)
{
    if (why == Why::NoScripts)
        return "TortoiseBots: the event of step " + std::to_string(step + 1) +
            " cannot start, the server's scripts for it are not running; .bot run skip goes on.";
    std::string click;
    switch (deed)
    {
        case Deed::Talk:
        case Deed::Quest: click = "talk to " + (name.empty() ? std::string("them") : name); break;
        case Deed::UseOn:
            click = "use " + (item.empty() ? std::string("the item") : item) + " on " + (name.empty() ? std::string("it") : name);
            break;
        case Deed::Use: click = "use " + (name.empty() ? std::string("the item") : name); break;
        case Deed::Open: click = "click " + (name.empty() ? std::string("the door") : name); break;
        default: click = "click " + (name.empty() ? std::string("it") : name); break;
    }
    std::string const what = deed == Deed::Use ? name : item;
    std::string reason;
    switch (why)
    {
        case Why::Quest: reason = "the quest is yours"; break;
        case Why::Locked: reason = "it is locked and needs " + (item.empty() ? std::string("a key or a skill") : item); break;
        case Why::NobodyCan:
            reason = "no bot can do it" + (what.empty() ? std::string() : " (none carries " + what + ")");
            break;
        case Why::NoneFree: reason = "no bot of yours is free beside it"; break;
        case Why::Enemies: reason = "enemies stand too near for a bot"; break;
        default: reason = "a bot tried and could not"; break;
    }
    if (!carrier.empty())
        reason += " (" + carrier + " carries it)";
    return "TortoiseBots: " + click + " yourself, " + where + " (step " + std::to_string(step + 1) + "): " + reason +
        "; .bot run skip once done.";
}

enum class Mark : std::uint8_t { Open, Done, Passed, Skipped };

struct State
{
    std::vector<Mark> mark;
    std::vector<bool> been;      // he has stood near the step
    std::size_t current = kNone;
    bool read = false;
    // The host's: what it has said once.
    bool saidSkip = false;
    Deaths dead;
    std::string line; // the named step's chat line, the status note between waits
    ActState act;     // the named step's deed (#1318)
};

struct News
{
    std::size_t current = kNone; // the first open step
    bool changed = false;        // ... it is not the one of the last read
    std::size_t passed = 0;      // steps this read closed because he killed past them
    std::vector<std::size_t> named; // ... of them, the bosses and objects
    bool finished = false;
};

// A step is done when the world reads it done, whoever did it. A pack or boss that dies passes the open steps before it that
// he has stood near (never a `needed` one), so a pack he walked by hides nothing later. An absent one is not named, and a later kill closes it
// without a word. Only an open step takes the done mark: one already passed or skipped keeps that mark, so a boss passed and
// killed later still counts as passed. The first read passes nothing. While anybody of the party is dead nothing moves: the same step stays.
inline News Update(State& s, std::vector<Sight> const& steps, bool anyDead)
{
    News n;
    if (s.mark.size() != steps.size())
    {
        s = State();
        s.mark.assign(steps.size(), Mark::Open);
        s.been.assign(steps.size(), false);
    }
    for (std::size_t i = 0; i < steps.size(); ++i)
        if (steps[i].beside)
            s.been[i] = true;
    if (anyDead)
    {
        n.current = s.current;
        return n;
    }
    std::size_t killed = kNone;
    for (std::size_t i = 0; i < steps.size(); ++i)
        if (steps[i].shown && steps[i].done && s.mark[i] == Mark::Open)
        {
            if (s.read && steps[i].fight)
                killed = i;
            s.mark[i] = Mark::Done;
        }
    if (killed != kNone)
        for (std::size_t i = 0; i < killed; ++i)
            if (steps[i].shown && !steps[i].needed && s.mark[i] == Mark::Open)
            {
                if (steps[i].absent)
                {
                    s.mark[i] = Mark::Done;
                    continue;
                }
                if (!s.been[i])
                    continue;        // never near it: a kill further on closes only its own row
                s.mark[i] = Mark::Passed;
                ++n.passed;
                if (steps[i].named)
                    n.named.push_back(i);
            }
    for (std::size_t i = 0; i < steps.size() && n.current == kNone; ++i)
        if (steps[i].shown && !steps[i].absent && s.mark[i] == Mark::Open)
        {
            if (steps[i].room && steps[i].clear)
                s.mark[i] = Mark::Done;     // its turn, and nothing is left in it
            else
                n.current = i;
        }
    n.changed = !s.read || n.current != s.current;
    n.finished = n.current == kNone;
    s.current = n.current;
    s.read = true;
    return n;
}

// The named step's line, built on every tick: the yards and the direction are from where he stands now. Returns what chat
// gets: the line when the step is new, else nothing.
template <class Build>
std::string Name(State& s, News const& n, Build&& build)
{
    s.line = build(n.current);
    return n.changed ? s.line : std::string();
}

inline std::string SkippedLine(std::size_t step)
{
    return "TortoiseBots: skipped step " + std::to_string(step + 1) + ".";
}

// A bot's deed closes the named step: a talk with no door beside it never reads done.
inline bool Close(State& s)
{
    if (s.current >= s.mark.size() || s.mark[s.current] != Mark::Open)
        return false;
    s.mark[s.current] = Mark::Done;
    return true;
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

// ---- the bots hold on an enemy until the player has hit it (TbRunGuideHold) ----
constexpr std::uint32_t kAfterHitMs = 2000;     // after his first hit on it
constexpr std::uint32_t kWeakMs = 3000;         // an enemy on the healer or a member under half health this long
constexpr float kWeakPct = 50.0f;
constexpr float kPlayerAwayYd = 40.0f;          // farther from the bot (or dead): the rules of no guide

// His first hit on each creature. Keys: (player, creature).
struct HitLog
{
    std::map<std::pair<std::uint64_t, std::uint64_t>, std::uint32_t> first;
    void Note(std::uint64_t player, std::uint64_t enemy, std::uint32_t nowMs) { first.try_emplace({ player, enemy }, nowMs); }
    bool Since(std::uint64_t player, std::uint64_t enemy, std::uint32_t nowMs, std::uint32_t& sinceMs) const
    {
        auto const found = first.find({ player, enemy });
        if (found == first.end())
            return false;
        sinceMs = nowMs - found->second;
        return true;
    }
    void Forget(std::uint64_t player, std::uint64_t enemy) { first.erase({ player, enemy }); }
    void ForgetAll(std::uint64_t player)
    {
        first.erase(first.lower_bound({ player, 0 }), first.upper_bound({ player, ~std::uint64_t(0) }));
    }
};

constexpr std::uint32_t kCalmForgetMs = 5000;
// His hits belong to the fight they were made in: gone when he is dead or away (`gone`), or has been out of combat for
// kCalmForgetMs. `calmSinceMs` is the caller's.
inline bool ForgetHits(std::uint32_t& calmSinceMs, bool gone, bool inCombat, std::uint32_t nowMs)
{
    if (gone)
        return true;
    if (inCombat)
    {
        calmSinceMs = 0;
        return false;
    }
    if (!calmSinceMs)
        calmSinceMs = nowMs ? nowMs : 1;
    return nowMs - calmSinceMs >= kCalmForgetMs;
}

// One enemy as a bot about to harm it reads it.
struct Enemy
{
    bool hit = false;               // the player has hit it in this fight
    std::uint32_t sinceHitMs = 0;   // ... that long ago, his first hit
    bool onPlayer = false;          // its victim is the player
    float playerThreat = 0.0f, botThreat = 0.0f;
    std::uint32_t onWeakMs = 0;     // how long it has attacked the healer or a member under half health
};

// The player's enemy: any damage, area too, may go to it.
inline bool Free(Enemy const& e)
{
    return e.hit && (e.sinceHitMs >= kAfterHitMs || (e.onPlayer && e.playerThreat > e.botThreat));
}

// `area`: an area spell or a cleave. `melee`: the bot fights in melee; `nearest`: it is the nearest such bot to the enemy.
// An enemy that stays on a weak member is taken off him by single targets, never by an area.
inline bool MayHarm(Enemy const& e, bool area, bool melee, bool nearest)
{
    return Free(e) || (!area && e.onWeakMs > kWeakMs && (!melee || nearest));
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
// (by name, empty for none), unless `bots` do it (BotsDo).
inline std::string Todo(bool fight, bool loot, std::string const& item, bool bots = false)
{
    if (fight)
        return std::string();
    std::string const with = item.empty() ? std::string() : std::string(loot ? " (take " : " (needs ") + item + ")";
    if (bots)
        return "a bot does it when you are near" + with;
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
