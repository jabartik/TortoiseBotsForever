// The player-tank guide (TortoiseBots.Run.PlayerTankGuide, default 0): the player is the party's tank and pulls, the bots
// follow, assist and heal him. The guide names steps and can send a bot to open an ordinary object.
// Pure half. The standalone checks are in forever/tools/test_run_playerled.cpp and the host is TbRun.cpp.
#pragma once

#include "../../../../ai/playerbot/DungeonPlanPolicy.h"

#include <algorithm>
#include <bitset>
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

enum class Progress : std::uint8_t { Ready, Approach, Waiting, Active, Done };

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
    Progress progress = Progress::Ready;
};

// A bot the guide may hold or send back to his player: the run's own start roster (its leader or a bound bot) and still a
// member of the party. A bot that joined after the start, or left, is none of the guide's own.
inline bool OwnsBot(bool isLeader, bool inStartRoster, bool inParty)
{
    return (isLeader || inStartRoster) && inParty;
}

// Four names in a party. The raid uses three for its death and join lines.
inline std::string DeadNames(std::vector<std::string> const& names, std::size_t limit = 4)
{
    std::string out;
    for (std::size_t i = 0; i < names.size() && i < limit; ++i)
        out += (i ? ", " : "") + names[i];
    if (names.size() > limit)
        out += " and " + std::to_string(names.size() - limit) + " more";
    return out;
}

inline std::string ChatLine(std::string line)
{
    constexpr std::size_t maxBytes = 255;
    if (line.size() <= maxBytes)
        return line;
    std::size_t end = maxBytes - 3;
    while ((static_cast<unsigned char>(line[end]) & 0xc0) == 0x80)
        --end;
    line.resize(end);
    return line + "...";
}

enum class CompanionLife : std::uint8_t { Unseen, Alive, Fallen };

inline CompanionLife ReadCompanionLife(bool alive, bool inInstance)
{
    if (alive)
        return CompanionLife::Alive;
    return inInstance ? CompanionLife::Fallen : CompanionLife::Unseen;
}

struct Companion
{
    std::string name;
    bool connected = false;
    CompanionLife life = CompanionLife::Unseen;
};

using Companions = std::map<std::uint64_t, Companion>;

inline std::vector<std::string> CompanionChanges(Companions& seen, Companions party, bool raid = false)
{
    std::vector<std::string> lines;
    std::vector<std::string> joined, fallen;
    for (auto& [guid, member] : party)
    {
        auto const was = seen.find(guid);
        if (was == seen.end())
            joined.push_back(member.name);
        else if (was->second.connected && !member.connected)
            lines.push_back(member.name + " logged out.");
        bool const wasFallen = was != seen.end() && was->second.life == CompanionLife::Fallen;
        if (!raid && member.life == CompanionLife::Fallen && !wasFallen)
            fallen.push_back(member.name);
        if (member.life == CompanionLife::Unseen && wasFallen)
            member.life = CompanionLife::Fallen;
    }
    for (auto const& [guid, member] : seen)
        if (!party.count(guid))
            lines.push_back(member.name + " left the party.");
    if (!joined.empty())
        lines.push_back(DeadNames(joined, raid ? 3 : joined.size()) +
            (joined.size() == 1 ? " plays along: the bots do not wait for him." :
            " play along: the bots do not wait for them."));
    if (!fallen.empty())
        lines.push_back("TortoiseBots: " + DeadNames(fallen) + (fallen.size() == 1 ? " is dead." : " are dead."));
    seen = std::move(party);
    return lines;
}

inline bool MayStartWithBot(bool commandedByTank, bool commandedByOtherPlayer, bool bindingPending)
{
    return !commandedByOtherPlayer && (commandedByTank || bindingPending);
}

inline std::string CommanderRefusal(std::string const& bot, std::string const& commander)
{
    return commander.empty() ? bot + " is not commanded by you." : bot + " is commanded by " + commander + ".";
}

inline bool MayControl(std::uint64_t caller, std::uint64_t tank)
{
    return caller == 0 || caller == tank;
}

inline bool HoldsOnDeath(bool dead, bool companion)
{
    return dead && !companion;
}

struct RaidDeaths
{
    std::vector<std::string> fallen;
    unsigned healers = 0, healersUp = 0;

    void Read(std::string const& name, bool dead, bool healer, bool up)
    {
        if (dead)
            fallen.push_back(name);
        healers += healer;
        healersUp += healer && up;
    }

    bool Holds(bool playerDead) const { return playerDead || healersUp * 2 < healers; }
};

enum class StartGate : std::uint8_t { Disabled, NotLeader, RaidDisabled, RaidNeedsMap, Party, Raid };

