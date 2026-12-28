#pragma once
// runtime/RunDoorWatchPolicy.h
//
// The rules of the door watch (TbRunDoorWatch): a bot-led dungeon run reports every shut door a member walked through,
// named in the plan or not. The host reads the world (each living bot's last and present position, the map's dynamic
// game-object tree at two heights, the nearest shut DOOR game object) and keeps the pure values here:
//   - moved enough: more than 0.3 yd and less than 12 yd, on the same map and instance; more is a teleport, not judged
//   - a small step keeps the last spot until the sum is over 0.3 yd; a teleport, a map change or 3 s without a sample clears it
//   - a door leaf is crossed when the member changes the side of the door's own plane, within the door's width and height,
//     judged from the raw previous sample; standing before the plane, at any distance, is not crossed
//   - an object thicker than 4 yd on its thin side, one with no clear thin side, a tilted or lying one and one with no model
//     box keep the two rays: both heights hit the SAME door's own model = crossed
//   - either way the door must have been shut at the previous sample too
//   - report once for each member and door until the door has been open or 60 s passed; the watch writes its own set
//   - for the two rays a kept last spot is used only when it was taken after the door shut; else nothing is reported
//   - every near shut DOOR with a collision model within 60 yd of a member is cached once a second for the own-step veto
// Plain data and arithmetic only (no core types); tools/test_run_door_watch_policy.cpp runs the table test.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>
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

// The plane test judges a door leaf only. Thicker than this on its thin side it is a solid object and keeps the two rays.
inline constexpr float kPlaneMaxThickYd = 4.0f;
// A leaf is at least this many times as wide as it is thick; a squarer box has no clear side to judge.
inline constexpr float kPlaneMinWidePerThick = 2.0f;
// How upright the model must stand: its up axis against the world's (cos of 10 degrees).
inline constexpr float kPlaneMinUpright = 0.985f;
// How far beside the box's width, and above or below its height, a crossing of the plane still counts.
inline constexpr float kPlaneSideYd = 0.5f;
inline constexpr float kPlaneHeightYd = 2.0f;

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

// The thinner of the box's local X (0) and Y (1): the direction a member passes the leaf.
inline int ThinAxis(DoorBox const& box)
{
    return box.high[0] - box.low[0] <= box.high[1] - box.low[1] ? 0 : 1;
}

inline float DoorPlane(DoorBox const& box, int thin)
{
    return box.low[thin] <= 0.0f && box.high[thin] >= 0.0f ? 0.0f : (box.low[thin] + box.high[thin]) * 0.5f;
}

inline float DoorPlaneOffset(DoorBox const& box, float x, float y, float z)
{
    float local[3];
    ToDoorLocal(box, x, y, z, local);
    int const thin = ThinAxis(box);
    return local[thin] - DoorPlane(box, thin);
}

// True when the door's plane may be judged; false keeps the two rays, never "no report".
inline bool PlaneUsable(DoorBox const& box)
{
    if (!box.known)
        return false;
    int const thin = ThinAxis(box), wide = 1 - thin;
    float const thick = box.high[thin] - box.low[thin];
    float const width = box.high[wide] - box.low[wide];
    float const height = box.high[2] - box.low[2];
    return thick > 0.0f && thick <= kPlaneMaxThickYd && width >= kPlaneMinWidePerThick * thick && height >= thick &&
        box.toLocal[8] >= kPlaneMinUpright;
}

inline bool InDoorLeaf(DoorBox const& box, Spot const& at)
{
    float local[3];
    ToDoorLocal(box, at.x, at.y, at.z, local);
    for (int axis = 0; axis < 2; ++axis)
        if (local[axis] < box.low[axis] - 0.5f || local[axis] > box.high[axis] + 0.5f)
            return false;
    return local[2] + kHighHeightYd >= box.low[2] && local[2] <= box.high[2];
}

inline bool PlainTimedDoor(bool door, bool locked, bool scripted, bool selectable, bool timed)
{
    return door && !locked && !scripted && selectable && timed;
}

