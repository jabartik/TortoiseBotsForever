// Pure order/eligibility rules for a full-wipe ghost rescue at the instance entrance (review r1 H2/H5). No core type,
// so forever/tools/test_ghost_rescue_order.cpp runs it standalone.
//
// A full wipe's ghost is teleported WITHOUT resurrecting and tracked as a pending recovery; it is resurrected only
// after arrival is confirmed in the intended instance at a clear entrance, and success is reported only once alive.
#pragma once

#include <cmath>
#include <cstdint>

namespace TortoiseBots
{
namespace run
{
namespace ghostrescue
{
constexpr float kEntranceArriveYd = 3.0f;
// A pending entrance recovery is bounded from its teleport send: a teleport that never resolves (or a landing held
// long) expires and the next policy retry reads the entrance fresh and tries again.
constexpr std::uint32_t kEntrancePendingMaxMs = 10000;

struct TargetFacts
{
    bool resolved = false;     // the GUID resolved to a Player
    bool inWorld = false;      // the bot is in the world
    bool owned = false;        // current party membership AND run ownership, checked by GUID
    bool ghost = false;        // the released-ghost flag (PLAYER_FLAGS_GHOST) by GUID
    bool alive = false;
    bool teleporting = false;
    bool inRunInstance = false; // the intended run map and instance copy
    bool bodyAllowed = false; // #1265: the entrance way also takes a body that was never released
    bool anyLanding = false; // #1265: the far body's raise: the confirmed landing is enough, hostiles near or not
    bool atEntrance = false;    // within kEntranceArriveYd of the entrance point
    bool entranceClear = false; // live read answered, no hostile holding the entrance
    std::uint32_t sinceSentMs = 0; // elapsed since the entrance teleport was sent
};

// Review r4 H1: whether a member is still the run's to rescue. A follower whose commander changed while it stayed
// in the party is another commander's, even though the previous binding record remains for restoration. The run's
// leader is its own; every follower must still be commanded by the run's leader.
inline bool OwnedByRun(bool isBot, bool inGroup, bool isLeader, bool recordedFollower, bool commandedByLeader)
{
    if (!isBot || !inGroup)
        return false;
    if (isLeader)
        return true;
    return recordedFollower && commandedByLeader;
}

enum class Request : std::uint8_t
{
    None,
    Wait,
    Teleport,
    Drop,
};

enum class Arrival : std::uint8_t
{
    None,
    Wait,
    Resurrect,
    Drop,
};

// Whether a rescue request for this bot may teleport it now. `requireGhost` is true for the full wipe's entrance
// teleport (a released ghost only), false for the far-body rescue (a dead body, lying or released).
inline Request DecideRequest(TargetFacts const& t, bool requireGhost)
{
    if (!t.resolved || !t.inWorld || !t.owned)
        return Request::Drop; // not a party member of this run (left the party, or another bot)
    if (t.alive || (requireGhost && !t.ghost))
        return Request::Drop; // not a dead member (or not a released ghost)
    if (t.teleporting)
        return Request::Wait;
    if (requireGhost && !t.inRunInstance)
        return Request::Drop;
    return Request::Teleport;
}

// Whether a pending entrance recovery may resurrect the bot now. Never before arrival is confirmed in the intended
// instance at the entrance, and never while the entrance is held or unread.
inline Arrival DecideArrival(TargetFacts const& t)
{
    if (!t.resolved || !t.inWorld || !t.owned)
        return Arrival::Drop; // left the party / gone / another commander's: drop the pending recovery
    if (t.alive || (!t.ghost && !t.bodyAllowed))
        return Arrival::Drop; // already up, or not a released ghost any more
    if (t.sinceSentMs >= kEntrancePendingMaxMs)
        return Arrival::Drop; // bounded pending recovery: the next policy retry checks and teleports fresh
    if (t.teleporting)
        return Arrival::Wait;
    if (!t.inRunInstance || !t.atEntrance)
        return Arrival::Drop; // completed teleport missed the instance/entrance: retire it for the next try
    if (!t.entranceClear && !t.anyLanding)
        return Arrival::Wait;
    return Arrival::Resurrect;
}

inline bool ReportSuccess(bool alive)
{
    return alive; // report success only when the bot is alive
}

// Review r5 M1: the wipe rescue's chosen door must belong to the run's own wing/part of the instance. A door's
// destination within DungeonRun::kOtherPartYd (300 yd) of some plan point is in the run's wing (Scarlet Monastery's
// wings' doors lie 1300+ yd apart; the Uldaman and Gnomeregan back doors lie 50-60 yd from their plans' points).
constexpr float kRunDoorPlanMaxYd = 300.0f;
inline bool DoorOnRunWing(float doorNearestPlanYd, float maxYd = kRunDoorPlanMaxYd)
{
    return std::isfinite(doorNearestPlanYd) && doorNearestPlanYd >= 0.0f && doorNearestPlanYd <= maxYd;
}

// Review r8: ONE entrance for the whole party per full wipe. The first ghost's pick (from the lead bot's corpse when it has
// one, else its own) is kept for every other ghost until the regroup ends: corpses on both sides of a boundary (Uldaman's two
// doors) never send the party to opposite entrances.
inline std::uint32_t WipeEntranceDoor(std::uint32_t kept, std::uint32_t picked)
{
    return kept ? kept : picked;
}

inline bool AtEntrance(float x, float y, float z, float ex, float ey, float ez, float yd = kEntranceArriveYd)
{
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(ex) || !std::isfinite(ey) ||
        !std::isfinite(ez))
        return false;
    float const dx = x - ex, dy = y - ey, dz = z - ez;
    return dx * dx + dy * dy + dz * dz <= yd * yd;
}
} // namespace ghostrescue
} // namespace run
} // namespace TortoiseBots
