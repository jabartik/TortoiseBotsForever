#pragma once
// runtime/OwnStepDoorVetoPolicy.h
//
// The rules of TortoiseBots.Run.OwnStepsShutDoors (default 1): in a bot-led run a fixed list of a bot's own
// steps (set behind, side steps, flee, blink back, cloud and hazard exits, reach melee, reach spell, charge, formation
// station, loot walk, buff walk, hunter step out, freezing trap step, Sap approach) does not cross a shut DOOR whose
// collision model the walked segment hits at both heights of door-seen. The host asks each near shut door's own model
// (GameObjectModel::IntersectRay) and keeps the pure decision here:
//   - key 0: exactly the base (no veto)
//   - a raid map also requires OwnStepsShutDoorsRaid (default 0)
//   - an autonomous return to a reached stay point also uses the veto timing and logging when FollowShutDoorWaitSec
//     is positive. Fresh run orders skip these checks.
//   - a vetoed step is not asked again for 2 s for the same destination (within 2 yd) and the same action; another
//     destination or another action is asked anew; one log line per member and door in 10 s; one `door-veto` run
//     event per member, door and step
//   - own steps also include the straight follow rescue, the walk to the stand edge, the escape after revival,
//     and the healer's walk to raise a party member
// Plain data and arithmetic only (no core types); tools/test_own_step_door_veto_policy.cpp runs the table test.
#include "RunDoorWatchPolicy.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>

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

struct Ask
{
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

struct VetoEventKey
{
    DoorWatch::MemberId member;
    std::uint32_t door = 0;
    std::size_t step = 0;
    bool operator<(VetoEventKey const& other) const
    {
        if (!(member == other.member))
            return member < other.member;
        if (door != other.door)
            return door < other.door;
        return step < other.step;
    }
};

inline constexpr std::size_t kMaxVetoEvents = 4096;

// True once for each member, door and step.
inline bool VetoEventDue(std::set<VetoEventKey>& seen, DoorWatch::MemberId member, std::uint32_t door,
    std::size_t step)
{
    return seen.size() < kMaxVetoEvents && seen.insert(VetoEventKey{member, door, step}).second;
}

inline std::string VetoEventText(std::uint32_t door, std::string const& member, std::size_t step,
    std::string const& action)
{
    return "door " + std::to_string(door) + " " + member + " step " + std::to_string(step) + ": vetoed (" + action + ")";
}
}
}