inline float GatePlaneDistance(DoorBox const& box, Spot const& at)
{
    float local[3];
    ToDoorLocal(box, at.x, at.y, at.z, local);
    int const thin = ThinAxis(box), wide = 1 - thin;
    return std::hypot(local[thin] - DoorPlane(box, thin),
        local[wide] - std::clamp(local[wide], box.low[wide], box.high[wide]),
        local[2] - std::clamp(local[2], box.low[2] - kPlaneHeightYd, box.high[2]));
}

inline constexpr float kGateFightLeadYd = 10.0f;
inline constexpr float kGateFightFoeYd = 15.0f;
inline constexpr std::uint32_t kGateFightMs = 1500;

struct GateFight
{
    bool shut, partyOneSide;
    int foesBehind, foesHere;
    float leadGateYd;
};

inline bool FightBehindGate(GateFight const& f)
{
    return f.shut && f.partyOneSide && f.foesBehind > 0 && f.foesHere == 0 && f.leadGateYd <= kGateFightLeadYd;
}

inline Spot GatePoint(DoorBox const& box, Spot const& at, float offset, float lane)
{
    int const thin = ThinAxis(box), wide = 1 - thin;
    float const along = (box.low[wide] + box.high[wide]) * 0.5f + lane;
    float const normal = DoorPlane(box, thin) + offset;
    Spot point = at;
    point.x = box.x + box.toLocal[thin * 3] * normal + box.toLocal[wide * 3] * along;
    point.y = box.y + box.toLocal[thin * 3 + 1] * normal + box.toLocal[wide * 3 + 1] * along;
    // Keep the normal offset when the model is slightly tilted and the bot stands above its origin.
    float local[3];
    ToDoorLocal(box, point.x, point.y, point.z, local);
    float const correction = (normal - local[thin]) /
        (box.toLocal[thin * 3] * box.toLocal[thin * 3] + box.toLocal[thin * 3 + 1] * box.toLocal[thin * 3 + 1]);
    point.x += box.toLocal[thin * 3] * correction;
    point.y += box.toLocal[thin * 3 + 1] * correction;
    return point;
}

// This far off the leaf's face the open stand stands.
inline constexpr float kDoorOpenGapYd = 0.5f;

// A box that can place an open stand: a standing leaf with a clear thin side. Unlike PlaneUsable it has no
// thickness limit, since the open walk needs only the face and the bot's side, never the crossing plane test.
inline bool OpenStandBoxUsable(DoorBox const& box)
{
    if (!box.known)
        return false;
    int const thin = ThinAxis(box), wide = 1 - thin;
    float const thick = box.high[thin] - box.low[thin];
    float const width = box.high[wide] - box.low[wide];
    float const height = box.high[2] - box.low[2];
    return thick > 0.0f && width >= kPlaneMinWidePerThick * thick && height >= thick &&
        box.toLocal[8] >= kPlaneMinUpright;
}

// Where a bot stands to open a door: before the near face of the leaf, on the side it is on, this far off the leaf's
// face and never nearer the door's position than `minYd`. With `maxYd` above 0 the stand is never farther from the
// door's position than `maxYd`: when the stand before the leaf on the bot's side cannot be kept there, there is no
// stand (false), never one inside or across the leaf.
inline bool DoorOpenStand(DoorBox const& box, Spot const& bot, float minYd, Spot& stand, float maxYd = 0.0f)
{
    if (!OpenStandBoxUsable(box))
        return false;
    int const thin = ThinAxis(box);
    float const side = DoorPlaneOffset(box, bot.x, bot.y, bot.z);
    if (side == 0.0f)
        return false;
    float along = side < 0.0f ? box.low[thin] - kDoorOpenGapYd : box.high[thin] + kDoorOpenGapYd;
    if (std::fabs(along) < minYd)
        along = side < 0.0f ? -minYd : minYd;
    if (maxYd > 0.0f)
    {
        along = along < 0.0f ? std::max(along, -maxYd) : std::min(along, maxYd);
        if (side < 0.0f ? along > box.low[thin] - kDoorOpenGapYd : along < box.high[thin] + kDoorOpenGapYd)
            return false;
    }
    stand = bot;
    stand.x = box.x + box.toLocal[thin * 3] * along;
    stand.y = box.y + box.toLocal[thin * 3 + 1] * along;
    stand.z = box.z + box.toLocal[thin * 3 + 2] * along;
    return true;
}

