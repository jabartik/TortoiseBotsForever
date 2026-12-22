#pragma once

// The `sneak` plan row (issue #1265, Scholomance hatchery): the whole party drinks one item that makes it invisible and walks
// past a room by an own order each, instead of pulling what stands there. This header is the whole state machine and nothing
// else: plain data in (the facts the glue read this tick), one verdict out. The run leader (runtime/DungeonRunPolicy.h
// SneakStep / SneakGuardTick) turns a verdict into the one order a tick may send; the host (forever/src/host/run/TbRunSneak.cpp)
// only reads facts and carries the orders out. No game types here: tools/test_sneak_row_policy.cpp runs it on its own.
//
// The row: x y z = the end point, radius = arrival distance (0: kArriveYd), item = the item everybody uses, timeout_s = the walk's
// limit (0: kDefaultWalkS), entries = the creatures it is about. The line starts at the row before it.
//
// Phases (docs/play/dungeon-run-leader.md "Sneak rows"):
//   Clear  no living creature of `entries` within kClearYd of the line start: an ordinary walk of the party to the end point.
//   Gather everybody alive, nobody in combat, everybody within kGatherYd of the lead bot, the lead bot at the start.
//   Ready  every member holds the item and it is off cooldown (item and category), else wait (note names the seconds), at most
//          kReadyCapMs, then pause naming member and reason.
//   Pets   `sneak pets away` (the core's own temporary unsummon), once.
//   Drink  `sneak drink <item>`: quiet on, one use order per member in the same tick. All must show the aura within kAuraWaitMs
//          (one resend at kAuraResendMs). Not all: `sneak quiet off`, nobody walks, back to Ready; the second failure in a row
//          pauses naming who.
//   Walk   `sneak walk x y z`: one own order per member. Done when everybody stands within the radius and kHeightYd of height:
//          `sneak end` (quiet off, pets back).
//   Seen   a member in combat while quiet or pets are away: `sneak end` at once, the normal fight and wipe rules take over.
//          Afterwards: everybody alive on the end side: done; else back to the start and Gather.
//   Player a real player in the party: the bots do nothing; the row pauses with the text and is done on a resume once the party
//          stands within the radius.
// Quiet (every action that breaks invisibility stays off) and the pets are held by the host and given back on EVERY way out
// (done, seen, pause, stop, wipe, leader change, a member who leaves, reload): the policy's `sneak end` covers its own exits, the
// host's ledger (TbRunSneak.cpp) covers the run's (CancelRunWork).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace DungeonRun
{
namespace sneak
{

constexpr float kClearYd = 40.0f;               // a creature of the row's entries this near the start: the party sneaks
constexpr float kGatherYd = 5.0f;               // every member within this of the lead bot before the item is used
constexpr float kStartYd = 6.0f;                // the lead bot stands this near the start of the line
constexpr float kArriveYd = 3.0f;               // the arrival distance of a row with radius 0
constexpr float kHeightYd = 3.0f;               // ... and its height tolerance
constexpr std::uint32_t kDefaultWalkS = 16;     // the walk's limit of a row with timeout_s 0
constexpr std::uint32_t kReadyCapMs = 660000;   // the longest wait for an item off cooldown (600 s cooldown + a margin)
constexpr std::uint32_t kGatherCapMs = 120000;  // the longest wait for the party to gather at the start
constexpr std::uint32_t kAuraWaitMs = 2500;     // every member shows the aura within this after the use order
constexpr std::uint32_t kAuraResendMs = 1200;   // ... and the use order is sent once more here
constexpr std::uint32_t kFailuresBeforePause = 2; // failed drinks in a row that pause the row
constexpr float kWalkYdPerSec = 7.0f;           // the walking pace the needed aura time is estimated at
constexpr std::uint32_t kWalkMarginMs = 1500;   // ... plus this

enum class Phase : std::uint8_t { Off, Clear, Gather, Ready, Pets, Drink, Walk, Seen, Player };

inline const char* PhaseName(Phase p)
{
    switch (p)
    {
        case Phase::Off: return "start";
        case Phase::Clear: return "clear";
        case Phase::Gather: return "gather";
        case Phase::Ready: return "ready";
        case Phase::Pets: return "pets";
        case Phase::Drink: return "drink";
        case Phase::Walk: return "walk";
        case Phase::Seen: return "seen";
        case Phase::Player: return "player";
    }
    return "?";
}

// What the row remembers (Run::sneak). `quiet` and `petsAway` are what the run asked the host for and has not taken back.
struct State
{
    Phase phase = Phase::Off;
    std::size_t row = static_cast<std::size_t>(-1); // the plan row it belongs to
    std::uint32_t phaseMs = 0;                      // in this phase
    std::uint32_t drinkMs = 0;                      // since the use order
    std::uint32_t walkMs = 0;                       // since the walk order
    std::uint32_t failures = 0;                     // drinks in a row that did not reach every member
    bool drinkSent = false;
    bool resent = false;
    bool walkSent = false;
    bool quiet = false;
    bool petsAway = false;
    bool auraLogged = false;
    std::uint32_t seenCount = 0;
    std::string who;                                // the member the last wait or failure names

    bool Active() const { return quiet || petsAway; }
    void Reset() { *this = State(); }
    // A step entered again (a wipe's walk back, a resume): the row starts over, what the host still holds is kept until `End` gives it back.
    void ResetRow()
    {
        bool const q = quiet, p = petsAway;
        std::size_t const r = row;
        *this = State();
        quiet = q;
        petsAway = p;
        row = r;
    }
};

struct Member
{
    std::string name;
    bool player = false;     // a real player (the bots do nothing for him)
    bool inCombat = false;
    bool onMap = true;
    float yd = 0.0f;         // from the lead bot
    float x = 0.0f, y = 0.0f, z = 0.0f;
    bool hasItem = false;
    std::uint32_t cooldownMs = 0;  // what is left of the item's or its category's cooldown
    std::uint32_t auraLeftMs = 0;  // what is left of the invisibility the item's spell gives (0: none)
};

struct In
{
    std::size_t row = 0;
    bool nearRead = false;              // the glue read the creatures near the start this tick
    std::uint32_t nearCount = 0;        // living creatures of `entries` within kClearYd of the start
    float startX = 0.0f, startY = 0.0f, startZ = 0.0f;
    float endX = 0.0f, endY = 0.0f, endZ = 0.0f;
    float radiusYd = 0.0f;              // the row's radius (0: kArriveYd)
    std::uint32_t timeoutS = 0;         // the row's timeout_s (0: kDefaultWalkS)
    std::uint32_t item = 0;
    std::string itemName;               // "Invisibility Potion (item 9172)" or "item 9172"
    float leadX = 0.0f, leadY = 0.0f, leadZ = 0.0f;
    bool leadAlive = true;
    std::uint32_t dead = 0;             // members read dead
    std::vector<std::string> deadNames;
    std::vector<Member> members;        // the living bots (the lead bot too) and the real players
    bool realPlayer = false;            // a real player is in the party
};

enum class Act : std::uint8_t { None, GoEnd, GoStart, PetsAway, Drink, Walk, End, QuietOff };

struct Out
{
    Act act = Act::None;
    bool done = false;     // the row is over (with `End`: the order goes out on the same tick)
    bool pause = false;
    std::string text;      // the pause reason, or the done note
    std::string note;      // the status note of a waiting tick
};

inline float Flat(float ax, float ay, float bx, float by)
{
    return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
}

inline float Dist3(float ax, float ay, float az, float bx, float by, float bz)
{
    return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by) + (az - bz) * (az - bz));
}

