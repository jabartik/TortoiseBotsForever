#pragma once
// runtime/FollowShutDoorWaitPolicy.h
//
// The pure rules of TortoiseBots.Run.FollowShutDoorWaitSec (default 0 = off = the base): in a bot-led five-man
// dungeon run a member (never the lead bot) whose follow walks toward a shut DOOR stops in front of it and waits,
// at most N seconds for that member and door entry since it was first met shut; afterwards that door is free for
// him until it has been seen open again. The clock is per member and door entry: a door that never opens costs one
// wait and strands nobody. One run event (`door-wait`) is written per wait at its end with the member, door,
// seconds waited and why it ended (open / time is up / dead / run ended).
//
// The geometry and host reads live in ai/playerbot/FollowShutDoorGlue.h (ReachTargetActions.cpp); this header is
// plain data and arithmetic only (no core types). tools/test_follow_shut_door_wait_policy.cpp runs the table test.
#include "RunDoorWatchPolicy.h"

#include <cstddef>
#include <cstdint>
#include <map>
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
// The next stretch of the running way that is tested on a spline.
inline constexpr float kAheadYd = 8.0f;
// The shipped default of TortoiseBots.Run.FollowShutDoorWaitSec: off, exactly the base.
inline constexpr std::int32_t kDefaultWaitSec = 0;

// Why a wait ended, for the one `door-wait` event.
enum class Why : std::uint8_t
{
    None,
    Open,
    TimeUp,
    Dead,
    RunEnded,
};

inline char const* WhyText(Why why)
{
    switch (why)
    {
        case Why::Open: return "open";
        case Why::TimeUp: return "time is up";
        case Why::Dead: return "dead";
        case Why::RunEnded: return "run ended";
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
    bool free = false;         // waited the full time: the door is free for this member until seen open again
    DoorWatch::NearDoor spot;  // the door's cached object, to see it open again or resolve it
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
    return nowMs >= sinceMs ? nowMs - sinceMs : 0;
}

// One entry's clock: while still under the key's seconds the wait goes on; at the limit the door is free for this
// member until it has been seen open again.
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
    std::uint32_t const waited = ElapsedMs(e.startMs, nowMs);
    if (waited < gate.waitMs)
    {
        out.wait = true;
        return out;
    }
    e.waiting = false;
    e.free = true;
    out.free = true;
    out.ended = true;
    out.why = Why::TimeUp;
    out.waitedMs = waited;
    return out;
}

// The member's follow way crosses `spot.entry` (a shut DOOR from the cache) at nowMs:
//   - gate off: no wait, no free (the base)
//   - free for this member and door: walk on (free stays until the door is seen open)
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
        if (it->second.free)
        {
            out.free = true;
            return out;
        }
        out = Expire(state, gate, member, spot.entry, nowMs);
        return out;
    }
    Entry e;
    e.startMs = nowMs;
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
    out.waitedMs = ElapsedMs(e.startMs, nowMs);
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
            d.waitedMs = ElapsedMs(it->second.startMs, nowMs);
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
        d.waitedMs = ElapsedMs(entry.second.startMs, nowMs);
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

// Whether this member and door entry are free until the door is seen open again.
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

// The exact `door-wait` event text for one wait at its end.
inline std::string EventText(std::string const& member, std::uint32_t door, std::uint32_t waitedMs,
    Why why)
{
    return "door " + std::to_string(door) + " " + member + ": waited " + std::to_string(waitedMs / 1000) +
        " s (" + WhyText(why) + ")";
}

inline std::string EventText(std::string const& member, std::uint32_t door, std::uint32_t waitedMs,
    std::string const& why)
{
    return "door " + std::to_string(door) + " " + member + ": waited " + std::to_string(waitedMs / 1000) +
        " s (" + why + ")";
}

// The status line's wording for the waiting members at one door entry.
inline std::string StatusText(std::uint32_t count, std::uint32_t door)
{
    return std::to_string(count) + " waits at the shut gate " + std::to_string(door);
}
}
}
