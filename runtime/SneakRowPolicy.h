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
//   Pets   `sneak pets away`: every bot goes quiet FIRST (nothing acts on its own, nothing may be summoned), then pets, guardians, totems
//          and demons go. Before the item is used, and again before the walk, no member may have one out or be summoning one (a
//          companion is none): one still there is sent away again, kPetSendAgain times at most, then the row pauses. One that shows
//          up on the walk is sent away at the next tick.
//   Drink  `sneak drink <item>`: quiet on, one use order per member in the same tick. All must show the aura within kAuraWaitMs
//          (one resend at kAuraResendMs). Not all: `sneak quiet off`, nobody walks, back to Ready; the second failure in a row
//          pauses naming who.
//   Walk   `sneak walk x y z`: one own order per member. Done when everybody stands within the radius and kHeightYd of height:
//          `sneak end` (quiet off, pets back).
//   Seen   a member in combat while quiet or pets are away: `sneak end` at once, the normal fight and wipe rules take over.
//          Afterwards: everybody alive on the end side: done; else back to the start and Gather.
//   Player a real player in the party: the bots do nothing; the row pauses with the text and is done on a resume once the party
//          stands within the radius.
// Quiet (every action that breaks invisibility stays off), the summon block and the pets are held by the host and given back on EVERY way out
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
constexpr std::uint32_t kGatherDrinkWaitMs = 90000; // the gather clock stands still this long in all for drinks and meals
constexpr std::uint32_t kGatherWalkWaitMs = 10000;  // ... and this long in all for a member who comes nearer
constexpr std::uint32_t kGatherRisingMs = 5000;     // a drink or meal still gains: a rise within this
constexpr std::uint32_t kGatherComingMs = 2000;     // he still comes nearer: half a yard within this
constexpr std::uint32_t kGatherStillMs = 5000;      // standing this long outside the radius: walked again
constexpr std::uint32_t kGatherWalkTries = 4;       // ... at most this often before the pause
constexpr std::uint32_t kGatherWalkRefusals = 2;    // a walk refused this often pauses naming the answer
constexpr float kGatherWalkMoveYd = 0.5f;           // moved less than this: he stands
constexpr float kGatherArriveYd = 3.0f;             // the gather walk stops this close to the lead bot (inside kGatherYd)
constexpr std::uint32_t kPackFreshMs = 3000;        // the live pack read around the start is used this long
constexpr std::uint32_t kAuraWaitMs = 2500;     // every member shows the aura within this after the use order
constexpr std::uint32_t kAuraResendMs = 1200;   // ... and the use order is sent once more here
constexpr std::uint32_t kBusyCapMs = 30000;     // a use refused for a busy member is asked again this long, then the pause
constexpr std::uint32_t kFailuresBeforePause = 2; // failed drinks in a row that pause the row
constexpr std::uint32_t kPetSendAgain = kFailuresBeforePause; // a pet still out at the look is sent away this many more times, then the pause
constexpr float kWalkYdPerSec = 7.0f;           // the walking pace the needed aura time is estimated at
constexpr std::uint32_t kWalkMarginMs = 1000;   // ... the use order goes out only when every walker's invisibility lasts this much longer

constexpr std::uint32_t kAuraKeepMs = 15000;      // a second round of drinking leaves a member with this much invisibility alone
constexpr std::uint32_t kPotionTickMs = 1000;     // a fresh invisibility has lost one tick by the time the walk can start
constexpr std::uint32_t kItemGraceMs = 2000;      // a missing item pauses after this: the give of the row comes one tick after the wait begins
constexpr float kLineMarginYd = 5.0f;             // "clear": no living hostile within its waking reach plus this of any point of the walk
constexpr float kLineStepYd = 10.0f;              // the hostile read is made every this many yards of the walk

// The host's rule for a use order: a member that is invisible and on the potion's cooldown drank already and is left alone.
inline bool NeedsDrink(std::uint32_t auraLeftMs, std::uint32_t cooldownMs) { return auraLeftMs == 0 || cooldownMs == 0; }