inline std::string Num1(float v)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.1f", static_cast<double>(v));
    return buf;
}

inline std::string Secs(std::uint32_t ms)
{
    return std::to_string((ms + 999) / 1000);
}

inline float ArriveYd(const In& in) { return in.radiusYd > 0.0f ? in.radiusYd : kArriveYd; }
inline std::uint32_t WalkLimitMs(const In& in) { return (in.timeoutS ? in.timeoutS : kDefaultWalkS) * 1000u; }

inline bool AnyCombat(const In& in)
{
    for (const Member& m : in.members)
        if (m.inCombat)
            return true;
    return false;
}

// Standing on the end of the line: within the radius on the ground plane and kHeightYd of height.
inline bool AtEnd(const In& in, const Member& m)
{
    return m.onMap && Flat(m.x, m.y, in.endX, in.endY) <= ArriveYd(in) && std::fabs(m.z - in.endZ) <= kHeightYd;
}

// On the end side: nearer to the end than to the start (the seen party's way out: it is not walked back through the room).
inline bool EndSide(const In& in, const Member& m)
{
    return m.onMap && Dist3(m.x, m.y, m.z, in.endX, in.endY, in.endZ) < Dist3(m.x, m.y, m.z, in.startX, in.startY, in.startZ);
}

inline float LineYd(const In& in)
{
    return Dist3(in.startX, in.startY, in.startZ, in.endX, in.endY, in.endZ);
}