// Where the leader's refused walk may end, on its own piece `from`-`to`, at least 5 yd from the leaf. A range over 10 yd
// is measured to the door's position. A shorter one (a door that shut again) is counted along the walk (DoorAheadYd),
// so the point is the one 5.5 yd off the leaf, anywhere across the door's width.
inline bool LeadDoorApproachPoint(DoorBox const& box, Spot const& start, Spot const& from, Spot const& to,
    float openingYd, Spot& point)
{
    if (!PlaneUsable(box) || openingYd <= 7.0f)
        return false;
    bool const alongWalk = openingYd <= 10.0f;
    int const thin = ThinAxis(box), wide = 1 - thin;
    bool const below = DoorPlaneOffset(box, start.x, start.y, start.z) < 0.0f;
    float const dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
    float local[3];
    float t = -1.0f;
    if (alongWalk)
    {
        float end[3];
        ToDoorLocal(box, from.x, from.y, from.z, local);
        ToDoorLocal(box, to.x, to.y, to.z, end);
        float const goal = below ? box.low[thin] - 5.5f : box.high[thin] + 5.5f;
        if (end[thin] != local[thin])
            t = (goal - local[thin]) / (end[thin] - local[thin]);
    }
    else
    {
        // Leave room for the run tick to see the lead in range before the shortened walk ends.
        float const range = openingYd - 7.0f;
        float const x = from.x - box.x, y = from.y - box.y, z = from.z - box.z;
        float const a = dx * dx + dy * dy + dz * dz;
        float const b = x * dx + y * dy + z * dz;
        float const c = x * x + y * y + z * z - range * range;
        float const disc = b * b - a * c;
        if (a <= 0.0f || disc < 0.0f)
            return false;
        t = c <= 0.0f ? 0.0f : (-b - std::sqrt(disc)) / a;
    }
    if (t < 0.0f || t > 1.0f)
        return false;
    point = from;
    point.x += t * dx;
    point.y += t * dy;
    point.z += t * dz;
    ToDoorLocal(box, point.x, point.y, point.z, local);
    if (alongWalk)
    {
        float const flat = std::hypot(dx, dy);
        if (local[wide] < box.low[wide] || local[wide] > box.high[wide] || flat < 0.1f ||
            ((box.x - point.x) * dx + (box.y - point.y) * dy) / flat > openingYd - 1.0f)
            return false;
    }
    return below ? local[thin] <= box.low[thin] - 5.0f : local[thin] >= box.high[thin] + 5.0f;
}

// True when the step changes the side of the door's plane and meets it inside the door's width and height. The plane
// goes through the door's position when that lies inside the box on the thin axis, else through the box's middle. No
// tolerance at the plane: 0.1 yd before it is not crossed, 0.1 yd beyond it is.
inline bool PlaneCrossed(DoorBox const& box, Spot const& from, Spot const& to, int& sideBeforeContact)
{
    float a[3], b[3];
    ToDoorLocal(box, from.x, from.y, from.z, a);
    ToDoorLocal(box, to.x, to.y, to.z, b);
    int const thin = ThinAxis(box), wide = 1 - thin;
    float const plane = DoorPlane(box, thin);
    float const before = a[thin] - plane, after = b[thin] - plane;
    auto const withinLeaf = [&](float side, float height)
    {
        return side >= box.low[wide] - kPlaneSideYd && side <= box.high[wide] + kPlaneSideYd &&
            height >= box.low[2] - kPlaneHeightYd && height <= box.high[2] + kPlaneHeightYd;
    };
    if (after == 0.0f)
    {
        if (!withinLeaf(b[wide], b[2]))
            sideBeforeContact = 0;
        else if (before != 0.0f)
            sideBeforeContact = before > 0.0f ? 1 : -1;
        return false;
    }
    int const entrySide = sideBeforeContact;
    sideBeforeContact = 0;
    if (before == 0.0f)
        return entrySide * after < 0.0f && withinLeaf(a[wide], a[2]);
    if ((before > 0.0f) == (after > 0.0f))
        return false;
    float const t = before / (before - after);
    return withinLeaf(a[wide] + (b[wide] - a[wide]) * t, a[2] + (b[2] - a[2]) * t);
}

