#pragma once
// runtime/RunDoorWatchPolicy.h
//
// A crossing uses consecutive samples of one bot against one shut door's collision model.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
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
// Distance limit at the usual sample interval. Longer intervals allow for more movement.
inline constexpr float kMaxMoveYd = 12.0f;
inline constexpr float kLowHeightYd = 0.5f;
inline constexpr float kHighHeightYd = 1.5f;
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

inline float Distance3d(float ax, float ay, float az, float bx, float by, float bz)
{
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// Both heights hit the SAME shut door's own collision model: the segment crossed that door.
inline bool DoorCrossed(bool lowHit, bool highHit)
{
    return lowHit && highHit;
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

// A door's collision model box in the door's own frame, in yards, as the host read it.
struct DoorBox
{
    bool known = false;
    float x = 0.0f, y = 0.0f, z = 0.0f; // the door's position
    float toLocal[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f}; // world offset to door frame, by rows
    float low[3] = {0.0f, 0.0f, 0.0f};
    float high[3] = {0.0f, 0.0f, 0.0f};
};

inline void ToDoorLocal(DoorBox const& box, float x, float y, float z, float (&out)[3])
{
    float const dx = x - box.x, dy = y - box.y, dz = z - box.z;
    for (int row = 0; row < 3; ++row)
        out[row] = box.toLocal[row * 3] * dx + box.toLocal[row * 3 + 1] * dy + box.toLocal[row * 3 + 2] * dz;
}

inline int ThinAxis(DoorBox const& box)
{
    int thin = 0;
    for (int axis = 1; axis < 3; ++axis)
        if (box.high[axis] - box.low[axis] < box.high[thin] - box.low[thin])
            thin = axis;
    return thin;
}

inline bool SameBox(DoorBox const& a, DoorBox const& b)
{
    return a.known && b.known && a.x == b.x && a.y == b.y && a.z == b.z &&
        std::equal(a.toLocal, a.toLocal + 9, b.toLocal) && std::equal(a.low, a.low + 3, b.low) &&
        std::equal(a.high, a.high + 3, b.high);
}

struct DoorSeen
{
    std::uint64_t guidHi = 0, guidLo = 0;
    std::uint32_t map = 0, instance = 0;
    std::uint32_t sinceMs = 0;
    std::set<MemberId> members;
};

// A shut DOOR with a collision model near the run (the door watch caches these once a second).
struct NearDoor
{
    std::uint32_t entry = 0;
    std::uint64_t guidHi = 0, guidLo = 0;
    std::uint32_t map = 0, instance = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    DoorBox box;
};

struct DoorKey
{
    std::uint64_t hi = 0, lo = 0;
    std::uint32_t map = 0, instance = 0;
    bool operator<(DoorKey const& other) const
    {
        return std::tie(map, instance, hi, lo) < std::tie(other.map, other.instance, other.hi, other.lo);
    }
};

struct Passage
{
    int entrySide = 0;
    std::optional<float> hitDistance;
};

struct Transit
{
    Passage low, high;
    bool Active() const { return low.entrySide || high.entrySide; }
};

struct Track
{
    Spot previous;
    std::uint32_t lastSampleMs = 0;
    std::map<DoorKey, Transit> transits;
};

struct State
{
    std::map<MemberId, Track> last;
    std::map<std::uint32_t, DoorSeen> doors;
    std::map<DoorKey, DoorBox> shutBoxes;
    std::vector<NearDoor> nearDoors;
    std::uint32_t nearDoorsMs = 0;
    std::vector<NearDoor> nearGates;
};

inline Spot TakeSample(Track& track, Spot const& now, std::uint32_t nowMs)
{
    Spot previous = track.previous;
    bool const clockReset = nowMs < track.lastSampleMs;
    std::uint32_t const elapsed = nowMs - track.lastSampleMs;
    track.previous = now;
    track.lastSampleMs = nowMs;
    float const limit = std::min(kNearYd, kMaxMoveYd * std::max(elapsed, kSampleMs) / kSampleMs);
    if (!previous.valid || !now.valid || clockReset || elapsed >= kStaleMs || previous.map != now.map ||
        previous.instance != now.instance ||
        Distance3d(previous.x, previous.y, previous.z, now.x, now.y, now.z) >= limit)
    {
        track.transits.clear();
        previous.valid = false;
    }
    return previous;
}

inline int SideOfLeaf(float coordinate, float low, float high)
{
    return coordinate < low ? -1 : coordinate > high ? 1 : 0;
}

inline bool InsideLeafWidth(DoorBox const& box, int thin, float const (&a)[3], float const (&b)[3], float t)
{
    for (int axis = 0; axis < 3; ++axis)
    {
        if (axis == thin)
            continue;
        float const at = a[axis] + (b[axis] - a[axis]) * t;
        if (at <= box.low[axis] || at >= box.high[axis])
            return false;
    }
    return true;
}

template <class HitModel>
inline std::optional<float> CrossedShutDoor(DoorBox const& box, Spot const& from, Spot const& to,
    float height, Passage& passage, HitModel const& hitModel)
{
    float a[3], b[3];
    ToDoorLocal(box, from.x, from.y, from.z + height, a);
    ToDoorLocal(box, to.x, to.y, to.z + height, b);
    int const thin = ThinAxis(box);
    float const low = box.low[thin], high = box.high[thin];
    int const before = SideOfLeaf(a[thin], low, high), after = SideOfLeaf(b[thin], low, high);
    if (before)
        passage = Passage{before, std::nullopt};
    if (!passage.entrySide || (before && before == after))
    {
        passage = {};
        return std::nullopt;
    }

    float const delta = b[thin] - a[thin];
    float const enter = before ? ((before < 0 ? low : high) - a[thin]) / delta : 0.0f;
    float const leave = after ? ((after < 0 ? low : high) - a[thin]) / delta : 1.0f;
    // A bot can enter from a face and walk out past the edge before returning on the other side.
    if (!InsideLeafWidth(box, thin, a, b, enter) || !InsideLeafWidth(box, thin, a, b, leave))
    {
        passage = {};
        return std::nullopt;
    }
    if (!passage.hitDistance && hitModel(from, to, height))
        passage.hitDistance = PointSegmentDistance(box.x, box.y, box.z, from.x, from.y, from.z, to.x, to.y, to.z);

    if (!after)
        return std::nullopt;
    std::optional<float> const crossing = after != passage.entrySide ? passage.hitDistance : std::nullopt;
    passage = {};
    return crossing;
}

// True when this member's crossing of `door` is due a report: once for each member in the door's window. The window starts
// at the first report and starts over after kForgetMs; a different spawn of the same entry starts a fresh window too.
inline bool ReportDue(State& st, std::uint32_t door, std::uint64_t guidHi, std::uint64_t guidLo,
    std::uint32_t map, std::uint32_t instance, MemberId member, std::uint32_t nowMs)
{
    auto it = st.doors.find(door);
    if (it == st.doors.end() || nowMs < it->second.sinceMs || nowMs - it->second.sinceMs >= kForgetMs ||
        it->second.guidHi != guidHi || it->second.guidLo != guidLo ||
        it->second.map != map || it->second.instance != instance)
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
