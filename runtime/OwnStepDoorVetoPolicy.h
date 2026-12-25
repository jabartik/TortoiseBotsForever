#pragma once
// runtime/OwnStepDoorVetoPolicy.h
//
// The rules of TortoiseBots.Run.OwnStepsShutDoors (default 0): in a bot-led dungeon run, a bot's own step (any walk
// that is not the run's own ordered move) does not cross a shut DOOR/BUTTON whose collision model it hits at both
// heights of door-seen. The host asks each near shut door's own model (GameObjectModel::IntersectRay) and keeps the
// pure decision here:
//   - key 0: exactly the base (no veto)
//   - a bot-led run only; the run's own ordered moves are not vetoed (their own door rules)
//   - a member on the far side of the door from the party, walking back toward the party, is not vetoed
//   - a vetoed step is not asked again for 1 s for the same target; one log line per member and door in 10 s; one
//     `door-veto` run event per member, door and step
// Plain data and arithmetic only (no core types); tools/test_own_step_door_veto_policy.cpp runs the table test.
#include "RunDoorWatchPolicy.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>

namespace TortoiseBots
{
namespace DoorVeto
{
// A vetoed step is not asked again for the same target for this long.
inline constexpr std::uint32_t kReaskMs = 1000;
// One log line per member and door in this long.
inline constexpr std::uint32_t kLogMs = 10000;
// How near the bot-lead line a door has to lie to sit between the member and the party.
inline constexpr float kBetweenYd = 3.0f;

struct Gate
{
    bool keyOn = false;
    bool botLedRun = false;
    bool runOwnOrder = false;
};

// One candidate door against one route: shut now, and both heights hit its own collision model. farSideBack: the
// member stands on the far side of this door from the party and the route heads back toward the party.
struct Sighting
{
    bool shut = false;
    bool lowHit = false;
    bool highHit = false;
    bool farSideBack = false;
};

inline bool SightCrossesShutDoor(Sighting const& sighting)
{
    return sighting.shut && DoorWatch::DoorCrossed(sighting.lowHit, sighting.highHit);
}

inline bool RouteVetoed(Gate const& gate, std::vector<Sighting> const& sightings)
{
    if (!gate.keyOn || !gate.botLedRun || gate.runOwnOrder)
        return false;
    for (Sighting const& sighting : sightings)
        if (SightCrossesShutDoor(sighting) && !sighting.farSideBack)
            return true;
    return false;
}

// The member stands on the far side of the door from the party (the door lies between them) and the walk's end is
// closer to the party than the member is: a walk back to the party, not vetoed.
inline bool BackToPartyFromFarSide(bool doorLiesBetweenBotAndParty, float botToPartyYd, float endToPartyYd)
{
    return doorLiesBetweenBotAndParty && endToPartyYd < botToPartyYd;
}

struct Ask
{
    std::uint64_t target = 0;
    std::uint32_t refusedMs = 0;
    bool has = false;
};

inline bool RefusedBefore(Ask const& ask, std::uint64_t target, std::uint32_t nowMs)
{
    if (!ask.has)
        return false;
    if (ask.refusedMs == nowMs)
        return true; // no other own order in the same tick
    return ask.target == target && nowMs >= ask.refusedMs && nowMs - ask.refusedMs < kReaskMs;
}

inline void NoteRefused(Ask& ask, std::uint64_t target, std::uint32_t nowMs)
{
    ask.target = target;
    ask.refusedMs = nowMs;
    ask.has = true;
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

// True once for each member, door and step.
inline bool VetoEventDue(std::set<VetoEventKey>& seen, DoorWatch::MemberId member, std::uint32_t door,
    std::size_t step)
{
    return seen.insert(VetoEventKey{member, door, step}).second;
}

inline std::string VetoEventText(std::uint32_t door, std::string const& member, std::size_t step,
    std::string const& action)
{
    return "door " + std::to_string(door) + " " + member + " step " + std::to_string(step) + ": vetoed (" + action + ")";
}
}
}