// The invisibility that is enough to walk on with: 15 s while the walk takes at most 14 s, else the walk's own time + 1 s.
inline std::uint32_t KeepAuraMs(std::uint32_t walkMs) { return walkMs <= kAuraKeepMs - 1000 ? kAuraKeepMs : walkMs + 1000; }

// Standing on the end of the walk: within the arrival radius on the ground plane and heightYd of height.
inline bool AtPoint(float x, float y, float z, float endX, float endY, float endZ, float radiusYd, float heightYd = 3.0f)
{
    float const dx = x - endX, dy = y - endY;
    return dx * dx + dy * dy <= radiusYd * radiusYd && std::fabs(z - endZ) <= heightYd;
}

// A walker is sent beside the end point; he gets the end point itself instead when his own spot has no route (< 0) or its way is
// more than 5 yd longer than the end point's (a spot across a wall).
inline bool UseCentre(float ownWayYd, float centreWayYd)
{
    return ownWayYd < 0.0f || (centreWayYd >= 0.0f && ownWayYd > centreWayYd + 5.0f);
}

// ---- the walking line ----
struct LinePoint
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

struct LinePack
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float reachYd = 0.0f;       // the creature's waking reach against the party
};

// The points the hostile read is made at: the walk itself, no two more than stepYd apart.
inline std::vector<LinePoint> LineSamples(const std::vector<LinePoint>& way, float stepYd = kLineStepYd)
{
    std::vector<LinePoint> out;
    for (std::size_t i = 0; i < way.size(); ++i)
    {
        if (i == 0)
        {
            out.push_back(way[0]);
            continue;
        }
        const LinePoint& a = way[i - 1];
        const LinePoint& b = way[i];
        float const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
        float const len = std::sqrt(dx * dx + dy * dy + dz * dz);
        int const steps = len > stepYd ? static_cast<int>(std::ceil(len / stepYd)) : 1;
        for (int s = 1; s <= steps; ++s)
        {
            float const f = static_cast<float>(s) / static_cast<float>(steps);
            out.push_back(LinePoint{ a.x + dx * f, a.y + dy * f, a.z + dz * f });
        }
    }
    return out;
}

inline float SegmentYd(const LinePoint& a, const LinePoint& b, const LinePack& p)
{
    float const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    float const len2 = dx * dx + dy * dy + dz * dz;
    float f = len2 > 0.0f ? ((p.x - a.x) * dx + (p.y - a.y) * dy + (p.z - a.z) * dz) / len2 : 0.0f;
    f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
    float const ox = a.x + dx * f - p.x, oy = a.y + dy * f - p.y, oz = a.z + dz * f - p.z;
    return std::sqrt(ox * ox + oy * oy + oz * oz);
}

// How many of the hostiles stand within their waking reach plus the margin of any point of the walk.
inline std::uint32_t LineNear(const std::vector<LinePoint>& way, const std::vector<LinePack>& packs, float marginYd = kLineMarginYd)
{
    std::uint32_t inReach = 0;
    for (const LinePack& p : packs)
        for (std::size_t i = 1; i < way.size(); ++i)
            if (SegmentYd(way[i - 1], way[i], p) <= p.reachYd + marginYd)
            {
                ++inReach;
                break;
            }
    return inReach;
}

// ---- what the row lent a bot, and what is still to be given back ----
struct Owed
{
    bool passive = false;       // the run added the `passive` strategy
    bool pet = false;           // the run put the pet away
    bool duePassive = false;    // to be given back
    bool duePet = false;
    bool block = false;         // nothing may be summoned: from the pets-away order until the pets are due back
    bool starter = false;       // a hunter's first pet was refused while blocked: given after the release
    bool refusalLogged = false; // the core's refusal of this member's potion is in the log
};

