#pragma once
// runtime/RunDoorWatchPolicy.h
//
// The rules of the door watch (TbRunDoorWatch): a bot-led dungeon run reports every shut door a member walked through,
// named in the plan or not. The host reads the world (each living bot's last and present position, the map's dynamic
// game-object tree at two heights, the nearest shut DOOR game object) and keeps the pure values here:
//   - moved enough: more than 0.3 yd and less than 12 yd, on the same map and instance; more is a teleport, not judged
//   - a small step keeps the last spot until the sum is over 0.3 yd; a teleport, a map change or 3 s without a sample clears it
//   - both heights hit the SAME door's own model = crossed; the door must have been shut at the previous sample too
//   - report once for each member and door until the door has been open or 60 s passed; the watch writes its own set
//   - a kept last spot is used only when it was taken after the door shut; else the spot is taken anew and nothing is reported
//   - every near shut DOOR with a collision model within 60 yd of a member is cached once a second for the own-step veto
// Plain data and arithmetic only (no core types); tools/test_run_door_watch_policy.cpp runs the table test.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace DoorWatch
{
// The host samples at most this often.
inline constexpr std::uint32_t kSampleMs = 250;
// Only game objects of type DOOR (0) count, for the reader and the veto; BUTTON (1) is out.
inline constexpr std::uint32_t kDoorType = 0;
inline bool DoorTypeCounts(std::uint32_t type)
{
    return type == kDoorType;
}
// A member must move more than this and less than kMaxMoveYd to be judged; more is a teleport.
inline constexpr float kMinMoveYd = 0.3f;
inline constexpr float kMaxMoveYd = 12.0f;
// The two ray heights above the feet the crossing is tested at (both blocked = crossed).
inline constexpr float kLowHeightYd = 0.5f;
inline constexpr float kHighHeightYd = 1.5f;
// The nearest shut DOOR game object within this distance of the walked segment.
inline constexpr float kDoorReachYd = 12.0f;
// The shut doors with a collision model a member's own-step veto reads (cached once a second per run).
inline constexpr float kNearYd = 60.0f;
// How long a door's report window lasts (each member reports once in it).
inline constexpr std::uint32_t kForgetMs = 60000;
// A gap this long between samples clears the member's last spot.
inline constexpr std::uint32_t kStaleMs = 3000;

struct MemberId
{
    std::uint64_t hi = 0, lo = 0;
    bool operator<(MemberId const& other) const { return hi != other.hi ? hi < other.hi : lo < other.lo; }
    bool operator==(MemberId const& other) const { return hi == other.hi && lo == other.lo; }
};

struct Spot
{
    std::uint32_t map = 0;
    std::uint32_t instance = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    bool valid = false;
};

enum class MoveKind : std::uint8_t
{
    Ignore,   // no valid last spot, or moved no more than kMinMoveYd
    Teleport, // another map or instance, or moved kMaxMoveYd or more (not judged)
    Judge
};

inline float Distance3d(float ax, float ay, float az, float bx, float by, float bz)
{
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

inline MoveKind ClassifyMove(Spot const& from, Spot const& to)
{
    if (!from.valid || !to.valid)
        return MoveKind::Ignore;
    if (from.map != to.map || from.instance != to.instance)
        return MoveKind::Teleport;
    float const moved = Distance3d(from.x, from.y, from.z, to.x, to.y, to.z);
    if (moved <= kMinMoveYd)
        return MoveKind::Ignore;
    if (moved >= kMaxMoveYd)
        return MoveKind::Teleport;
    return MoveKind::Judge;
}

// Both heights blocked by the map's dynamic game-object tree: the segment crossed.
inline bool Crossed(bool lowBlocked, bool highBlocked)
{
    return lowBlocked && highBlocked;
}

// Both heights hit the SAME shut door's own collision model: the segment crossed that door.
inline bool DoorCrossed(bool lowHit, bool highHit)
{
    return lowHit && highHit;
}

// A door counts for a crossing only when it was shut at the previous sample too: a door shutting between samples or a
// first sight of one says nothing about which moment the member passed.
inline bool SteadyShut(bool shutNow, bool shutPrevious)
{
    return shutNow && shutPrevious;
}

// The distance from a point to the walked segment (3D).
inline float PointSegmentDistance(float px, float py, float pz, float ax, float ay, float az, float bx, float by, float bz)
{
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    float const length2 = dx * dx + dy * dy + dz * dz;
    float t = 0.0f;
    if (length2 > 0.0f)
    {
        t = ((px - ax) * dx + (py - ay) * dy + (pz - az) * dz) / length2;
        if (t < 0.0f)
            t = 0.0f;
        else if (t > 1.0f)
            t = 1.0f;
    }
    return Distance3d(px, py, pz, ax + t * dx, ay + t * dy, az + t * dz);
}

inline std::string YdText(float yd)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(yd));
    return buf;
}

inline std::string EventText(std::uint32_t entry, std::string const& member, std::size_t stepNumber, float distanceYd)
{
    return "door " + std::to_string(entry) + " " + member + " step " + std::to_string(stepNumber) +
        ": seen (shut, " + YdText(distanceYd) + " yd)";
}

struct DoorSeen
{
    std::uint64_t guidHi = 0, guidLo = 0;
    std::uint32_t map = 0, instance = 0;
    std::uint32_t sinceMs = 0;
    std::set<MemberId> members;
};

