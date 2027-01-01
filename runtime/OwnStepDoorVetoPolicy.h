#pragma once
// runtime/OwnStepDoorVetoPolicy.h
//
// The shut-door gate for bot-led run movement. A crossing hits the same shut door's collision model
// at both heights. Refusal clocks and event limits do not change whether the route is walkable.
#include "RunDoorWatchPolicy.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace DoorVeto
{
// A vetoed step is not asked again for the same destination and action for this long.
inline constexpr std::uint32_t kReaskMs = 2000;
// One log line per member and door in this long.
inline constexpr std::uint32_t kLogMs = 10000;
// The destination memory matches another destination within this distance.
inline constexpr float kSameDestinationYd = 2.0f;

struct Gate
{
    bool keyOn = false;
    bool botLedRun = false;
    bool raid = false;
    bool raidKeyOn = false;
};

inline bool GateOpen(Gate const& gate)
{
    return gate.keyOn && gate.botLedRun && (!gate.raid || gate.raidKeyOn);
}

inline bool WithinPathQueryRange(float x, float y, float z, DoorWatch::NearDoor const& door)
{
    return DoorWatch::Distance3d(x, y, z, door.x, door.y, door.z) <= DoorWatch::kNearYd;
}

// One candidate door against one route: shut now, and both heights hit its own collision model.
struct Sighting
{
    bool shut = false;
    bool lowHit = false;
    bool highHit = false;
};

inline bool SightCrossesShutDoor(Sighting const& sighting)
{
    return sighting.shut && DoorWatch::DoorCrossed(sighting.lowHit, sighting.highHit);
}

inline bool RouteVetoed(Gate const& gate, std::vector<Sighting> const& sightings)
{
    if (!GateOpen(gate))
        return false;
    for (Sighting const& sighting : sightings)
        if (SightCrossesShutDoor(sighting))
            return true;
    return false;
}

// The bot with the order to open a gate is not held by the veto of that same gate. The open task names the
// gate's guid; any other shut gate, or a bot without such an order, still vetoes.
inline bool OpenGateExempt(bool hasOpenGate, std::uint64_t openHi, std::uint64_t openLo,
    std::uint64_t doorHi, std::uint64_t doorLo)
{
    return hasOpenGate && openHi == doorHi && openLo == doorLo;
}

// The open task's own walk may approach its shut gate only on the side the bot starts on: a way with a point on or
// across the gate's plane is a way through the shut leaf, not the approach, and is checked as any other walk.
inline bool OpenGateWayOnBotSide(DoorWatch::DoorBox const& box, DoorWatch::Spot const& bot,
    std::vector<DoorWatch::Spot> const& way)
{
    if (!box.known || way.empty())
        return false;
    float const side = DoorWatch::DoorPlaneOffset(box, bot.x, bot.y, bot.z);
    if (side == 0.0f)
        return false;
    for (DoorWatch::Spot const& point : way)
        if (DoorWatch::DoorPlaneOffset(box, point.x, point.y, point.z) * side <= 0.0f)
            return false;
    return true;
}

enum class FollowWalk { Keep, TakeTrack, Refuse };

// The path has already been shortened. The spline starts at the bot, and ends at the last path point,
// even when the cached or partial path ends short of the requested destination.
template <class Point, class FindDoor>
auto FindFollowWalkDoor(std::vector<Point> path, Point const& self, FindDoor findDoor) -> decltype(findDoor(path))
{
    if (path.size() < 2)
        return {};
    path.front() = self;
    return findDoor(path);
}

inline FollowWalk ChooseFollowWalk(bool blocked, std::size_t trackPoints)
{
    if (!blocked)
        return FollowWalk::Keep;
    return trackPoints >= 2 ? FollowWalk::TakeTrack : FollowWalk::Refuse;
}

struct Ask
{
    DoorWatch::NearDoor door;
    bool has = false;
    std::uint32_t map = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    std::string action;
    std::uint32_t refusedMs = 0;
};

inline bool RefusedBefore(Ask const& ask, std::uint32_t map, float x, float y, float z,
    std::string const& action, std::uint32_t nowMs)
{
    if (!ask.has || ask.map != map || ask.action != action)
        return false;
    if (nowMs < ask.refusedMs || nowMs - ask.refusedMs >= kReaskMs)
        return false;
    float const dx = ask.x - x, dy = ask.y - y, dz = ask.z - z;
    return std::sqrt(dx * dx + dy * dy + dz * dz) <= kSameDestinationYd;
}

inline void NoteRefused(Ask& ask, std::uint32_t map, float x, float y, float z,
    std::string const& action, std::uint32_t nowMs)
{
    ask.has = true;
    ask.map = map;
    ask.x = x;
    ask.y = y;
    ask.z = z;
    ask.action = action;
    ask.refusedMs = nowMs;
}

// One log line per member and door in kLogMs.
inline bool LogDue(std::map<std::uint64_t, std::uint32_t>& lastLog, std::uint64_t key, std::uint32_t nowMs)
{
    auto const it = lastLog.find(key);
    if (it != lastLog.end() && nowMs >= it->second && nowMs - it->second < kLogMs)
        return false;
    if (lastLog.size() > 4096)
        lastLog.clear();
    lastLog[key] = nowMs;
    return true;
}

// A player's dungeon group: the read of the way to one enemy, kept this long while neither end has moved.
inline constexpr std::uint32_t kEnemyWayMs = 1000;

struct EnemyWay
{
    std::uint32_t readMs = 0;
    float botX = 0.0f, botY = 0.0f, botZ = 0.0f;
    float enemyX = 0.0f, enemyY = 0.0f, enemyZ = 0.0f;
    bool shut = false; // the way goes through a shut door
    float reach = 0.0f; // how far from the enemy the asking walk can act, in whole yards; 0: the whole way is walked
    bool stopped = false; // a running walk was stopped at a door: the answer holds for any reach
};

// Whether the way to this enemy is shut: the kept read, else `read` searches the way again.
template <class Ways, class Key, class Read>
bool EnemyWayShut(Ways& ways, Key const& enemy, EnemyWay now, Read read)
{
    auto const kept = ways.find(enemy);
    if (kept != ways.end() && now.readMs - kept->second.readMs < kEnemyWayMs &&
        (kept->second.stopped || std::fabs(kept->second.reach - now.reach) <= 1.0f) &&
        DoorWatch::Distance3d(kept->second.botX, kept->second.botY, kept->second.botZ,
            now.botX, now.botY, now.botZ) <= kSameDestinationYd &&
        DoorWatch::Distance3d(kept->second.enemyX, kept->second.enemyY, kept->second.enemyZ,
            now.enemyX, now.enemyY, now.enemyZ) <= kSameDestinationYd)
        return kept->second.shut;
    now.shut = read();
    if (ways.size() > 64)
        ways.clear();
    ways[enemy] = now;
    return now.shut;
}

inline constexpr std::uint32_t kVetoEventMs = 5000;

inline bool VetoEventDue(std::map<DoorWatch::MemberId, std::uint32_t>& last, DoorWatch::MemberId member,
    std::uint32_t nowMs)
{
    auto const it = last.find(member);
    if (it != last.end() && nowMs - it->second < kVetoEventMs)
        return false;
    last[member] = nowMs;
    return true;
}

inline std::string VetoEventText(std::uint32_t door, std::string const& member, std::size_t step,
    std::string const& action, float yd)
{
    return "door " + std::to_string(door) + " " + member + " step " + std::to_string(step) +
        ": vetoed (" + action + ", " + DoorWatch::YdText(yd) + " yd)";
}
}
}