// Tries every due give-back and drops an entry only when nothing is lent any more: `give(key, owed)` clears `passive` / `pet`
// when that part really came back, and leaves it set (the bot is teleporting, dead, out of the world) for the next pass.
template <class Book, class Give>
inline void SettleOwed(Book& book, Give give)
{
    for (auto it = book.begin(); it != book.end();)
    {
        Owed& o = it->second;
        if (o.duePet)
            o.block = false;        // the pets are due back: they may be called again, whether or not the give-back works yet
        if ((o.duePassive && o.passive) || (o.duePet && o.pet) || (o.starter && !o.block))
            give(it->first, o);
        if (!o.passive)
            o.duePassive = false;
        if (!o.pet)
            o.duePet = false;
        if (!o.passive && !o.pet && !o.block && !o.starter)
            it = book.erase(it);
        else
            ++it;
    }
}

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

// A far member's gather walk: where he was read, how long he has stood, how often he was walked, and the host's refusal.
struct GatherWalk
{
    std::string name;
    bool seen = false;
    float bestYd = 0.0f;
    std::uint32_t mana = 0, health = 0;
    std::uint32_t roseMs = 0, closerMs = 0;
    float px = 0.0f, py = 0.0f, pz = 0.0f;
    std::uint32_t stillMs = 0, orderAgeMs = 0;
    std::uint32_t orders = 0, refused = 0;
    std::string refusedWhy, order;
};

// What the row remembers (Run::sneak). `quiet` and `petsAway` are what the run asked the host for and has not taken back.
struct State
{
    Phase phase = Phase::Off;
    std::size_t row = static_cast<std::size_t>(-1); // the plan row it belongs to
    std::uint32_t phaseMs = 0;                      // in this phase
    std::uint32_t awayMs = 0;                       // since somebody has been off the map: across phases, over only when everybody is back
    std::uint32_t drinkMs = 0;                      // since the use order
    std::uint32_t walkMs = 0;                       // since the walk order
    std::uint32_t failures = 0;                     // drinks in a row that did not reach every member
    bool drinkSent = false;
    bool resent = false;
    bool walkSent = false;
    std::uint32_t petResends = 0;                   // pets-away orders sent again since the pets step
    bool quiet = false;
    bool petsAway = false;
    std::vector<std::string> turnedBack;            // walkers sent back to the start after they lost the invisibility on the way
    std::uint32_t seenCount = 0;
    std::string who;                                // the member the last wait or failure names
    std::vector<GatherWalk> gatherWalks;            // members outside the gather radius while the gather waits
    std::uint32_t gatherDrinkWaitMs = 0, gatherWalkWaitMs = 0;