// One member's position tracker: a small step keeps the old spot until the sum is over kMinMoveYd.
struct Track
{
    Spot last;
    std::uint32_t lastSampleMs = 0;
    std::uint32_t lastTakenMs = 0; // when `last` was first taken
    bool has = false;
};

// A shut DOOR with a collision model near the run (the door watch caches these once a second).
struct NearDoor
{
    std::uint32_t entry = 0;
    std::uint64_t guidHi = 0, guidLo = 0;
    std::uint32_t map = 0, instance = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

struct DoorKey
{
    std::uint64_t hi = 0, lo = 0;
    bool operator<(DoorKey const& other) const { return hi != other.hi ? hi < other.hi : lo < other.lo; }
    bool operator==(DoorKey const& other) const { return hi == other.hi && lo == other.lo; }
};

struct State
{
    std::map<MemberId, Track> last;            // each member's last judged spot and its last sample
    std::map<std::uint32_t, DoorSeen> doors;   // by door entry: its report window and the members reported in it
    std::map<DoorKey, std::uint32_t> shutSince; // each near door's shut-since time while shut at the previous sample
    std::vector<NearDoor> nearDoors;           // shut DOOR with a model within kNearYd of a member (once a second)
    std::uint32_t nearDoorsMs = 0;
    std::vector<NearDoor> nearGates;           // every DOOR with a model there, open or shut (FollowShutDoorWaitSec > 0)
};

inline bool TrackStale(std::uint32_t lastSampleMs, std::uint32_t nowMs)
{
    return nowMs < lastSampleMs || nowMs - lastSampleMs >= kStaleMs;
}

// A kept last spot is usable against a door only when it was taken after the door shut (it is younger than the door's
// shut-since time); a spot from before the shut could have crossed while the door was still open.
inline bool SpotTakenSinceShut(std::uint32_t spotTakenMs, std::uint32_t doorShutSinceMs)
{
    return spotTakenMs > doorShutSinceMs;
}

// One sample of a member's position. Judge with from/to set when the old spot and this one make a walk over kMinMoveYd;
// Ignore (from/to unset) on a small step, with the old spot kept; Teleport on another map, instance or a move of
// kMaxMoveYd or more; an invalid sample clears the track; a gap over kStaleMs clears the old spot and starts here.
inline MoveKind SampleStep(Track& track, Spot const& now, std::uint32_t nowMs, Spot& from, Spot& to)
{
    if (!now.valid)
    {
        track = Track{};
        return MoveKind::Ignore;
    }
    if (!track.has || TrackStale(track.lastSampleMs, nowMs))
    {
        track.last = now;
        track.lastSampleMs = nowMs;
        track.lastTakenMs = nowMs;
        track.has = true;
        return MoveKind::Ignore;
    }
    MoveKind const kind = ClassifyMove(track.last, now);
    track.lastSampleMs = nowMs;
    if (kind == MoveKind::Teleport)
    {
        track.last = now;
        track.lastTakenMs = nowMs;
        return kind;
    }
    if (kind == MoveKind::Ignore)
        return kind; // a small step does not advance the old spot
    from = track.last;
    to = now;
    track.last = now;
    track.lastTakenMs = nowMs;
    return kind;
}

// The watch notes a walked-through door in its own set only (ReopenCrossedDoors reads doorsWalkedThrough). True when
// the counter goes up: the door was in neither set.
inline bool WatchNoteDoor(std::set<std::uint32_t>& seenShut, std::set<std::uint32_t> const& walkedThrough,
    std::uint32_t object)
{
    bool const fresh = seenShut.insert(object).second;
    return fresh && walkedThrough.find(object) == walkedThrough.end();
}

enum class LetGoCount : std::uint8_t
{
    None,    // the door was already counted as walked through by DoorLetGoTick: no event, no count
    Count,   // first report of the door: the counter goes up
    NoCount, // the watch saw it first: the event is written, the counter does not go up again
};

// DoorLetGoTick's share of the one-run counter across both sets: walkedThrough takes the door (its own set), and the
// counter goes up only when the watch has not seen it either.
inline LetGoCount LetGoNoteDoor(std::set<std::uint32_t>& walkedThrough, std::set<std::uint32_t> const& seenShut,
    std::uint32_t object)
{
    if (!walkedThrough.insert(object).second)
        return LetGoCount::None;
    return seenShut.find(object) != seenShut.end() ? LetGoCount::NoCount : LetGoCount::Count;
}

// True when this member's crossing of `door` is due a report: once for each member in the door's window. The window starts
// at the first report and starts over after kForgetMs; a different spawn of the same entry starts a fresh window too.
inline bool ReportDue(State& st, std::uint32_t door, std::uint64_t guidHi, std::uint64_t guidLo,
    std::uint32_t map, std::uint32_t instance, MemberId member, std::uint32_t nowMs)
{
    auto it = st.doors.find(door);
    if (it == st.doors.end() || nowMs < it->second.sinceMs || nowMs - it->second.sinceMs >= kForgetMs ||
        it->second.guidHi != guidHi || it->second.guidLo != guidLo)
    {
        DoorSeen seen;
        seen.guidHi = guidHi;
        seen.guidLo = guidLo;
        seen.map = map;
        seen.instance = instance;
        seen.sinceMs = nowMs;
        it = st.doors.insert_or_assign(door, std::move(seen)).first;
    }
    return it->second.members.insert(member).second;
}

// The door has been open (or gone): its members may be reported again.
inline void ClearDoor(State& st, std::uint32_t door)
{
    st.doors.erase(door);
}
}
}
