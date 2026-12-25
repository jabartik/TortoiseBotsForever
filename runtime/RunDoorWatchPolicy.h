#pragma once
// runtime/RunDoorWatchPolicy.h
//
// The rules of the door watch (TbRunDoorWatch): a bot-led dungeon run reports every shut door a member walked through,
// named in the plan or not. The host reads the world (each living bot's last and present position, the map's dynamic
// game-object tree at two heights, the nearest shut DOOR game object) and keeps the pure values here:
//   - moved enough: more than 0.3 yd and less than 12 yd, on the same map and instance; more is a teleport, not judged
//   - both heights blocked = crossed
//   - report once for each member and door until the door has been open or 60 s passed
// Plain data and arithmetic only (no core types); tools/test_run_door_watch_policy.cpp runs the table test.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>

namespace TortoiseBots
{
namespace DoorWatch
{
// The host samples at most this often.
inline constexpr std::uint32_t kSampleMs = 250;
// A member must move more than this and less than kMaxMoveYd to be judged; more is a teleport.
inline constexpr float kMinMoveYd = 0.3f;
inline constexpr float kMaxMoveYd = 12.0f;
// The two ray heights above the feet the crossing is tested at (both blocked = crossed).
inline constexpr float kLowHeightYd = 0.5f;
inline constexpr float kHighHeightYd = 1.5f;
// The nearest shut DOOR game object within this distance of the walked segment.
inline constexpr float kDoorReachYd = 12.0f;
// How long a door's report window lasts (each member reports once in it).
inline constexpr std::uint32_t kForgetMs = 60000;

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

struct State
{
    std::map<MemberId, Spot> last;           // the last sampled spot of each member
    std::map<std::uint32_t, DoorSeen> doors; // by door entry: its report window and the members reported in it
};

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