    bool Active() const { return quiet || petsAway; }
    void Reset() { *this = State(); }
    // A step entered again (a wipe's walk back, a resume): the row starts over, what the host still holds is kept until `End` gives it back.
    void ResetRow()
    {
        bool const q = quiet, p = petsAway;
        std::size_t const r = row;
        std::uint32_t const gone = awayMs;
        *this = State();
        awayMs = gone;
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
    bool bagsFull = false;         // holds no item and has no room for one: the run's give cannot reach it
    float wayYd = -1.0f;           // the length of the way he will walk to the end point; < 0: no route (or not read yet)
    std::uint32_t petsOut = 0;     // pets, guardians, totems and demons he has out or is summoning
    bool resting = false;          // seated: drinking or eating
    std::uint32_t manaPct = 100, healthPct = 100;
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
    std::uint32_t auraMaxMs = 0;        // how long the item's invisibility lasts when fresh (0: not known)
    bool packRead = false;              // the live packs around the start were read
};

enum class Act : std::uint8_t { None, GoEnd, GoStart, PetsAway, Drink, Walk, End, QuietOff, Back, WalkMember };

struct Out
{
    Act act = Act::None;
    bool done = false;     // the row is over (with `End`: the order goes out on the same tick)
    bool pause = false;
    std::string text;      // the pause reason, or the done note
    std::string note;      // the status note of a waiting tick
    std::string who;                // Back: the walker who goes back to the start; WalkMember: the gather walker
    bool needPackRead = false;      // the gather needs the live pack read around the start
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

inline void ResetGather(State& s)
{
    s.gatherWalks.clear();
    s.gatherDrinkWaitMs = 0;
    s.gatherWalkWaitMs = 0;
}

inline void EnterGather(State& s)
{
    if (s.phase != Phase::Gather)
    {
        s.phase = Phase::Gather;
        s.phaseMs = 0;
        ResetGather(s);
    }
}

inline GatherWalk* FindGatherWalk(State& s, const std::string& name)
{
    for (GatherWalk& w : s.gatherWalks)
        if (w.name == name)
            return &w;
    return nullptr;
}

// Standing on the end of the line: within the radius on the ground plane and kHeightYd of height.
inline bool AtEnd(const In& in, const Member& m)
{
    return m.onMap && AtPoint(m.x, m.y, m.z, in.endX, in.endY, in.endZ, ArriveYd(in), kHeightYd);
}

// On the end side: nearer to the end than to the start (the seen party's way out: it is not walked back through the room).
inline bool EndSide(const In& in, const Member& m)
{
    return m.onMap && Dist3(m.x, m.y, m.z, in.endX, in.endY, in.endZ) < Dist3(m.x, m.y, m.z, in.startX, in.startY, in.startZ);
}

// Some of the party is over already, or on the end side of the line (a resume after a pause in the middle): nobody is walked back and nobody gathers, the ones
// left behind drink where they stand and walk.
inline bool AnyAtEnd(const In& in)
{
    for (const Member& m : in.members)
        if (EndSide(in, m))
            return true;
    return false;
}

inline float LineYd(const In& in)
{
    return Dist3(in.startX, in.startY, in.startZ, in.endX, in.endY, in.endZ);
}

inline std::uint32_t WalkTimeMs(const In& in)
{
    return static_cast<std::uint32_t>(LineYd(in) / kWalkYdPerSec * 1000.0f);
}

// The invisibility a walker needs before the walk starts: the walk from where he stands, at the walking pace, plus a margin.
// The straight line is no measure (a way round a wall is longer): the host reads each walker's real way. No route: never enough.
inline std::uint32_t NeedAuraMs(const Member& m)
{
    if (m.wayYd < 0.0f)
        return 0xffffffffu;
    return static_cast<std::uint32_t>(m.wayYd / kWalkYdPerSec * 1000.0f) + kWalkMarginMs;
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

// What the party's bots have out, or are summoning, that would walk beside it visible; `who` names the owners.
inline std::uint32_t PetsOut(const In& in, std::string& who)
{
    std::uint32_t n = 0;
    for (const Member& m : in.members)
        if (!m.player && m.petsOut)
        {
            n += m.petsOut;
            who += (who.empty() ? "" : ", ") + m.name;
        }
    return n;
}

// The look before the item and before the walk. True: something is still there and `o` is the tick's verdict (sent away again, or
// after kPetSendAgain of those the pause).
inline bool PetsStillOut(State& s, const In& in, Out& o)
{
    std::string who;
    std::uint32_t const n = PetsOut(in, who);
    if (!n)
        return false;
    std::string const what = std::to_string(n) + " pet(s) still out (" + who + ")";
    if (s.petResends >= kPetSendAgain)
    {
        o.pause = true;
        o.text = "sneak: " + what + " after " + std::to_string(s.petResends) + " more tries to send them away; dismiss them, then .bot run resume";
        return true;
    }
    ++s.petResends;
    o.act = Act::PetsAway;
    o.note = "sneak: " + what + ": sent away again";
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
    std::string why = (who.empty() ? std::string("a member") : who) + " is in combat";
    if (in.dead > 0 || !in.leadAlive)
        why = (in.deadNames.empty() ? std::string("a member") : in.deadNames.front()) + " is dead";
    else
        for (const Member& m : in.members)
            if (!m.onMap)
            {
                why = m.name + " is on another map";
                break;
            }
    o.note = "sneak: " + why + ": quiet and pets back, the fight rules take over";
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
    bool gone = in.dead > 0 || !in.leadAlive;
    for (const Member& m : in.members)
        if (!m.onMap)
            gone = true;
    if (gone || AnyCombat(in))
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
    // Everybody on the other side: the row is done, whatever state it is in (a resume after a pause starts at `Off` with the party
    // already there, and must never walk anybody back visible).
    if (!in.members.empty() && in.dead == 0 && in.leadAlive && PartyAtEnd(in))
    {
        o.done = true;
        o.text = "sneak: the party stands on the other side";
        if (s.phase == Phase::Walk)
        {
            std::string aura;
            for (const Member& m : in.members)
                if (!m.player)
                    aura += (aura.empty() ? "" : ", ") + m.name + " " + Secs(m.auraLeftMs) + " s";
            o.text += " after " + Num1(static_cast<float>(s.walkMs + dt) / 1000.0f) + " s; aura left " + aura;
        }
        if (s.Active())
            o.act = Act::End;
        s.quiet = false;
        s.petsAway = false;
        return o;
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
    const Member* away = nullptr;
    for (const Member& m : in.members)
        if (!m.player && !m.onMap && !away)
            away = &m;
    s.awayMs = away ? s.awayMs + dt : 0;
    // A real player in the party: the bots do nothing here.
    if (in.realPlayer)
    {
        if (s.phase != Phase::Player)
        {
            s.phase = Phase::Player;
            s.phaseMs = 0;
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
            EnterGather(s);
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
            // Nobody is played on while a member is off the map: wait for him, and pause once after the gather's cap. The clock is
            // the member's time away, not this phase's: a row seen and gathered again must not start it over.
            if (away)
            {
                EnterGather(s);
                if (s.awayMs >= kGatherCapMs)
                {
                    o.pause = true;
                    o.text = "sneak: " + away->name + " is on another map after " + Secs(kGatherCapMs) + " s; bring it, then .bot run resume";
                    return o;
                }
                o.note = "sneak: gathering: " + away->name + " is on another map";
                return o;
            }
            // The gather's conditions hold until the item is used: the party broken up (a fight, a death) goes back to Gather.
            if (in.dead > 0)
            {
                std::string names;
                for (const std::string& n : in.deadNames)
                    names += (names.empty() ? "" : ", ") + n;
                o.note = "sneak: waiting for " + (names.empty() ? std::to_string(in.dead) + " dead members" : names) + " to be raised";
                EnterGather(s);
                return o;
            }
            if (combat)
            {
                o.note = "sneak: waiting for the fight to end";
                EnterGather(s);
                return o;
            }
            bool const partly = AnyAtEnd(in);
            float const atStart = partly ? 0.0f : Dist3(in.leadX, in.leadY, in.leadZ, in.startX, in.startY, in.startZ);
            const Member* farthest = nullptr;
            for (const Member& m : in.members)
                if (!partly && !m.player && m.yd > kGatherYd && (!farthest || m.yd > farthest->yd))
                    farthest = &m;
            if (atStart > kStartYd)
            {
                EnterGather(s);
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
            if (farthest)
            {
                EnterGather(s);
                std::uint32_t const now = s.phaseMs + 1u;
                std::vector<GatherWalk> next;
                bool drinking = false, coming = false, needPack = false;
                const Member* pick = nullptr;
                float pickYd = 0.0f;
                const Member* blocked = nullptr;
                std::string blockedText;
                for (const Member& m : in.members)
                {
                    if (m.player || m.yd <= kGatherYd || m.yd >= 1000.0f)
                        continue;
                    GatherWalk const* old = FindGatherWalk(s, m.name);
                    GatherWalk w = old ? *old : GatherWalk();
                    w.name = m.name;
                    if (!w.seen)
                    {
                        w.seen = true;
                        w.bestYd = m.yd;
                        w.mana = m.manaPct;
                        w.health = m.healthPct;
                        w.px = m.x;
                        w.py = m.y;
                        w.pz = m.z;
                        w.orderAgeMs = kGatherStillMs; // due at once
                        if (m.resting)
                            w.roseMs = now; // seated: given one rising window before he is walked
                    }
                    else
                        w.orderAgeMs += dt;
                    if (m.manaPct > w.mana || m.healthPct > w.health)
                        w.roseMs = now;
                    w.mana = m.manaPct;
                    w.health = m.healthPct;
                    if (m.yd < w.bestYd - 0.5f)
                    {
                        w.bestYd = m.yd;
                        w.closerMs = now;
                    }
                    if (Dist3(m.x, m.y, m.z, w.px, w.py, w.pz) > kGatherWalkMoveYd)
                    {
                        w.px = m.x;
                        w.py = m.y;
                        w.pz = m.z;
                        w.stillMs = 0;
                    }
                    else
                        w.stillMs += dt;
                    bool const eats = m.resting && w.roseMs != 0 && now >= w.roseMs && now - w.roseMs <= kGatherRisingMs;
                    bool const closer = w.closerMs != 0 && now >= w.closerMs && now - w.closerMs <= kGatherComingMs;
                    drinking = drinking || eats;
                    coming = coming || closer;
                    if (w.refused >= kGatherWalkRefusals &&
                        (!blocked || m.yd > blocked->yd))
                    {
                        blocked = &m;
                        blockedText = "sneak: " + m.name + " is " + Num1(m.yd) + " yd from the lead bot and his walk was refused (" +
                            w.refusedWhy + "); bring it, then .bot run resume";
                    }
                    else if (w.orders >= kGatherWalkTries && w.stillMs >= kGatherStillMs &&
                        (!blocked || m.yd > blocked->yd))
                    {
                        blocked = &m;
                        blockedText = "sneak: " + m.name + " did not walk to the lead bot (" + Num1(m.yd) + " yd away after " +
                            std::to_string(w.orders) + " walks); bring it, then .bot run resume";
                    }
                    bool const due = w.orders == 0 || (w.stillMs >= kGatherStillMs && w.orderAgeMs >= kGatherStillMs);
                    if (!eats && w.refused < kGatherWalkRefusals && w.orders < kGatherWalkTries && due)
                    {
                        if (!in.packRead)
                            needPack = true;
                        else if (!pick || m.yd > pickYd)
                        {
                            pick = &m;
                            pickYd = m.yd;
                        }
                    }
                    next.push_back(w);
                }
                s.gatherWalks.swap(next);
                if (drinking && s.gatherDrinkWaitMs < kGatherDrinkWaitMs)
                    s.gatherDrinkWaitMs += std::min(dt, kGatherDrinkWaitMs - s.gatherDrinkWaitMs);
                else if (coming && s.gatherWalkWaitMs < kGatherWalkWaitMs)
                    s.gatherWalkWaitMs += std::min(dt, kGatherWalkWaitMs - s.gatherWalkWaitMs);
                if (blocked)
                {
                    o.pause = true;
                    o.text = blockedText;
                    return o;
                }
                if (s.phaseMs > kGatherCapMs + s.gatherDrinkWaitMs + s.gatherWalkWaitMs)
                {
                    o.pause = true;
                    o.text = "sneak: the party did not gather within " + Num1(kGatherYd) + " yd of the lead bot: " + farthest->name + " is " +
                        Num1(farthest->yd) + " yd away; gather it, then .bot run resume";
                    return o;
                }
                if (pick)
                {
                    if (GatherWalk* const g = FindGatherWalk(s, pick->name))
                    {
                        ++g->orders;
                        g->orderAgeMs = 0;
                        g->stillMs = 0;
                        g->order.clear();
                    }
                    o.act = Act::WalkMember;
                    o.who = pick->name;
                    o.note = "sneak: gathering: " + pick->name + " is " + Num1(pick->yd) + " yd from the lead bot: walking to it";
                    return o;
                }
                if (needPack)
                {
                    o.needPackRead = true;
                    o.note = "sneak: gathering: " + farthest->name + " is " + Num1(farthest->yd) +
                        " yd from the lead bot (reading the way for live packs)";
                    return o;
                }
                o.note = "sneak: gathering: " + farthest->name + " is " + Num1(farthest->yd) + " yd from the lead bot";
                return o;
            }
            if (s.phase == Phase::Gather)
            {
                s.phase = Phase::Ready;
                s.phaseMs = 0;
                ResetGather(s);
            }
            if (s.phase == Phase::Ready)
            {
                // Every member holds the item and it is off cooldown (item and category).
                const Member* worst = nullptr;
                std::string reason;
                std::uint32_t worstMs = 0;
                for (const Member& m : in.members)
                {
                    if (m.player || AtEnd(in, m))
                        continue;
                    // The way he will walk decides, before anybody drinks: none, no start; longer than the item can ever last, the
                    // row is wrong and waiting helps nobody.
                    if (m.wayYd < 0.0f)
                    {
                        if (s.phaseMs >= kGatherCapMs)
                        {
                            o.pause = true;
                            o.text = "sneak: " + m.name + " has no way to the other side after " + Secs(kGatherCapMs) + " s; then .bot run resume";
                            return o;
                        }
                        o.note = "sneak: waiting for " + m.name + ": no way to the other side";
                        return o;
                    }
                    if (in.auraMaxMs && NeedAuraMs(m) + kPotionTickMs >= in.auraMaxMs)
                    {
                        o.pause = true;
                        o.text = "sneak: plan fault: the way of " + m.name + " to the other side is " + Num1(m.wayYd) + " yd (" +
                            Secs(NeedAuraMs(m)) + " s), longer than " + in.itemName + " lasts (" + Secs(in.auraMaxMs) + " s); change the row";
                        return o;
                    }
                    // Invisible with time to spare for the whole walk: neither the item nor the cooldown matters. Anybody with less
                    // waits out the cooldown, so a second round goes out only when everybody still has enough.
                    if (m.auraLeftMs >= std::max(KeepAuraMs(WalkTimeMs(in)), NeedAuraMs(m)))
                        continue;
                    if (!m.hasItem)
                    {
                        std::string const why = m.bagsFull ? "has full bags, so " + in.itemName + " cannot be given to it"
                                                           : "holds no " + in.itemName;
                        if (m.bagsFull || s.phaseMs >= kItemGraceMs)
                        {
                            o.pause = true;
                            o.text = "sneak: " + m.name + " " + why + "; then .bot run resume";
                            return o;
                        }
                        o.note = "sneak: waiting for " + m.name + ": " + why;
                        return o;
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
                    if (s.quiet)
                    {
                        o.act = Act::QuietOff; // #1265: a refused use order sent the row back here: nobody waits quiet
                        s.quiet = false;
                    }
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
            s.quiet = true;
            s.petResends = 0;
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
                if (PetsStillOut(s, in, o))
                    return o;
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
                if (m.player || AtEnd(in, m))
                    continue;
                if (m.auraLeftMs < NeedAuraMs(m))
                {
                    all = false;
                    missing += (missing.empty() ? "" : ", ") + m.name;
                }
            }
            if (all)
            {
                if (PetsStillOut(s, in, o))
                    return o;
                s.phase = Phase::Walk;
                s.phaseMs = 0;
                s.walkMs = 0;
                s.walkSent = true;
                s.failures = 0;
                s.turnedBack.clear();
                o.act = Act::Walk;
                o.note = "sneak: walking to " + Num1(in.endX) + " " + Num1(in.endY) + " " + Num1(in.endZ);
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
                    o.text = "sneak: " + missing + " showed no invisibility (or too little for the walk) after " + in.itemName + " was used, " + std::to_string(s.failures) +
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
            std::string owners;
            if (std::uint32_t const out = PetsOut(in, owners))
            {
                o.act = Act::PetsAway;
                o.note = "sneak: " + std::to_string(out) + " pet(s) out on the way (" + owners + "): sent away";
                return o;
            }
            // A walker whose invisibility ran out on the way, with nobody in combat (no hostile noticed him), goes on to the nearer end: to
            // the landing is the walk he already has, else he goes back to the start. One order a tick, once each.
            for (const Member& m : in.members)
            {
                if (m.player || m.auraLeftMs != 0 || AtEnd(in, m) || EndSide(in, m) ||
                    std::find(s.turnedBack.begin(), s.turnedBack.end(), m.name) != s.turnedBack.end())
                    continue;
                s.turnedBack.push_back(m.name);
                o.act = Act::Back;
                o.who = m.name;
                o.note = "sneak: " + m.name + " lost the invisibility on the way: back to the start";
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
            if (away || AnyAtEnd(in))
                return o;       // some are over: nobody is walked back, the rest play the row from where they stand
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