inline bool PlaneCrossed(DoorBox const& box, Spot const& from, Spot const& to)
{
    int sideBeforeContact = 0;
    return PlaneCrossed(box, from, to, sideBeforeContact);
}

struct DoorSeen
{
    std::uint64_t guidHi = 0, guidLo = 0;
    std::uint32_t map = 0, instance = 0;
    std::uint32_t sinceMs = 0;
    std::set<MemberId> members;
};

struct DoorKey
{
    std::uint64_t hi = 0, lo = 0;
    bool operator<(DoorKey const& other) const { return hi != other.hi ? hi < other.hi : lo < other.lo; }
    bool operator==(DoorKey const& other) const { return hi == other.hi && lo == other.lo; }
};

// One member's position tracker: a small step keeps the old spot until the sum is over kMinMoveYd.
struct Track
{
    Spot last;
    Spot previous; // the raw previous sample, however small the step since
    std::uint32_t lastSampleMs = 0;
    std::uint32_t lastTakenMs = 0; // when `last` was first taken
    bool has = false;
    std::map<DoorKey, int> planeTouches;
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
        track.previous = now;
        track.lastSampleMs = nowMs;
        track.lastTakenMs = nowMs;
        track.has = true;
        return MoveKind::Ignore;
    }
    MoveKind const kind = ClassifyMove(track.last, now);
    track.previous = now;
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

// The two steps one sample of a member gives. `raw` is from the previous sample, for a door's plane: a member standing
// in the gate when it shuts keeps no old spot there. `walked` is from the last judged spot, for the two rays.
struct Steps
{
    bool raw = false;
    bool walked = false;
    Spot previous, kept, now;
    std::uint32_t keptTakenMs = 0; // when the spot before this sample was first taken
};

// No raw step over a gap of kStaleMs, another map or instance, or kMaxMoveYd or more: that was not on foot.
inline Steps TakeSample(Track& track, Spot const& now, std::uint32_t nowMs)
{
    Steps steps;
    steps.now = now;
    steps.keptTakenMs = track.lastTakenMs;
    if (track.has && now.valid && !TrackStale(track.lastSampleMs, nowMs) && track.previous.map == now.map &&
        track.previous.instance == now.instance &&
        Distance3d(track.previous.x, track.previous.y, track.previous.z, now.x, now.y, now.z) < kMaxMoveYd)
    {
        steps.raw = true;
        steps.previous = track.previous;
    }
    Spot to;
    steps.walked = SampleStep(track, now, nowMs, steps.kept, to) == MoveKind::Judge;
    return steps;
}

// Did this sample take the member through this door? Sets `from` to where the judged step began; it ends at steps.now.
// The door must have been shut at the previous sample and now. `rays` asks the host's two rays against the door's model
// and is used only when the door's plane cannot be judged.
template <class Rays>
inline bool CrossedShutDoor(DoorBox const& box, bool shutNow, bool shutPrevious, std::uint32_t shutSinceMs,
    Steps const& steps, Rays const& rays, Spot& from, int& touchSide)
{
    bool const shut = SteadyShut(shutNow, shutPrevious);
    if (PlaneUsable(box))
    {
        from = steps.previous;
        if (shut && steps.raw)
            return PlaneCrossed(box, steps.previous, steps.now, touchSide);
        touchSide = 0;
        return false;
    }
    touchSide = 0;
    // A kept spot from before the shut could have crossed while the door was open.
    from = steps.kept;
    return shut && steps.walked && SpotTakenSinceShut(steps.keptTakenMs, shutSinceMs) && rays(steps.kept, steps.now);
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