// The aura seconds a walk of the line needs (an estimate at the walking pace, plus a margin): shorter is only a log line.
inline std::uint32_t NeededAuraMs(const In& in)
{
    return static_cast<std::uint32_t>(LineYd(in) / kWalkYdPerSec * 1000.0f) + kWalkMarginMs;
}

inline std::string Place(const Member& m)
{
    return m.name + " at " + Num1(m.x) + " " + Num1(m.y) + " " + Num1(m.z);
}

// The player's words: what everybody does by hand.
inline std::string PlayerText(const In& in)
{
    return "sneak: everybody drinks " + in.itemName + " and walks to the other side (" + Num1(in.endX) + " " + Num1(in.endY) + " " +
        Num1(in.endZ) + "), then .bot run resume";
}

inline bool PartyAtEnd(const In& in)
{
    if (in.dead || !in.leadAlive || in.members.empty())
        return false;
    for (const Member& m : in.members)
        if (!AtEnd(in, m))
            return false;
    return true;
}

// The seen branch: quiet and pets off at once, the run's normal fight rules take over.
inline Out SeenOut(State& s, const In& in)
{
    Out o;
    o.act = Act::End;
    s.quiet = false;
    s.petsAway = false;
    s.phase = Phase::Seen;
    s.phaseMs = 0;
    ++s.seenCount;
    s.drinkSent = s.resent = s.walkSent = false;
    std::string who;
    for (const Member& m : in.members)
        if (m.inCombat)
        {
            who = m.name;
            break;
        }
    o.note = "sneak: " + (who.empty() ? std::string("a member") : who) + " is in combat: quiet and pets back, the fight rules take over";
    return o;
}

// The combat watch, run before anything else on every tick of the run (DungeonRunPolicy.h SneakGuardTick): a member in combat
// while quiet or pets are away ends them at once. A row that is no longer the current step (a skip, a jump) gives them back too.
inline bool Guard(State& s, const In& in, bool rowIsCurrent, Out& out)
{
    if (!s.Active())
        return false;
    if (!rowIsCurrent)
    {
        out = Out();
        out.act = Act::End;
        s.Reset();
        out.note = "sneak: the row is left: quiet and pets back";
        return true;
    }
    if (AnyCombat(in))
    {
        out = SeenOut(s, in);
        return true;
    }
    return false;
}

