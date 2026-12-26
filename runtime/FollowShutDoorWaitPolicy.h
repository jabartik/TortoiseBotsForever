#pragma once
// runtime/FollowShutDoorWaitPolicy.h
//
// The pure rules of TortoiseBots.Run.FollowShutDoorWaitSec (default 30 s; 0 = off = the base): in a bot-led five-man
// dungeon run a member (never the lead bot) whose follow walks toward a shut DOOR waits for it. The wait begins only
// with the door within 8 yd along his way; a walk begun farther out ends 3 yd short of the door. A started wait is judged
// again once a second and ends at once when the door is open, his way no longer crosses it, or a fight has him. The
// clock is per member and door entry and runs from the first shut meeting: at most N seconds, then that door is free
// for him. Seeing the door open clears the mark. An ask after a minute clears it at any distance, and an ask from
// beyond 10 yd clears it after more than 6 s.
// One run event (`gate-wait`) is written per wait at its end.
//
// The way round: the member joins the lead's recorded track by a straight leg or a complete path around the door.
// Without a route he waits and looks again before the door becomes free. A chosen round pauses the clock while
// waiting to launch outside a fight, and for a limited time in a fight.
//
// The whole follow side is here (BeforeFollow, Net); the host's World only reads the game
// (ai/playerbot/FollowShutDoorGlue.h, ReachTargetActions.cpp). Tables: tools/test_follow_shut_door_wait_policy.cpp; the
// follow path with the run: tools/test_follow_shut_door_wait_tick.cpp.
#include "RunDoorWatchPolicy.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace FollowDoorWait
{
// The periodic spline check runs at most this often per bot (the door cache also samples at this rate).
inline constexpr std::uint32_t kSampleMs = 250;
// Only a shut door from the cache within this distance of the bot is tested on a running follow.
inline constexpr float kReachYd = 12.0f;
// The next stretch of the running way that is tested on a spline; the wait begins only this near the door along the way.
inline constexpr float kAheadYd = 8.0f;
// A follow walk begun farther from the door than that ends this far short of it.
inline constexpr float kStopShortYd = 3.0f;
// A running walk that crosses a shut door this near is looked at on every update; with less than kGoOnYd left he goes
// on (a stop would leave him in the doorway).
inline constexpr float kCloseYd = 6.0f;
inline constexpr float kGoOnYd = 0.5f;
// Added to an object's own box for the net over a running walk.
inline constexpr float kBoxMarginYd = 3.0f;
// No shut door this near the bot: no path query.
inline constexpr float kNearCheckYd = 40.0f;
// A path query at most this often per bot; a started wait is judged again as often.
inline constexpr std::uint32_t kRouteEveryMs = 1000;
// The way is probed for the door in pieces of this length.
inline constexpr float kProbeYd = 1.0f;
// The lead's track is joined no farther away than this, walked no longer than kRoundMaxYd and ends kRoundStopYd short of
// him; two of its points farther apart than kTrackGapYd are one walk only up to kTrackDashYd (a Charge) with ends that see
// each other over a floor, else a summon or a teleport. The round ends after the wait's seconds without kRoundProgressYd
// of progress along the track.
inline constexpr float kRoundJoinYd = 25.0f;
inline constexpr float kRoundSearchGapYd = 6.0f;
inline constexpr std::size_t kRoundSearchLimit = 4;
inline constexpr float kRoundMaxYd = 60.0f;
inline constexpr float kRoundStartYd = 1.5f;
inline constexpr float kRoundStopYd = 2.0f;
inline constexpr float kTrackGapYd = 10.0f;
inline constexpr float kTrackDashYd = 30.0f;
inline constexpr float kRoundProgressYd = 5.0f;
// This near the lead with the door not between them (or this much of the track left) he has arrived: no clock.
inline constexpr float kRoundArrivedYd = 5.0f;
// The shipped default of TortoiseBots.Run.FollowShutDoorWaitSec: longer than the 20 s a Stratholme trap gate stays shut.
inline constexpr std::int32_t kDefaultWaitSec = 30;

// Why a wait ended, for the one `gate-wait` event.
enum class Why : std::uint8_t
{
    None,
    Open,
    TimeUp,
    Dead,
    RunEnded,
    Through, // his way no longer crosses the door
    Fight,
    Round, // the lead's own track goes round the door: he walks it
    RefusedTimeUp,
    Disabled,
};

inline char const* WhyText(Why why)
{
    switch (why)
    {
        case Why::Open: return "open";
        case Why::TimeUp: return "time is up";
        case Why::RefusedTimeUp: return "time is up, walk was refused";
        case Why::Dead: return "dead";
        case Why::RunEnded: return "run ended";
        case Why::Disabled: return "door checks disabled";
        case Why::Through: return "through";
        case Why::Fight: return "fight";
        case Why::Round: return "goes round";
        default: return "none";
    }
}

// The key's gate: a positive wait, a bot-led run, a five-man party (not a raid), and never the lead bot.
struct Gate
{
    bool keyOn = false;
    bool botLed = false;
    bool fiveMan = false;
    bool lead = false;
    std::uint32_t waitMs = 0;
};

// Key 0 (or any off gate) is exactly the base: nothing waits and nothing is freed.
inline bool Eligible(Gate const& gate)
{
    if (!gate.keyOn || gate.waitMs == 0)
        return false;
    if (!gate.botLed || !gate.fiveMan || gate.lead)
        return false;
    return true;
}

struct Point
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

struct Key
{
    std::string member;
    std::uint32_t door = 0;
    bool operator<(Key const& other) const
    {
        if (member != other.member)
            return member < other.member;
        return door < other.door;
    }
};

struct Entry
{
    std::uint32_t startMs = 0; // when this member first met the door shut
    bool waiting = false;      // stopped in front of it now
    bool free = false;         // waited the full time and can pass until the door opens or Asked resets the clock
    DoorWatch::NearDoor spot;  // the door's cached object, to see it open again or resolve it
    std::uint32_t askMs = 0;   // the last time this member asked for this door, or stood waiting at it
    bool round = false;        // sent round on the lead's track; startMs is then the last progress on it
    float best = 0.0f;         // the walk's length to the lead at that progress
    Point mark;                // the lead's place then: his walking on is not this member's progress
    Point markSelf;
    std::optional<Point> goal; // the last formation destination supplied for this wait
    bool refusedReturn = false;
    std::optional<std::uint32_t> pausedMs;
    std::uint32_t fightPauseMs = 0;
    std::optional<std::uint32_t> fightPauseSinceMs;
};

struct State
{
    std::map<Key, Entry> entries;
};

struct Decision
{
    bool wait = false;       // the member must stop / stay stopped in front of the shut door
    bool free = false;       // the door is free for this member (timed out, or already timed out)
    bool started = false;    // this call started the wait clock
    bool ended = false;      // this call ended a wait (why and waitedMs are set)
    Why why = Why::None;
    std::uint32_t waitedMs = 0;
};

inline std::uint32_t ElapsedMs(std::uint32_t sinceMs, std::uint32_t nowMs)
{
    return nowMs - sinceMs; // unsigned: right across the clock's 49.7-day wrap
}

inline std::uint32_t WaitedMs(Entry const& e, std::uint32_t nowMs)
{
    std::uint32_t const elapsed = ElapsedMs(e.startMs, e.pausedMs.value_or(nowMs));
    // A sample just before the start is in the upper half of the unsigned range, even across clock wrap.
    return elapsed < 0x80000000u ? elapsed : 0;
}

inline bool RoundTimeUp(Entry const& e, std::uint32_t waitMs, std::uint32_t nowMs)
{
    return !e.free && !e.pausedMs && WaitedMs(e, nowMs) >= waitMs;
}

inline void PauseClock(Entry& e, std::uint32_t nowMs, bool pause)
{
    if (pause && !e.pausedMs)
        e.pausedMs = nowMs;
    if (!pause && e.pausedMs)
    {
        // Keep the time spent before the pause, including when the timer wraps.
        e.startMs += ElapsedMs(*e.pausedMs, nowMs);
        e.pausedMs.reset();
    }
}

inline void PauseRoundClock(Entry& e, std::uint32_t nowMs, std::uint32_t waitMs, bool fighting, bool pending)
{
    // Credit the combat interval just observed before changing how the next interval is counted.
    if (e.fightPauseSinceMs)
    {
        std::uint32_t const left = waitMs - std::min(waitMs, e.fightPauseMs);
        std::uint32_t const paused = std::min(left, ElapsedMs(*e.fightPauseSinceMs, nowMs));
        e.fightPauseMs += paused;
        e.startMs += paused;
    }
    e.fightPauseSinceMs.reset();
    if (fighting && !e.free && e.fightPauseMs < waitMs)
        e.fightPauseSinceMs = nowMs;
    PauseClock(e, nowMs, pending && !fighting && !e.free);
}

// A clock nobody has asked about for this long (more than a refused step's 2 s re-ask) is not this visit's.
inline constexpr std::uint32_t kAskLapseMs = 6000;

inline constexpr float kFreeKeptYd = 10.0f;
inline constexpr std::uint32_t kFreeForgetMs = 60000;

// A free member standing or fighting near the door can go longer between asks. A door seen open is forgotten elsewhere.
inline void Asked(Entry& e, std::uint32_t nowMs, float fromDoorYd = 0.0f)
{
    std::uint32_t const quietMs = ElapsedMs(e.askMs, nowMs);
    if (!e.waiting && !e.pausedMs && !e.fightPauseSinceMs && quietMs > kAskLapseMs &&
        (!e.free || fromDoorYd > kFreeKeptYd || quietMs >= kFreeForgetMs))
    {
        e.startMs = nowMs;
        e.free = false;
        e.round = false;
        e.refusedReturn = false;
        e.fightPauseMs = 0;
    }
    e.askMs = nowMs;
}

// One entry's clock: the wait goes on until the limit, then the member can pass.
inline Decision Expire(State& state, Gate const& gate, std::string const& member, std::uint32_t door,
    std::uint32_t nowMs)
{
    Decision out;
    if (!Eligible(gate))
        return out;
    auto const it = state.entries.find(Key{member, door});
    if (it == state.entries.end())
        return out;
    Entry& e = it->second;
    if (e.free)
    {
        out.free = true;
        return out;
    }
    if (!e.waiting)
        return out;
    std::uint32_t const waited = WaitedMs(e, nowMs);
    if (e.pausedMs || waited < gate.waitMs)
    {
        out.wait = true;
        return out;
    }
    e.waiting = false;
    e.free = true;
    e.askMs = nowMs; // the wait ran out in front of the door
    out.free = true;
    out.ended = true;
    out.why = Why::TimeUp;
    out.waitedMs = waited;
    return out;
}

// The member's follow way crosses `spot.entry` (a shut DOOR from the cache) at nowMs:
//   - gate off: no wait, no free (the base)
//   - still free after Asked checks the last ask: walk on
//   - already waiting: clock from the first shut meeting; at the limit it becomes free and the wait ends (time is up)
//   - first met shut: starts the clock and waits
inline Decision MeetShut(State& state, Gate const& gate, std::string const& member,
    DoorWatch::NearDoor const& spot, std::uint32_t nowMs)
{
    Decision out;
    if (!Eligible(gate))
        return out;
    Key const key{member, spot.entry};
    auto it = state.entries.find(key);
    if (it != state.entries.end())
    {
        it->second.spot = spot;
        Asked(it->second, nowMs);
        if (it->second.free)
        {
            out.free = true;
            return out;
        }
        if (!it->second.waiting)
        {
            // A wait that ended early still uses the first meeting's clock.
            if (!it->second.pausedMs && WaitedMs(it->second, nowMs) >= gate.waitMs)
            {
                it->second.free = true;
                out.free = true;
                return out;
            }
            it->second.goal.reset();
            it->second.waiting = true;
            out.wait = true;
            out.started = true;
            return out;
        }
        out = Expire(state, gate, member, spot.entry, nowMs);
        return out;
    }
    Entry e;
    e.startMs = nowMs;
    e.askMs = nowMs;
    e.waiting = true;
    e.spot = spot;
    state.entries.emplace(key, e);
    out.wait = true;
    out.started = true;
    return out;
}

// The door was seen open: a waiting member's wait ends (`open`) and the entry goes; a free member is freed from
// the free state too, so the next shut meeting starts a fresh wait.
inline Decision SeenOpen(State& state, Gate const& gate, std::string const& member, std::uint32_t door,
    std::uint32_t nowMs)
{
    Decision out;
    if (!Eligible(gate))
        return out;
    auto const it = state.entries.find(Key{member, door});
    if (it == state.entries.end())
        return out;
    Entry const e = it->second;
    state.entries.erase(it);
    if (!e.waiting)
        return out;
    out.ended = true;
    out.why = Why::Open;
    out.waitedMs = WaitedMs(e, nowMs);
    return out;
}

// The member died: every wait of his ends (`dead`) and the member's entries go (free ones too).
inline std::vector<Decision> MemberDied(State& state, Gate const& gate, std::string const& member, std::uint32_t nowMs)
{
    std::vector<Decision> out;
    if (!Eligible(gate))
        return out;
    for (auto it = state.entries.begin(); it != state.entries.end();)
    {
        if (it->first.member != member)
        {
            ++it;
            continue;
        }
        if (it->second.waiting)
        {
            Decision d;
            d.ended = true;
            d.why = Why::Dead;
            d.waitedMs = WaitedMs(it->second, nowMs);
            out.push_back(d);
        }
        it = state.entries.erase(it);
    }
    return out;
}

// The run ended: every active wait ends (`run ended`) and every entry goes.
inline std::vector<Decision> RunEnded(State& state, Gate const& gate, std::uint32_t nowMs)
{
    std::vector<Decision> out;
    if (!Eligible(gate))
        return out;
    for (auto const& entry : state.entries)
    {
        if (!entry.second.waiting)
            continue;
        Decision d;
        d.ended = true;
        d.why = Why::RunEnded;
        d.waitedMs = WaitedMs(entry.second, nowMs);
        out.push_back(d);
    }
    state.entries.clear();
    return out;
}

// The member's active wait (at most one: he stands in front of one door), if any.
inline bool Waiting(State const& state, std::string const& member, std::uint32_t* door = nullptr,
    DoorWatch::NearDoor* spot = nullptr, std::uint32_t* startMs = nullptr)
{
    for (auto const& entry : state.entries)
    {
        if (entry.first.member != member || !entry.second.waiting)
            continue;
        if (door)
            *door = entry.first.door;
        if (spot)
            *spot = entry.second.spot;
        if (startMs)
            *startMs = entry.second.startMs;
        return true;
    }
    return false;
}

// The member was let through a door (entry free=true: his wait or an own step's refusal ran out) and asked for that door
// within kAskLapseMs. `accept(spot)`: what the caller sees of that door. Of several, the one asked for last.
template <class Accept>
bool ShutOut(State const& state, std::string const& member, std::uint32_t nowMs, DoorWatch::NearDoor* spot, Accept accept)
{
    Entry const* found = nullptr;
    for (auto const& entry : state.entries)
    {
        Entry const& e = entry.second;
        if (entry.first.member != member || !e.free || ElapsedMs(e.askMs, nowMs) > kAskLapseMs ||
            (found && ElapsedMs(e.askMs, nowMs) >= ElapsedMs(found->askMs, nowMs)) || !accept(e.spot))
            continue;
        found = &e;
    }
    if (found && spot)
        *spot = found->spot;
    return found != nullptr;
}

inline bool ShutOut(State const& state, std::string const& member, std::uint32_t nowMs, DoorWatch::NearDoor* spot = nullptr)
{
    return ShutOut(state, member, nowMs, spot, [](DoorWatch::NearDoor const&) { return true; });
}

inline bool Free(State const& state, std::string const& member, std::uint32_t door)
{
    auto const it = state.entries.find(Key{member, door});
    return it != state.entries.end() && it->second.free;
}

// The periodic clock update of one member: expires a wait whose seconds are up (time is up). Returns the decision
// of that entry when it ended or is still waiting; otherwise false/no decision.
inline Decision TickMember(State& state, Gate const& gate, std::string const& member, std::uint32_t nowMs)
{
    Decision out;
    if (!Eligible(gate))
        return out;
    for (auto it = state.entries.begin(); it != state.entries.end(); ++it)
    {
        if (it->first.member != member || !it->second.waiting)
            continue;
        out = Expire(state, gate, member, it->first.door, nowMs);
        break;
    }
    return out;
}

// The exact `gate-wait` event text for one wait at its end.
inline std::string EventText(std::string const& member, std::uint32_t door, std::uint32_t waitedMs,
    Why why)
{
    return "gate " + std::to_string(door) + " " + member + ": waited " + std::to_string(waitedMs / 1000) +
        " s (" + WhyText(why) + ")";
}

inline std::string EventText(std::string const& member, std::uint32_t door, std::uint32_t waitedMs,
    std::string const& why)
{
    return "gate " + std::to_string(door) + " " + member + ": waited " + std::to_string(waitedMs / 1000) +
        " s (" + why + ")";
}

// The status line's wording for the waiting members at one door entry.
inline std::string StatusText(std::uint32_t count, std::uint32_t door)
{
    return std::to_string(count) + " waits at the shut gate " + std::to_string(door);
}

// ---- the follow side ------------------------------------------------------------------------------------------------
// World, implemented by the host and by the tick test:
//   Point Self()                               where the bot stands
//   std::vector<DoorWatch::NearDoor> Doors()   the cached doors of his map that read shut now
//   bool Shut(NearDoor const&)                 that door reads shut now
//   bool Crosses(NearDoor const&, Point, Point) the piece of way passes through it
//   std::vector<Point> Way()                   the path to the point he is sent to now (a path query)
//   std::vector<Point> WayToLead()             the path to the one he follows (a path query)
//   std::vector<Point> RoundPathTo(Point)       a complete path from Self(), or empty on failure
//   std::vector<Point> Running()               the rest of his running follow walk, from himself (empty: none)
//   std::vector<Point> LeadTrack()             the lead's recorded way, oldest first, his position now last (empty: none)
//   bool Walkable(Point, Point)                the straight leg may be walked: in sight, floor all along
//   std::size_t SafePoints(route)              how many leading points of a walk round may be walked
//   float BoxYd(NearDoor)                      how far the object's box reaches from its origin (0: not known)
struct Ending
{
    std::uint32_t door = 0;
    std::uint32_t waitedMs = 0;
    Why why = Why::None;
};

struct Memory
{
    State state;
    std::uint32_t netMs = 0;         // the periodic check's clock
    std::uint32_t routeMs = 0;       // the last route check or round launch
    bool shortWalk = false;          // the last route verdict: walk to `stop`, short of a shut door
    Point stop;
    std::uint32_t pointSplineId = 0; // the live spline a "move_follow" point walk launched
    bool walkBack = false;           // the run's own walk back was sent (OwnStepsShutDoors), to `walkBackTo`
    Point walkBackTo;
    bool roundOn = false;            // the last route verdict: the door at `roundSpot` is in the way, go round it
    DoorWatch::NearDoor roundSpot;
    std::vector<Point> round;        // the walk round on the lead's track, from himself (empty: already there)
    bool roundSend = false;          // `round` was decided by a walk back's question: the host sends it
    bool roundStayReturn = false;
    std::uint32_t roundSplineId = 0; // the live spline the walk round launched (the host's)
    Point roundStart;
    std::uint32_t roundStartedMs = 0;
    Point roundEnd;                  // the end of that spline, even if a later question reads a different route
    bool roundLaunch = false;        // chosen or interrupted, waiting to launch after ordinary actions
    // The stop's idle generator would end a spline launched in the same update.
    std::optional<std::uint32_t> roundStopMs;
    std::uint64_t roundTeleportGeneration = 0;
    std::optional<std::uint32_t> roundSearchMs;
    std::pair<std::uint32_t, std::uint32_t> roundSearchMap;
    std::vector<Point> roundSearchWay;
    bool roundSearchFresh = false;
    bool roundViaPath = false;
    bool roundForRefusedPath = false;
};

inline void WaitForRefusedReturn(Memory& memory, Gate const& gate, std::string const& member,
    DoorWatch::NearDoor const& spot, std::uint32_t nowMs)
{
    if (!MeetShut(memory.state, gate, member, spot, nowMs).wait)
        return;
    Entry& e = memory.state.entries.at(Key{member, spot.entry});
    e.goal.reset();
    e.refusedReturn = true;
}

enum class Action : std::uint8_t
{
    Follow,    // the follow as always
    WalkShort, // walk to Memory::stop instead
    Wait,      // stand
    WalkRound, // walk Memory::round
    StopRound, // the live round's remaining way is unsafe
};

inline float Yd(Point const& a, Point const& b)
{
    float const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

struct RoundRetryFacts
{
    std::uint32_t nowMs = 0;
    bool idle = false;
    bool moving = false;
    bool canMove = false;
    bool casting = false;
    bool sameMap = false;
    bool sameTeleport = false;
};

enum class RoundRetry { Discard, Wait, Launch };

inline RoundRetry DecideRoundRetry(Memory const& memory, RoundRetryFacts const& facts)
{
    if (!memory.roundLaunch || !memory.roundOn || !facts.sameMap || !facts.sameTeleport)
        return RoundRetry::Discard;
    if (!facts.idle || facts.moving || !facts.canMove || facts.casting || memory.roundStopMs == facts.nowMs)
        return RoundRetry::Wait;
    return RoundRetry::Launch;
}

inline bool RoundPending(Memory const& memory)
{
    return memory.roundLaunch || (memory.roundSend && !memory.round.empty());
}

inline void RoundLaunched(Memory& memory, std::uint32_t splineId, std::uint32_t nowMs)
{
    memory.roundSplineId = splineId;
    memory.roundStart = memory.round.front();
    memory.roundStartedMs = nowMs;
    memory.roundEnd = memory.round.back();
    memory.routeMs = nowMs ? nowMs : 1;
}

inline void RoundClock(Memory& memory, std::string const& member, std::uint32_t nowMs, std::uint32_t waitMs,
    bool fighting)
{
    auto const it = memory.state.entries.find(Key{member, memory.roundSpot.entry});
    if (it == memory.state.entries.end())
        return;
    Entry& e = it->second;
    PauseRoundClock(e, nowMs, waitMs, fighting, RoundPending(memory));
    e.askMs = nowMs;
}

inline void TrackRound(Memory& memory, std::string const& member, Point const& self, bool running, bool fighting,
    std::uint32_t nowMs, std::uint32_t waitMs)
{
    if (!running && memory.roundSplineId)
    {
        memory.roundSplineId = 0;
        memory.roundLaunch = Yd(self, memory.roundEnd) > kRoundStartYd;
    }
    RoundClock(memory, member, nowMs, waitMs, fighting);
}

inline void ForgetRound(Memory& memory, std::string const& member, std::uint32_t nowMs, std::uint32_t waitMs)
{
    memory.roundLaunch = false;
    memory.roundOn = false;
    memory.roundSend = false;
    memory.roundStayReturn = false;
    memory.roundSplineId = 0;
    RoundClock(memory, member, nowMs, waitMs, false);
    memory.roundStopMs.reset();
    memory.round.clear();
    memory.routeMs = 0;
    memory.roundForRefusedPath = false;
}

inline float DistanceToDoor(Point const& point, DoorWatch::NearDoor const& door)
{
    DoorWatch::DoorBox const& box = door.box;
    if (!box.known)
        return Yd(point, Point{door.x, door.y, door.z});
    float local[3];
    DoorWatch::ToDoorLocal(box, point.x, point.y, point.z, local);
    Point const nearest{std::clamp(local[0], box.low[0], box.high[0]),
        std::clamp(local[1], box.low[1], box.high[1]), std::clamp(local[2], box.low[2], box.high[2])};
    return Yd(Point{local[0], local[1], local[2]}, nearest);
}

inline Point Between(Point const& a, Point const& b, float t)
{
    return Point{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

// The point `yd` along the way (its start below 0, its end past its length).
inline Point PointAlong(std::vector<Point> const& way, float yd)
{
    if (way.empty())
        return Point{};
    for (std::size_t i = 1; i < way.size(); ++i)
    {
        float const seg = Yd(way[i - 1], way[i]);
        if (yd <= seg && seg > 0.0f)
            return Between(way[i - 1], way[i], yd <= 0.0f ? 0.0f : yd / seg);
        yd -= seg;
    }
    return way.back();
}

// How far along the way the first of `doors` is crossed (the probe piece that crosses, halved down to the door), within
// `maxYd`; -1: none.
template <class World>
float FirstCrossing(World& world, std::vector<Point> const& way, std::vector<DoorWatch::NearDoor> const& doors,
    float maxYd, DoorWatch::NearDoor const** out)
{
    float along = 0.0f;
    for (std::size_t i = 1; i < way.size() && along < maxYd; ++i)
    {
        float const seg = Yd(way[i - 1], way[i]);
        std::size_t const pieces = std::size_t(std::ceil(seg / kProbeYd));
        for (std::size_t k = 0; k < pieces; ++k)
        {
            float const t0 = float(k) / float(pieces), t1 = float(k + 1) / float(pieces);
            if (along + seg * t0 >= maxYd)
                return -1.0f;
            Point const a = Between(way[i - 1], way[i], t0), b = Between(way[i - 1], way[i], t1);
            for (DoorWatch::NearDoor const& door : doors)
                if (world.Crosses(door, a, b))
                {
                    float lo = t0, hi = t1;
                    for (int n = 0; n < 4; ++n)
                    {
                        float const mid = 0.5f * (lo + hi);
                        if (world.Crosses(door, a, Between(way[i - 1], way[i], mid)))
                            hi = mid;
                        else
                            lo = mid;
                    }
                    float const at = along + seg * hi;
                    if (at > maxYd)
                        return -1.0f;
                    if (out)
                        *out = &door;
                    return at;
                }
        }
        along += seg;
    }
    return -1.0f;
}

// The shut doors within `yd` that are not free for this member. The host's list names every door near the party, open
// ones too, and is up to a second old; whether one is shut is read from the door itself, and only for the near ones.
// `boxed` (the net over a running walk): an object within kNearCheckYd also counts as far out as its own box reaches from
// its origin plus kBoxMarginYd (Blackrock Depths object 161462: the origin is a corner of it).
template <class World>
std::vector<DoorWatch::NearDoor> DoorsWithin(Memory& memory, std::string const& member, World& world, float yd,
    std::uint32_t nowMs, bool boxed = false)
{
    std::vector<DoorWatch::NearDoor> out;
    Point const self = world.Self();
    for (DoorWatch::NearDoor const& door : world.Doors())
    {
        float const fromDoor = Yd(self, Point{door.x, door.y, door.z});
        if (fromDoor > yd && (!boxed || fromDoor > kNearCheckYd || fromDoor > world.BoxYd(door) + kBoxMarginYd))
            continue;
        auto const it = memory.state.entries.find(Key{member, door.entry});
        if (it != memory.state.entries.end() && it->second.free)
        {
            Asked(it->second, nowMs, DistanceToDoor(self, door));
            if (it->second.free)
                continue;
            memory.state.entries.erase(it); // nobody asked for too long: the door holds him again
        }
        if (world.Shut(door))
            out.push_back(door);
    }
    return out;
}

template <class World>
bool WalkRoundAt(Memory& memory, std::string const& member, DoorWatch::NearDoor const& door, std::uint32_t waitMs,
    std::uint32_t nowMs, World& world, std::vector<Ending>& out, bool follow = false, bool strict = false);

template <class World>
bool Reconcile(Memory& memory, Gate const& gate, std::string const& member, bool inFight, std::uint32_t nowMs,
    World& world, std::vector<Ending>& out)
{
    for (auto it = memory.state.entries.begin(); it != memory.state.entries.end();)
    {
        if (it->first.member != member)
        {
            ++it;
            continue;
        }
        std::uint32_t const door = it->first.door;
        Entry& e = it->second;
        bool const pending = door == memory.roundSpot.entry && RoundPending(memory);
        bool const active = pending || (door == memory.roundSpot.entry && memory.roundSplineId);
        bool const fightingRound = inFight && (active || e.fightPauseSinceMs || ElapsedMs(e.askMs, nowMs) <= kAskLapseMs);
        if (e.round && !e.free)
            PauseRoundClock(e, nowMs, gate.waitMs, fightingRound, pending);
        std::uint32_t const waited = WaitedMs(e, nowMs);
        bool const refused = e.refusedReturn || (active && memory.roundForRefusedPath);
        if (!world.Shut(e.spot))
        {
            if (e.waiting && e.refusedReturn && !active)
            {
                memory.roundSearchMs.reset();
                if (WalkRoundAt(memory, member, e.spot, gate.waitMs, nowMs, world, out, false, true))
                    return true;
            }
            if (e.waiting)
            {
                out.push_back(Ending{door, waited, Why::Open});
                e.waiting = false;
            }
            if (!(refused && active))
            {
                it = memory.state.entries.erase(it);
                continue;
            }
        }
        if (e.waiting || (e.round && (active || fightingRound)))
            e.askMs = nowMs;
        if (e.round && (active || fightingRound) && RoundTimeUp(e, gate.waitMs, nowMs))
        {
            if (WalkRoundAt(memory, member, e.spot, gate.waitMs, nowMs, world, out, true, refused))
                return true;
            e.round = e.waiting = false;
            e.free = true;
            e.fightPauseSinceMs.reset();
            e.askMs = nowMs;
            out.push_back(Ending{door, waited, Why::TimeUp});
        }
        else if (e.waiting && inFight)
        {
            e.waiting = false;
            out.push_back(Ending{door, waited, Why::Fight});
        }
        else if (e.waiting)
        {
            if (RoundTimeUp(e, gate.waitMs, nowMs) &&
                WalkRoundAt(memory, member, e.spot, gate.waitMs, nowMs, world, out, true, refused))
                return true;
            Decision const d = Expire(memory.state, gate, member, door, nowMs);
            if (d.ended)
                out.push_back(Ending{door, waited, d.why});
        }
        ++it;
    }
    return false;
}

template <class World>
bool CrossesAny(World& world, std::vector<DoorWatch::NearDoor> const& doors, Point const& a, Point const& b)
{
    for (DoorWatch::NearDoor const& door : doors)
        if (world.Crosses(door, a, b))
            return true;
    return false;
}

// One piece of the track (older `a`, newer `b`): walked by the lead, not a jump and not a fall.
template <class World>
bool TrackPiece(World& world, Point const& a, Point const& b)
{
    float const length = Yd(a, b);
    if (length > kTrackDashYd || (length > kTrackGapYd && !world.Walkable(a, b)))
        return false;
    return std::fabs(a.z - b.z) <= std::max(2.5f, std::hypot(a.x - b.x, a.y - b.y)); // a fall
}

template <class World>
std::vector<DoorWatch::NearDoor> ShutRoundDoors(Memory const& memory, std::string const& member, World& world,
    bool strict = false)
{
    std::vector<DoorWatch::NearDoor> shut;
    for (DoorWatch::NearDoor const& door : world.Doors())
        if ((strict || !Free(memory.state, member, door.entry)) && world.Shut(door))
            shut.push_back(door);
    DoorWatch::NearDoor const& round = memory.roundSpot;
    if (memory.roundLaunch && world.Shut(round) &&
        std::none_of(shut.begin(), shut.end(), [&](DoorWatch::NearDoor const& door) {
            return door.guidHi == round.guidHi && door.guidLo == round.guidLo;
        }))
        shut.push_back(round);
    return shut;
}

// A spline substitutes the bot's current position for its first point.
template <class World>
bool RoundStartSafe(Memory const& memory, std::string const& member, World& world)
{
    if (memory.round.size() < 2)
        return false;
    std::vector<Point> route = memory.round;
    route.front() = world.Self();
    float length = 0.0f;
    for (std::size_t i = 1; i < route.size(); ++i)
        length += Yd(route[i - 1], route[i]);
    return length <= kRoundMaxYd && world.Walkable(route[0], route[1]) &&
        !CrossesAny(world, ShutRoundDoors(memory, member, world, memory.roundForRefusedPath), route[0], route[1]) &&
        world.SafePoints(route) == route.size();
}

// The newest point of the lead's track this member can walk to: the straight leg to it may be walked, and neither that
// leg nor the track from it to the lead crosses one of `doors`. `length`: the whole walk, at most `maxYd`.
template <class World>
bool JoinTrack(World& world, std::vector<Point> const& track, std::vector<DoorWatch::NearDoor> const& doors,
    float maxYd, std::size_t& join, float& length)
{
    if (track.size() < 2)
        return false;
    Point const self = world.Self();
    float tail = 0.0f;
    for (std::size_t i = track.size(); i-- > 0;)
    {
        if (i + 1 < track.size())
        {
            float const seg = Yd(track[i], track[i + 1]);
            if (!TrackPiece(world, track[i], track[i + 1]) || CrossesAny(world, doors, track[i], track[i + 1]))
                return false;
            tail += seg;
        }
        float const leg = Yd(self, track[i]);
        if (tail + leg > maxYd)
            return false; // an older point only makes it longer
        if (leg <= kRoundJoinYd && !CrossesAny(world, doors, self, track[i]) && world.Walkable(self, track[i]))
        {
            join = i;
            length = tail + leg;
            return true;
        }
    }
    return false;
}

template <class World>
float RoundPathLength(World& world, std::vector<DoorWatch::NearDoor> const& doors, std::vector<Point> const& path)
{
    float length = 0.0f;
    Point from = world.Self();
    for (std::size_t i = 1; i < path.size(); ++i)
    {
        length += Yd(from, path[i]);
        if (length > kRoundMaxYd || CrossesAny(world, doors, from, path[i]))
            return kRoundMaxYd + 1.0f;
        from = path[i];
    }
    return length;
}

template <class World>
std::vector<Point> SearchRoundPath(World& world, std::vector<Point> const& track,
    std::vector<DoorWatch::NearDoor> const& doors)
{
    Point const self = world.Self();
    Point lastTried = track.back();
    std::size_t searches = 0;
    float tail = 0.0f;
    for (std::size_t i = track.size(); i-- > 0 && searches < kRoundSearchLimit;)
    {
        if (i + 1 < track.size())
        {
            if (!TrackPiece(world, track[i], track[i + 1]) || CrossesAny(world, doors, track[i], track[i + 1]))
                break;
            tail += Yd(track[i], track[i + 1]);
        }
        if (tail + Yd(self, track[i]) > kRoundMaxYd)
            break;
        if (searches && Yd(lastTried, track[i]) < kRoundSearchGapYd)
            continue;
        ++searches;
        lastTried = track[i];
        std::vector<Point> path = world.RoundPathTo(track[i]);
        if (path.size() < 2)
            continue;
        if (Yd(path.back(), track[i]) > 0.0f)
            path.push_back(track[i]);
        if (RoundPathLength(world, doors, path) + tail > kRoundMaxYd)
            continue;
        path.insert(path.end(), track.begin() + i + 1, track.end());
        return path;
    }
    return {};
}

struct RoundWay
{
    std::vector<Point> points;
    float length = 0.0f;
    Point lead;
    bool viaPath = false;
};

// The walk round ends kRoundStopYd short of the lead (empty points: already there).
template <class World>
std::optional<RoundWay> WayRound(Memory& memory, std::string const& member, World& world, std::uint32_t nowMs,
    DoorWatch::NearDoor const* blocked = nullptr, bool fresh = false, bool strict = false,
    std::pair<std::uint32_t, std::uint32_t> instance = {})
{
    std::vector<Point> const track = world.LeadTrack();
    if (track.empty())
        return std::nullopt;
    std::vector<DoorWatch::NearDoor> doors = ShutRoundDoors(memory, member, world, strict);
    if (blocked && world.Shut(*blocked) && std::none_of(doors.begin(), doors.end(), [&](auto const& door) {
            return door.guidHi == blocked->guidHi && door.guidLo == blocked->guidLo;
        }))
        doors.push_back(*blocked);
    std::size_t join = 0;
    float length = 0.0f;
    bool const straight = JoinTrack(world, track, doors, kRoundMaxYd, join, length);
    if (!straight)
    {
        if (doors.empty() && !strict)
            return std::nullopt;
        auto const* mapDoor = blocked ? blocked : doors.empty() ? nullptr : &doors.front();
        auto const map = mapDoor ? std::make_pair(mapDoor->map, mapDoor->instance) : instance;
        // Expiry may override a recent ordinary search, but the callers share that last answer too.
        if (!memory.roundSearchMs || ElapsedMs(*memory.roundSearchMs, nowMs) >= kRouteEveryMs ||
            (fresh && !memory.roundSearchFresh && *memory.roundSearchMs != nowMs))
        {
            memory.roundSearchMs = nowMs;
            memory.roundSearchMap = map;
            memory.roundSearchWay = SearchRoundPath(world, track, doors);
            memory.roundSearchFresh = false;
        }
        if (fresh)
            memory.roundSearchFresh = true;
        auto const& cached = memory.roundSearchWay;
        if (cached.empty() || memory.roundSearchMap != map || Yd(cached.front(), world.Self()) > kRoundStartYd)
            return std::nullopt;
        length = RoundPathLength(world, doors, cached);
        if (length > kRoundMaxYd)
            return std::nullopt;
        join = 1;
    }
    auto const& points = straight ? track : memory.roundSearchWay;
    RoundWay result{{}, length, points.back(), !straight};
    auto& out = result.points;
    float left = length - kRoundStopYd;
    if (left <= 1.0f)
        return result;
    out.push_back(world.Self());
    for (std::size_t i = join; i < points.size() && left > 0.0f; ++i)
    {
        float const seg = Yd(out.back(), points[i]);
        if (seg <= 0.0f || (straight && seg < 0.5f))
            continue;
        out.push_back(seg <= left ? points[i] : Between(out.back(), points[i], left / seg));
        left -= seg;
    }
    if (out.size() < 2)
        out.clear();
    return result;
}

// A door beside the member and lead does not send the member round on a veto.
template <class World>
bool RoundToLead(DoorWatch::NearDoor const& door, World& world)
{
    std::vector<Point> const track = world.LeadTrack();
    return !track.empty() && world.Crosses(door, world.Self(), track.back());
}

template <class World>
bool RoundStillNeeded(DoorWatch::NearDoor const& door, World& world)
{
    std::vector<Point> const track = world.LeadTrack();
    if (track.empty())
        return true;
    Point const self = world.Self(), lead = track.back();
    if (world.Crosses(door, self, lead))
        return true;
    DoorWatch::Spot const from{door.map, door.instance, self.x, self.y, self.z, true};
    DoorWatch::Spot const to{door.map, door.instance, lead.x, lead.y, lead.z, true};
    if (DoorWatch::PlaneUsable(door.box) &&
        DoorWatch::PlaneCrossed(door.box, from, to))
        return true;
    std::vector<Point> const way = world.WayToLead();
    return way.size() < 2 || FirstCrossing(world, way, {door}, kRoundMaxYd, nullptr) >= 0.0f;
}

// The host's question for the run's gate hold (GateHoldTick): is this member left behind a shut gate? ownStepsOn:
// TortoiseBots.Run.OwnStepsShutDoors (off: a free member walks through). No walk round is pending, ShutOut, and the door
// reads shut now and stands between him and the lead bot (no lead track: not known, so no).
template <class World>
bool ShutOutOfGate(Memory const& memory, Gate const& gate, std::string const& member, bool ownStepsOn, std::uint32_t nowMs,
    World& world, DoorWatch::NearDoor* spot = nullptr)
{
    if (!Eligible(gate) || !ownStepsOn || RoundPending(memory))
        return false;
    return ShutOut(memory.state, member, nowMs, spot, [&world](DoorWatch::NearDoor const& door) {
        return world.Shut(door) && !world.LeadTrack().empty() && RoundStillNeeded(door, world);
    });
}

template <class World>
bool RejoinRound(Memory& memory, std::string const& member, World& world, std::uint32_t nowMs, std::uint32_t waitMs)
{
    auto const it = memory.state.entries.find(Key{member, memory.roundSpot.entry});
    bool const fresh = it != memory.state.entries.end() && WaitedMs(it->second, nowMs) >= waitMs;
    auto way = WayRound(memory, member, world, nowMs, &memory.roundSpot, fresh, memory.roundForRefusedPath);
    memory.round.clear();
    if (!way || way->points.empty())
        return false;
    memory.round = std::move(way->points);
    memory.roundViaPath = way->viaPath;
    memory.round.resize(std::min(memory.round.size(), world.SafePoints(memory.round)));
    return RoundStartSafe(memory, member, world);
}

// The run's question for its lead bot's walk back to a member waiting at `door`: only to a door he went through himself.
// From the newest point of his track: the first one within `maxYd` of the door's origin whose straight line from him does
// not cross the door, and only with an older piece of the track that does. Never behind that piece; a jump ends the search.
template <class World>
bool LeadBackPoint(World& world, DoorWatch::NearDoor const& door, float maxYd, Point& out)
{
    std::vector<Point> const track = world.LeadTrack();
    if (track.size() < 2)
        return false;
    Point const lead = track.back();
    Point const origin{door.x, door.y, door.z};
    bool found = false;
    for (std::size_t i = track.size() - 1; i > 0; --i)
    {
        if (!found && Yd(track[i], origin) <= maxYd && !world.Crosses(door, lead, track[i]))
        {
            found = true;
            out = track[i];
        }
        if (Yd(track[i - 1], track[i]) > kTrackDashYd)
            return false;
        if (world.Crosses(door, track[i - 1], track[i]))
            return found;
    }
    return false;
}

// Send this member round `door`: any wait of his there ends. The walk stops before the first point that would wake a
// sleeping group or enter a side room (World::SafePoints). False: no way, or no progress for `waitMs`. `follow`: a
// follow's question; arrived beside the lead it restarts the seconds and he stays there (the run's walk back does not).
template <class World>
bool WalkRoundAt(Memory& memory, std::string const& member, DoorWatch::NearDoor const& door, std::uint32_t waitMs,
    std::uint32_t nowMs, World& world, std::vector<Ending>& out, bool follow, bool strict)
{
    auto const current = memory.state.entries.find(Key{member, door.entry});
    if (current != memory.state.entries.end() &&
        ((!strict && current->second.free) || (follow && current->second.goal && !RoundStillNeeded(door, world))))
        return false;
    bool const lastTry = current != memory.state.entries.end() && RoundTimeUp(current->second, waitMs, nowMs);
    if (memory.roundLaunch || memory.roundSend || memory.roundSplineId)
    {
        if (memory.roundSpot.entry != door.entry)
            return false;
        if (memory.roundLaunch && !lastTry)
            return true;
    }
    auto route = WayRound(memory, member, world, nowMs, &door, lastTry, strict);
    if (!route)
        return false;
    auto& way = route->points;
    float const length = route->length;
    auto const at = memory.state.entries.emplace(Key{member, door.entry}, Entry{});
    Entry& e = at.first->second;
    if (at.second)
        e.startMs = e.askMs = nowMs;
    Asked(e, nowMs);
    Point const lead = route->lead;
    bool const waiting = e.waiting;
    std::uint32_t const waited = waiting ? WaitedMs(e, nowMs) : 0;
    Point const self = world.Self();
    bool const arrived = follow && !world.Crosses(door, self, lead) && (strict ? length <= kRoundStopYd + 1.0f :
        length <= kRoundArrivedYd || (!route->viaPath && Yd(self, lead) <= kRoundArrivedYd));
    if (!way.empty())
        way.resize(std::min(way.size(), world.SafePoints(way)));
    if (way.size() < 2 && !arrived)
        return false;
    if (way.size() >= 2 && route->viaPath && !world.Walkable(self, way[1]))
        return false;
    bool const progress = arrived || !e.round || (Yd(e.markSelf, self) >= kRoundProgressYd &&
        length - Yd(e.mark, lead) <= e.best - kRoundProgressYd);
    if (lastTry && !progress)
        return false;
    if (progress)
    {
        e.startMs = e.pausedMs.value_or(nowMs);
        e.best = arrived ? kRoundMaxYd + kRoundProgressYd : length;
        e.mark = lead;
        e.markSelf = self;
    }
    if (arrived)
        way.clear();
    if (!e.round || waiting)
        out.push_back(Ending{door.entry, waited, Why::Round});
    e.round = true;
    e.waiting = false;
    e.free = false;
    e.spot = door;
    memory.roundOn = true;
    memory.roundSpot = door;
    memory.round = std::move(way);
    memory.roundViaPath = route->viaPath;
    memory.roundForRefusedPath = strict;
    return true;
}

// An own step refused at this door in a fight: with a way round, send him (Memory::roundSend). False: the veto's own end.
template <class World>
bool VetoSendsRound(Memory& memory, std::string const& member, DoorWatch::NearDoor const& door, std::uint32_t waitMs,
    std::uint32_t nowMs, bool inFight, World& world, std::vector<Ending>& out)
{
    if (!inFight || Free(memory.state, member, door.entry) || !RoundToLead(door, world) ||
        !WalkRoundAt(memory, member, door, waitMs, nowMs, world, out))
        return false;
    memory.roundSend = true;
    return true;
}

// The door in his way: round it on the lead's track if that goes. Sent round and no way now: he stands (out of a fight as
// a wait) while the seconds since his last progress run, then the door is free for him. Follow: the caller's rule.
template <class World>
Action GoRound(Memory& memory, Gate const& gate, std::string const& member, DoorWatch::NearDoor const& door,
    bool inFight, std::uint32_t nowMs, World& world, std::vector<Ending>& out)
{
    if (Free(memory.state, member, door.entry))
        return Action::Follow;
    if ((memory.roundLaunch || memory.roundSend || memory.roundSplineId) && memory.roundSpot.entry != door.entry)
        return Action::Follow;
    bool const strict = memory.roundForRefusedPath && memory.roundSpot.entry == door.entry &&
        (RoundPending(memory) || memory.roundSplineId);
    if (WalkRoundAt(memory, member, door, gate.waitMs, nowMs, world, out, true, strict))
        return Action::WalkRound;
    auto const it = memory.state.entries.find(Key{member, door.entry});
    if (it == memory.state.entries.end())
        return Action::Follow;
    Entry& e = it->second;
    Asked(e, nowMs); // an old round nobody asked about is over
    if (!e.round)
        return Action::Follow;
    std::uint32_t const waited = WaitedMs(e, nowMs);
    memory.roundSpot = door;
    memory.roundOn = e.pausedMs || waited < gate.waitMs;
    if (memory.roundOn)
    {
        if (!inFight)
            MeetShut(memory.state, gate, member, door, nowMs);
        return Action::Wait;
    }
    e.round = false;
    e.waiting = false;
    e.free = true;
    e.fightPauseSinceMs.reset();
    e.askMs = nowMs;
    out.push_back(Ending{door.entry, waited, Why::TimeUp});
    return Action::Follow;
}

// Recheck the route to the last formation destination or to the moving follow target.
template <class World>
bool JudgeWay(Memory& memory, Gate const& gate, std::string const& member, std::uint32_t nowMs, World& world,
    std::vector<Ending>& out)
{
    std::uint32_t door = 0;
    DoorWatch::NearDoor spot;
    if (!Waiting(memory.state, member, &door, &spot) ||
        (memory.routeMs != 0 && ElapsedMs(memory.routeMs, nowMs) < kRouteEveryMs))
        return false;
    memory.routeMs = nowMs ? nowMs : 1;
    Entry& e = memory.state.entries[Key{member, door}];
    if (e.refusedReturn)
        return WalkRoundAt(memory, member, spot, gate.waitMs, nowMs, world, out, false, true);
    if (WalkRoundAt(memory, member, spot, gate.waitMs, nowMs, world, out, true))
        return true;
    std::vector<Point> const way = e.goal ? world.PathTo(*e.goal) : world.WayToLead();
    if (way.size() < 2 || FirstCrossing(world, way, {spot}, 100000.0f, nullptr) >= 0.0f)
        return false; // no way read: the wait stands, the seconds still bound it
    e.waiting = false;
    out.push_back(Ending{door, WaitedMs(e, nowMs), Why::Through});
    return false;
}

// Before a follow starts.
template <class World>
Action BeforeFollow(Memory& memory, Gate const& gate, std::string const& member, bool inFight, std::uint32_t nowMs,
    World& world, std::vector<Ending>& out, std::optional<Point> goal = std::nullopt)
{
    if (!Eligible(gate))
        return Action::Follow;
    if (Reconcile(memory, gate, member, inFight, nowMs, world, out))
        return Action::WalkRound;
    if ((RoundPending(memory) || memory.roundSplineId) && (memory.roundForRefusedPath || world.Shut(memory.roundSpot)) &&
        !Free(memory.state, member, memory.roundSpot.entry))
        return Action::WalkRound;
    std::uint32_t waitingDoor = 0;
    if (Waiting(memory.state, member, &waitingDoor))
    {
        Entry& wait = memory.state.entries.at(Key{member, waitingDoor});
        if (wait.goal)
            wait.goal = goal;
    }
    if (JudgeWay(memory, gate, member, nowMs, world, out))
        return Action::WalkRound;
    if (Waiting(memory.state, member))
        return Action::Wait;
    std::vector<DoorWatch::NearDoor> const doors = inFight && !memory.roundOn
        ? std::vector<DoorWatch::NearDoor>{} : DoorsWithin(memory, member, world, kNearCheckYd, nowMs);
    if (doors.empty())
    {
        memory.shortWalk = false;
        memory.roundOn = false;
        return Action::Follow;
    }
    if (memory.routeMs != 0 && ElapsedMs(memory.routeMs, nowMs) < kRouteEveryMs)
    {
        if (memory.roundOn && !world.Shut(memory.roundSpot))
            memory.roundOn = false; // that one opened meanwhile
        if (memory.roundOn)
            return GoRound(memory, gate, member, memory.roundSpot, inFight, nowMs, world, out);
        return memory.shortWalk ? Action::WalkShort : Action::Follow;
    }
    memory.routeMs = nowMs ? nowMs : 1;
    memory.shortWalk = false;
    memory.roundOn = false;
    std::vector<Point> const way = world.Way();
    DoorWatch::NearDoor const* door = nullptr;
    float const along = FirstCrossing(world, way, doors, 100000.0f, &door);
    if (along < 0.0f || along < kGoOnYd)
        return Action::Follow;
    Action const round = goal && !RoundStillNeeded(*door, world)
        ? Action::Follow : GoRound(memory, gate, member, *door, inFight, nowMs, world, out);
    if (round != Action::Follow || Free(memory.state, member, door->entry))
        return round;
    if (along <= kAheadYd)
    {
        if (!MeetShut(memory.state, gate, member, *door, nowMs).wait)
            return Action::Follow;
        memory.state.entries[Key{member, door->entry}].goal = goal;
        return Action::Wait;
    }
    memory.shortWalk = true;
    memory.stop = PointAlong(way, along - kStopShortYd);
    return Action::WalkShort;
}

// A running walk crosses a shut door `along` yd ahead (negative: none): a waiting member is held (another walk would take
// him through); one not waiting yet goes round on the lead's track, or begins to wait, unless less than kGoOnYd is left.
template <class World>
Action HoldAtCrossing(Memory& memory, Gate const& gate, std::string const& member, DoorWatch::NearDoor const* door,
    float along, bool inFight, std::uint32_t nowMs, World& world, std::vector<Ending>& out)
{
    if (along < 0.0f || !door)
        return Action::Follow;
    if (Waiting(memory.state, member))
        return Action::Wait;
    if (along < kGoOnYd)
        return Action::Follow;
    Action const round = GoRound(memory, gate, member, *door, inFight, nowMs, world, out);
    if (round != Action::Follow)
        return round;
    return MeetShut(memory.state, gate, member, *door, nowMs).wait ? Action::Wait : Action::Follow;
}

template <class World>
bool RunningRoundUnsafe(Memory const& memory, World& world)
{
    std::vector<Point> const way = world.Running();
    if (way.size() < 2)
        return true;
    std::size_t const safe = world.SafePoints(way);
    return safe < 2 || (safe < way.size() && Yd(way[safe - 1], memory.roundEnd) > kRoundStartYd);
}

// The net over a running walk (a follow, a station walk): a shut door within kCloseYd ahead on every update (a door may
// shut under a walk that began while it was open), and every kSampleMs the clocks and a shut door within 8 yd. No path
// query but the once-a-second judgement of a started wait. Wait: stop the walk and stand;
// WalkRound: walk Memory::round instead; StopRound: stop an unsafe round and retry; Follow: leave him as he is.
template <class World>
Action Net(Memory& memory, Gate const& gate, std::string const& member, bool inFight, std::uint32_t nowMs,
    World& world, std::vector<Ending>& out)
{
    if (!Eligible(gate))
        return Action::Follow;
    bool const sample = memory.netMs == 0 || ElapsedMs(memory.netMs, nowMs) >= kSampleMs;
    if (sample)
    {
        memory.netMs = nowMs ? nowMs : 1;
        if (Reconcile(memory, gate, member, inFight, nowMs, world, out))
            return Action::WalkRound;
    }
    if (!inFight || (memory.roundOn && !memory.roundLaunch))
    {
        std::vector<DoorWatch::NearDoor> const close = DoorsWithin(memory, member, world, kReachYd, nowMs, true);
        if (!close.empty())
        {
            DoorWatch::NearDoor const* door = nullptr;
            float const along = FirstCrossing(world, world.Running(), close, kCloseYd, &door);
            Action const held = HoldAtCrossing(memory, gate, member, door, along, inFight, nowMs, world, out);
            if (held != Action::Follow)
                return held;
        }
    }
    if (!sample)
        return Action::Follow;
    if (memory.roundSplineId && (memory.roundForRefusedPath || world.Shut(memory.roundSpot)) &&
        !Free(memory.state, member, memory.roundSpot.entry) &&
        (memory.routeMs == 0 || ElapsedMs(memory.routeMs, nowMs) >= kRouteEveryMs))
    {
        memory.routeMs = nowMs ? nowMs : 1;
        if (RunningRoundUnsafe(memory, world))
            return Action::StopRound;
        Action const round = GoRound(memory, gate, member, memory.roundSpot, inFight, nowMs, world, out);
        return round == Action::Wait ? Action::StopRound : round;
    }
    if (JudgeWay(memory, gate, member, nowMs, world, out))
        return Action::WalkRound;
    std::uint32_t waitDoor = 0;
    DoorWatch::NearDoor spot;
    bool const waiting = Waiting(memory.state, member, &waitDoor, &spot);
    if (inFight && (!memory.roundOn || memory.roundLaunch))
        return Action::Follow;
    std::vector<Point> const running = world.Running();
    if (running.size() < 2)
        return Action::Follow;
    std::vector<DoorWatch::NearDoor> const doors =
        waiting ? std::vector<DoorWatch::NearDoor>{spot}
                : DoorsWithin(memory, member, world, kReachYd, nowMs, true);
    if (doors.empty())
        return Action::Follow;
    DoorWatch::NearDoor const* door = nullptr;
    float const along = FirstCrossing(world, running, doors, kAheadYd, &door);
    return HoldAtCrossing(memory, gate, member, door, along, inFight, nowMs, world, out);
}

// TortoiseBots.Run.OwnStepsShutDoors: the run's own walk back (the fight tether, the stand-pull leash) does not cross a
// shut door while the member's wait for that door runs: the one wait, same clock and same end. It is not a follow's wait:
// it holds no follow and writes no event, and a fight does not end it. `to` is where the walk ends; `underWay`: the walk
// runs already and World::Running() is read, else World::Way() is asked (only with a shut door near). True: no walk.
// With a way round on the lead's track no walk either, and Memory::roundSend asks the host to send it when he can walk.
template <class World>
bool HoldsWalkBack(Memory& memory, Gate const& gate, std::string const& member, Point const& to, bool underWay,
    std::uint32_t nowMs, World& world, std::vector<Ending>* out = nullptr)
{
    if (!Eligible(gate))
        return false;
    std::vector<DoorWatch::NearDoor> const doors = DoorsWithin(memory, member, world, kNearCheckYd, nowMs);
    DoorWatch::NearDoor const* door = nullptr;
    float const along = doors.empty() ? -1.0f
        : FirstCrossing(world, underWay ? world.Running() : world.Way(), doors, 100000.0f, &door);
    if (door && along >= kGoOnYd) // less to go: he is in the doorway
    {
        std::vector<Ending> ended;
        if (WalkRoundAt(memory, member, *door, gate.waitMs, nowMs, world, ended))
        {
            memory.roundSend = true;
            if (out)
                out->insert(out->end(), ended.begin(), ended.end());
            return true;
        }
        Key const key{member, door->entry};
        auto it = memory.state.entries.find(key);
        if (it == memory.state.entries.end())
        {
            Entry e;
            e.startMs = nowMs;
            e.askMs = nowMs;
            it = memory.state.entries.emplace(key, e).first;
        }
        it->second.spot = *door;
        Asked(it->second, nowMs);
        if (it->second.pausedMs || WaitedMs(it->second, nowMs) < gate.waitMs)
            return true;
        it->second.round = false;
        it->second.free = true;
        it->second.waiting = false;
        it->second.fightPauseSinceMs.reset();
    }
    memory.walkBack = true;
    memory.walkBackTo = to;
    return false;
}

// Death or the run's end: every active wait ends with `why`, and this bot's memory goes.
inline void EndAll(Memory& memory, std::string const& member, Why why, std::uint32_t nowMs, std::vector<Ending>& out)
{
    for (auto const& entry : memory.state.entries)
        if (entry.first.member == member && entry.second.waiting)
            out.push_back(Ending{entry.first.door, WaitedMs(entry.second, nowMs), why});
    memory = Memory{};
}

// TortoiseBots.Run.OwnStepsShutDoors: the veto of an own step has the wait's end. One clock per member and door: the
// follow wait's, or started here by the first refusal (the lead bot and a fight have no wait). With the wait's key 0 the
// refusal ends too, after kVetoWaitMs.
inline constexpr std::uint32_t kVetoWaitMs = 30000;
inline constexpr std::size_t kMaxVetoClocks = 64;

inline std::uint32_t VetoWaitMs(int sec)
{
    return sec > 0 ? std::uint32_t(sec) * 1000u : kVetoWaitMs;
}

// True while the wait clock is active. When it runs out, record the refusal once.
template <class LastTry>
bool VetoHolds(Memory& memory, std::string const& member, DoorWatch::NearDoor const& door, std::uint32_t waitMs,
    std::uint32_t nowMs, std::vector<Ending>& out, float fromDoorYd, LastTry lastTry, bool reportExpiry = true)
{
    Key const key{member, door.entry};
    auto it = memory.state.entries.find(key);
    if (it == memory.state.entries.end())
    {
        if (memory.state.entries.size() >= kMaxVetoClocks)
        {
            auto oldest = memory.state.entries.end();
            for (auto entry = memory.state.entries.begin(); entry != memory.state.entries.end(); ++entry)
                if (!entry->second.waiting && !entry->second.round && (oldest == memory.state.entries.end() ||
                    ElapsedMs(entry->second.askMs, nowMs) > ElapsedMs(oldest->second.askMs, nowMs)))
                    oldest = entry;
            if (oldest == memory.state.entries.end())
                return false;
            memory.state.entries.erase(oldest);
        }
        Entry e;
        e.startMs = nowMs;
        e.askMs = nowMs;
        it = memory.state.entries.emplace(key, e).first;
    }
    Entry& e = it->second;
    e.spot = door;
    Asked(e, nowMs, fromDoorYd);
    if (e.free)
        return false;
    std::uint32_t const waited = WaitedMs(e, nowMs);
    if (e.pausedMs || waited < waitMs || lastTry())
        return true;
    e.free = true;
    e.waiting = false;
    e.round = false;
    e.fightPauseSinceMs.reset();
    if (reportExpiry)
        out.push_back(Ending{door.entry, waited, Why::RefusedTimeUp});
    return false;
}

inline bool VetoHolds(Memory& memory, std::string const& member, DoorWatch::NearDoor const& door, std::uint32_t waitMs,
    std::uint32_t nowMs, std::vector<Ending>& out, float fromDoorYd = 0.0f, bool reportExpiry = true)
{
    return VetoHolds(memory, member, door, waitMs, nowMs, out, fromDoorYd, [] { return false; }, reportExpiry);
}

// The net for a member no follow wait can hold (dead, no bot-led run, the lead bot): every wait ends and the memory goes.
// `keepClocks`: a living bot in a run with the own-step veto keeps its clocks, including the lead bot.
// A door seen open is forgotten.
template <class World>
void StandDown(Memory& memory, std::string const& member, bool alive, bool keepClocks, std::uint32_t nowMs,
    World& world, std::vector<Ending>& out, Why why = Why::RunEnded)
{
    ForgetRound(memory, member, nowMs, 0);
    if (!alive || !keepClocks)
    {
        EndAll(memory, member, alive ? why : Why::Dead, nowMs, out);
        return;
    }
    for (auto it = memory.state.entries.begin(); it != memory.state.entries.end();)
    {
        if (it->first.member != member)
        {
            ++it;
            continue;
        }
        Entry const& entry = it->second;
        if (!entry.free && !entry.waiting && !entry.pausedMs && !entry.fightPauseSinceMs &&
            ElapsedMs(entry.askMs, nowMs) > kAskLapseMs)
        {
            it = memory.state.entries.erase(it);
            continue;
        }
        bool const open = !world.Shut(it->second.spot);
        if (it->second.waiting)
            out.push_back(Ending{it->first.door, WaitedMs(it->second, nowMs), open ? Why::Open : Why::RunEnded});
        PauseClock(it->second, nowMs, false);
        it->second.waiting = false;
        if (open)
            it = memory.state.entries.erase(it);
        else
            ++it;
    }
}
}
}