inline StartGate CheckStart(bool guideOn, bool raidOn, bool leads, bool raidGroup, bool raidMap)
{
    if (!guideOn)
        return StartGate::Disabled;
    if (!leads)
        return StartGate::NotLeader;
    if (!raidGroup)
        return StartGate::Party;
    if (!raidOn)
        return StartGate::RaidDisabled;
    return raidMap ? StartGate::Raid : StartGate::RaidNeedsMap;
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

// Wait for the death list to settle before naming it. In a raid, a raise lets the next death count again.
inline bool DeadLineDue(Deaths& d, std::vector<std::string> const& names, std::uint32_t nowMs, bool raid = false)
{
    if (names.empty())
    {
        d = Deaths();
        return false;
    }
    if (raid)
    {
        for (auto it = d.seen.begin(); it != d.seen.end();)
            if (std::find(names.begin(), names.end(), *it) == names.end())
                it = d.seen.erase(it);
            else
                ++it;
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

// A loot row asks only when something later needs its item.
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

inline bool Interaction(ai::PlanStepKind kind)
{
    using K = ai::PlanStepKind;
    return kind == K::Open || kind == K::UseOn || kind == K::UseItem || kind == K::Ritual ||
        kind == K::Gossip || kind == K::Quest || kind == K::Lua;
}

inline std::size_t NextAction(ai::DungeonPlan const& plan, std::size_t i, std::uint32_t team, bool throughOpens = false)
{
    using K = ai::PlanStepKind;
    for (++i; i < plan.steps.size(); ++i)
    {
        ai::PlanStep const& next = plan.steps[i];
        if (ai::StepForTeam(next, team) && next.kind != K::Move && next.kind != K::MoveDirect && next.kind != K::Rest &&
                !(throughOpens && next.kind == K::Open))
            return i;
    }
    return kNone;
}

inline char const* ObjectEvent(ai::PlanStep const& step)
{
    if (step.kind != ai::PlanStepKind::Open)
        return nullptr;
    switch (step.entry)
    {
        case 124371: return "fight Ironaya when the seal opens";
        case 16398: return "be ready for the Defias behind the blasted door";
        case 174744: case 174745: return "be ready for Magmus once both braziers are lit";
        case 21118: case 21119: case 21120: case 21121: return "fight the wave from the shrine fire";
        case 176951: case 176952: case 176953: case 176954: case 176955: case 176956: case 176957:
            return "be ready for Majordomo Executus once all seven runes are doused";
        default: return nullptr;
    }
}

inline bool BotOpens(ai::PlanStep const& step, bool ordinaryObject, ai::PlanStepKind next)
{
    using K = ai::PlanStepKind;
    return step.kind == K::Open && ordinaryObject && !step.openProof && !ObjectEvent(step) &&
        next != K::Hold && next != K::Boss && next != K::Lua && next != K::WaitClear;
}

inline std::string ApproachLine(std::string const& name, std::string const& where)
{
    return "TortoiseBots: go to " + (name.empty() ? "the object" : name) + " (" + where + ").";
}

inline std::string PlayerLine(ai::PlanStepKind kind, std::string const& name, std::string const& item,
    std::string const& where, std::string const& follows, Progress progress)
{
    using K = ai::PlanStepKind;
    if (progress == Progress::Active)
        return "TortoiseBots: " + follows + ".";
    std::string const target = name.empty() ? "the object" : name;
    std::string click = "click " + target;
    if (kind == K::Gossip || kind == K::Quest)
        click = "talk to " + (name.empty() ? "the speaker" : name);
    else if (kind == K::UseOn)
        click = "use " + (item.empty() ? "the item" : item) + " on " + target;
    else if (kind == K::UseItem)
        click = "use " + (name.empty() ? "the item" : name);
    else if (kind == K::Lua)
        click = "start the event";
    if (progress == Progress::Waiting)
        return "TortoiseBots: waiting for " + target + " to appear (" + where + ").";
    return "TortoiseBots: when ready, " + click + " (" + where + "). Then " + follows + ".";
}

constexpr float kActStopYd = 60.0f;
constexpr float kActBotYd = 40.0f;
enum class Act : std::uint8_t { Wait, Start, Stop, Done, Ask };

struct ActObs
{
    bool present = false;
    bool closeBy = false;
    bool left = false;
    bool fight = false;
    bool ordered = false;
    bool locked = false;
    bool able = false;
    bool ready = false;
    bool enemies = false;
    bool busy = false;
    int reply = 0;
};

struct ActState
{
    std::size_t step = kNone;
    std::string bot;
    bool running = false;
    bool said = false;
    bool asked = false;
    bool failed = false;
};

inline void Retarget(ActState& a, std::size_t step)
{
    a = ActState();
    a.step = step;
}

inline Act Decide(ActState& a, ActObs const& o)
{
    if (a.running)
    {
        if (o.reply == 1)
        {
            a.running = false;
            a.bot.clear();
            return Act::Done;
        }
        if (!o.present || o.fight || o.left || o.ordered)
        {
            a.failed = o.ordered;
            return Act::Stop;
        }
        if (!o.busy)
        {
            a.running = false;
            a.bot.clear();
            a.failed = o.reply == 2;
        }
        return Act::Wait;
    }
    if (!o.closeBy || o.fight || !o.present)
        return Act::Wait;
    if (a.failed || o.locked || !o.able || o.enemies)
    {
        if (a.asked)
            return Act::Wait;
        a.asked = true;
        return Act::Ask;
    }
    if (!o.ready)
        return Act::Wait;
    a.running = true;
    return Act::Start;
}

enum class Mark : std::uint8_t { Open, Done, Passed, Skipped };

struct State
{
    std::vector<Mark> mark;
    std::vector<bool> been;      // he has stood near the step
    std::vector<std::bitset<static_cast<std::size_t>(Progress::Done) + 1>> announced;
    std::size_t current = kNone;
    bool read = false;
    Progress progress = Progress::Ready;
    bool recovering = false;
    // The host's: what it has said once.
    bool saidSkip = false;
    Deaths dead;
    std::string line; // the named step's chat line, the status note between waits
    ActState act;     // the named step's deed (#1318)
};

struct News
{
    std::size_t current = kNone; // the first open step
    bool changed = false;        // a new line for the current step's progress
    std::size_t passed = 0;      // steps this read closed because he killed past them
    std::vector<std::size_t> named; // ... of them, the bosses and objects
    bool finished = false;
};

// A step is done when the world reads it done, whoever did it. A pack or boss that dies passes the open steps before it that
// he has stood near (never a `needed` one), so a pack he walked by hides nothing later. An absent one is not named, and a later kill closes it
// without a word. Only an open step takes the done mark: one already passed or skipped keeps that mark, so a boss passed and
// killed later still counts as passed. The first read passes nothing. A dead tank or bot holds the current step.
inline News Update(State& s, std::vector<Sight> const& steps, bool heldOnDeath)
{
    News n;
    if (s.mark.size() != steps.size())
    {
        s = State();
        s.mark.assign(steps.size(), Mark::Open);
        s.been.assign(steps.size(), false);
        s.announced.resize(steps.size());
    }
    for (std::size_t i = 0; i < steps.size(); ++i)
        if (steps[i].beside)
            s.been[i] = true;
    s.recovering = heldOnDeath;
    if (heldOnDeath)
    {
        if (s.current < s.announced.size())
            s.announced[s.current].reset();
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
    Progress const progress = n.current == kNone ? Progress::Ready : steps[n.current].progress;
    n.changed = !s.read || n.current != s.current;
    if (n.current != kNone)
    {
        auto& announced = s.announced[n.current];
        std::size_t const state = static_cast<std::size_t>(progress);
        n.changed = !announced.test(state);
        announced.set(state);
    }
    s.progress = progress;
    n.finished = n.current == kNone;
    s.current = n.current;
    s.read = true;
    return n;
}

// The named step's line, built on every tick: the yards and the direction are from where he stands now. Returns what chat
// gets the line when the step or what the player should do there changes.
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

// A confirmed open task can close an ordinary object whose state returns to ready before the next read.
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
constexpr std::uint32_t kWeakSampleGapMs = 2500;

inline bool WeakMember(bool healer, float healthPct)
{
    return healer || healthPct < kWeakPct;
}

struct WeakClock
{
    std::uint64_t victim = 0;
    std::uint32_t from = 0, seen = 0;

    std::uint32_t Observe(std::uint64_t who, std::uint32_t nowMs)
    {
        if (victim != who || nowMs - seen > kWeakSampleGapMs)
            from = nowMs;
        victim = who;
        seen = nowMs;
        return nowMs - from;
    }
};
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
enum class RaidVictim : std::uint8_t { None, Player, PlayerTank, Weak, Member, Self };

// What a living raid member under attack is to the asking bot, the leader and the bot itself left out. `playerTank`: a bot
// tank asks and the member is a real player who tanks; asked first, so he keeps his enemy also with little health.
inline RaidVictim RaidMemberVictim(bool playerTank, bool healer, float healthPct)
{
    if (playerTank)
        return RaidVictim::PlayerTank;
    return WeakMember(healer, healthPct) ? RaidVictim::Weak : RaidVictim::Member;
}

inline bool MayHarm(Enemy const& e, bool area, bool melee, bool nearest,
    RaidVictim victim = RaidVictim::None, bool raidTank = false)
{
    if (raidTank)
        return victim != RaidVictim::None && victim != RaidVictim::Player && victim != RaidVictim::PlayerTank;
    return Free(e) || (!area && e.onWeakMs > kWeakMs && (!melee || nearest));
}

inline constexpr char kKeyBotLeft[] = "the bot the run was started with left the party";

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
        return kKeyBotLeft;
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
        return "a nearby free bot can open it" + with;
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