inline Out Tick(State& s, const In& in, std::uint32_t dt)
{
    Out o;
    if (s.row != in.row)
    {
        s.Reset();
        s.row = in.row;
    }
    // Quiet or pets still held by a row that started over (a step entered again): given back first.
    if (s.phase == Phase::Off && s.Active())
    {
        o.act = Act::End;
        s.quiet = false;
        s.petsAway = false;
        o.note = "sneak: quiet and pets back before the row starts over";
        return o;
    }
    s.phaseMs += dt;
    // A real player in the party: the bots do nothing here.
    if (in.realPlayer)
    {
        if (s.phase != Phase::Player)
        {
            s.phase = Phase::Player;
            s.phaseMs = 0;
        }
        std::vector<std::string> away;
        bool all = !in.members.empty();
        for (const Member& m : in.members)
            if (!AtEnd(in, m))
            {
                all = false;
                away.push_back(m.name);
            }
        if (all && in.dead == 0)
        {
            o.done = true;
            o.text = "sneak: the party stands on the other side";
            return o;
        }
        o.pause = true;
        o.text = PlayerText(in);
        return o;
    }
    if (s.phase == Phase::Player)
    {
        s.phase = Phase::Off; // the player left: the bots play it again from the start
        s.phaseMs = 0;
    }
    if (s.phase == Phase::Off)
    {
        if (in.nearRead && in.nearCount == 0)
        {
            s.phase = Phase::Clear;
            s.phaseMs = 0;
        }
        else
        {
            s.phase = Phase::Gather;
            s.phaseMs = 0;
        }
    }
    const bool combat = AnyCombat(in);
    switch (s.phase)
    {
        case Phase::Clear:
            o.act = Act::GoEnd;
            o.note = "sneak: no creature near the start: walking, no item used";
            return o;
        case Phase::Gather:
        case Phase::Ready:
        case Phase::Pets:
        {
            // The gather's conditions hold until the item is used: the party broken up (a fight, a death) goes back to Gather.
            if (in.dead > 0)
            {
                std::string names;
                for (const std::string& n : in.deadNames)
                    names += (names.empty() ? "" : ", ") + n;
                o.note = "sneak: waiting for " + (names.empty() ? std::to_string(in.dead) + " dead members" : names) + " to be raised";
                if (s.phase != Phase::Gather)
                {
                    s.phase = Phase::Gather;
                    s.phaseMs = 0;
                }
                return o;
            }
            if (combat)
            {
                o.note = "sneak: waiting for the fight to end";
                if (s.phase != Phase::Gather)
                {
                    s.phase = Phase::Gather;
                    s.phaseMs = 0;
                }
                return o;
            }
            float const atStart = Dist3(in.leadX, in.leadY, in.leadZ, in.startX, in.startY, in.startZ);
            const Member* far = nullptr;
            for (const Member& m : in.members)
                if (!m.player && m.yd > kGatherYd && (!far || m.yd > far->yd))
                    far = &m;
            if (atStart > kStartYd)
            {
                if (s.phase != Phase::Gather)
                {
                    s.phase = Phase::Gather;
                    s.phaseMs = 0;
                }
                if (s.phaseMs > kGatherCapMs)
                {
                    o.pause = true;
                    o.text = "sneak: the party did not come back to the start of the line (the lead bot is " + Num1(atStart) + " yd from " +
                        Num1(in.startX) + " " + Num1(in.startY) + " " + Num1(in.startZ) + "); bring it, then .bot run resume";
                    return o;
                }
                o.act = Act::GoStart;
                o.note = "sneak: walking to the start of the line (" + Num1(atStart) + " yd)";
                return o;
            }
            if (far)
            {
                if (s.phase != Phase::Gather)
                {
                    s.phase = Phase::Gather;
                    s.phaseMs = 0;
                }
                if (s.phaseMs > kGatherCapMs)
                {
                    o.pause = true;
                    o.text = "sneak: the party did not gather within " + Num1(kGatherYd) + " yd of the lead bot: " + far->name + " is " +
                        Num1(far->yd) + " yd away; gather it, then .bot run resume";
                    return o;
                }
                o.note = "sneak: gathering: " + far->name + " is " + Num1(far->yd) + " yd from the lead bot";
                return o;
            }
            if (s.phase == Phase::Gather)
            {
                s.phase = Phase::Ready;
                s.phaseMs = 0;
            }
            if (s.phase == Phase::Ready)
            {
                // Every member holds the item and it is off cooldown (item and category).
                const Member* worst = nullptr;
                std::string reason;
                std::uint32_t worstMs = 0;
                for (const Member& m : in.members)
                {
                    if (m.player)
                        continue;
                    if (!m.hasItem)
                    {
                        worst = &m;
                        reason = "holds no " + in.itemName;
                        worstMs = 0;
                        break;
                    }
                    if (m.cooldownMs > worstMs)
                    {
                        worst = &m;
                        worstMs = m.cooldownMs;
                        reason = "has " + in.itemName + " on cooldown for " + Secs(m.cooldownMs) + " s";
                    }
                }
                if (worst)
                {
                    s.who = worst->name;
                    if (s.phaseMs > kReadyCapMs)
                    {
                        o.pause = true;
                        o.text = "sneak: " + worst->name + " " + reason + " after " + Secs(kReadyCapMs) + " s of waiting; then .bot run resume";
                        return o;
                    }
                    o.note = "sneak: waiting for " + worst->name + ": " + reason + " (" + Secs(s.phaseMs) + " s of at most " +
                        Secs(kReadyCapMs) + ")";
                    return o;
                }
                s.phase = Phase::Pets;
                s.phaseMs = 0;
            }
            // Pets: one order, then the drink on the next tick.
            o.act = Act::PetsAway;
            s.petsAway = true;
            s.phase = Phase::Drink;
            s.phaseMs = 0;
            s.drinkSent = false;
            s.resent = false;
            s.drinkMs = 0;
            o.note = "sneak: pets away";
            return o;
        }
        default:
            break;
    }
    switch (s.phase)
    {
        case Phase::Drink:
        {
            if (!s.drinkSent)
            {
                s.drinkSent = true;
                s.quiet = true;
                s.drinkMs = 0;
                o.act = Act::Drink;
                o.note = "sneak: quiet on, " + in.itemName + " used by everybody";
                return o;
            }
            s.drinkMs += dt;
            bool all = true;
            std::string missing;
            for (const Member& m : in.members)
            {
                if (m.player)
                    continue;
                if (m.auraLeftMs == 0)
                {
                    all = false;
                    missing += (missing.empty() ? "" : ", ") + m.name;
                }
            }
            if (all)
            {
                s.phase = Phase::Walk;
                s.phaseMs = 0;
                s.walkMs = 0;
                s.walkSent = true;
                s.failures = 0;
                o.act = Act::Walk;
                std::uint32_t const needed = NeededAuraMs(in);
                std::string shortAura;
                for (const Member& m : in.members)
                    if (!m.player && m.auraLeftMs < needed)
                        shortAura += (shortAura.empty() ? "" : ", ") + m.name + " " + Secs(m.auraLeftMs) + " s";
                o.note = "sneak: walking to " + Num1(in.endX) + " " + Num1(in.endY) + " " + Num1(in.endZ);
                if (!shortAura.empty() && !s.auraLogged)
                {
                    s.auraLogged = true;
                    o.note += " (aura left " + shortAura + " against about " + Secs(needed) + " s needed)";
                }
                return o;
            }
            if (s.drinkMs >= kAuraWaitMs)
            {
                // Not everybody: nobody walks, quiet off, back to Ready.
                ++s.failures;
                s.quiet = false;
                s.drinkSent = false;
                s.resent = false;
                s.who = missing;
                if (s.failures >= kFailuresBeforePause)
                {
                    o.pause = true;
                    o.text = "sneak: " + missing + " showed no invisibility after " + in.itemName + " was used, " + std::to_string(s.failures) +
                        " times in a row; check the item and the bots, then .bot run resume";
                    return o;
                }
                o.act = Act::QuietOff;
                s.phase = Phase::Ready;
                s.phaseMs = 0;
                o.note = "sneak: " + missing + " showed no invisibility within " + Secs(kAuraWaitMs) + " s: nobody walks, quiet off";
                return o;
            }
            if (s.drinkMs >= kAuraResendMs && !s.resent)
            {
                s.resent = true;
                o.act = Act::Drink;
                o.note = "sneak: " + missing + " has no invisibility yet: the use order again";
                return o;
            }
            o.note = "sneak: waiting for the invisibility of " + missing;
            return o;
        }
        case Phase::Walk:
        {
            s.walkMs += dt;
            if (PartyAtEnd(in))
            {
                o.act = Act::End;
                o.done = true;
                std::string aura;
                for (const Member& m : in.members)
                    if (!m.player)
                        aura += (aura.empty() ? "" : ", ") + m.name + " " + Secs(m.auraLeftMs) + " s";
                o.text = "sneak: the party stands on the other side after " + Num1(static_cast<float>(s.walkMs) / 1000.0f) + " s; aura left " + aura;
                s.quiet = false;
                s.petsAway = false;
                return o;
            }
            if (s.walkMs > WalkLimitMs(in))
            {
                std::string who;
                for (const Member& m : in.members)
                    if (!AtEnd(in, m))
                        who += (who.empty() ? "" : "; ") + Place(m);
                o.pause = true;
                o.text = "sneak: the walk took more than " + std::to_string(WalkLimitMs(in) / 1000) + " s: " + (who.empty() ? std::string("somebody is missing") : who) +
                    " is not at " + Num1(in.endX) + " " + Num1(in.endY) + " " + Num1(in.endZ) + "; then .bot run resume";
                return o;
            }
            o.note = "sneak: walking (" + Num1(static_cast<float>(s.walkMs) / 1000.0f) + " s)";
            return o;
        }
        case Phase::Seen:
        {
            if (in.dead > 0 || !in.leadAlive)
            {
                std::string who;
                for (const std::string& n : in.deadNames)
                    who += (who.empty() ? "" : ", ") + n;
                if (s.phaseMs > WalkLimitMs(in) + kReadyCapMs)
                {
                    o.pause = true;
                    o.text = "sneak: " + (who.empty() ? std::string("a member") : who) + " is still dead after the party was seen; then .bot run resume";
                    return o;
                }
                o.note = "sneak: seen; waiting for " + (who.empty() ? std::string("the dead") : who) + " to be raised";
                return o;
            }
            if (combat)
            {
                o.note = "sneak: seen; waiting for the fight to end";
                return o;
            }
            bool all = !in.members.empty();
            for (const Member& m : in.members)
                if (!EndSide(in, m))
                    all = false;
            if (all)
            {
                o.done = true;
                o.text = "sneak: the party was seen and stands on the end side";
                return o;
            }
            for (const Member& m : in.members)
                if (!m.onMap && s.phaseMs > WalkLimitMs(in))
                {
                    o.pause = true;
                    o.text = "sneak: " + m.name + " is missing after the party was seen (" + Place(m) + "); then .bot run resume";
                    return o;
                }
            s.phase = Phase::Gather;
            s.phaseMs = 0;
            s.walkSent = false;
            o.act = Act::GoStart;
            o.note = "sneak: seen: back to the start of the line";
            return o;
        }
        default:
            break;
    }
    return o;
}

} // namespace sneak
} // namespace DungeonRun
} // namespace TortoiseBots
