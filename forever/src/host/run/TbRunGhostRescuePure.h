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

struct TargetFacts
{
    bool resolved = false;     // the GUID resolved to a Player
    bool inWorld = false;      // the bot is in the world
    bool owned = false;        // current party membership AND run ownership, checked by GUID
    bool ghost = false;        // the released-ghost flag (PLAYER_FLAGS_GHOST) by GUID
    bool alive = false;
    bool teleporting = false;
    bool inRunInstance = false; // the intended run map and instance copy
    bool atEntrance = false;    // within kEntranceArriveYd of the entrance point
    bool entranceClear = false; // live read answered, no hostile holding the entrance
};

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
        return Arrival::Drop; // left the party / gone: drop the pending recovery
    if (t.alive || !t.ghost)
        return Arrival::Drop; // already up, or not a released ghost any more
    if (t.teleporting)
        return Arrival::Wait;
    if (!t.inRunInstance || !t.atEntrance)
        return Arrival::Wait;
    if (!t.entranceClear)
        return Arrival::Wait;
    return Arrival::Resurrect;
}

inline bool ReportSuccess(bool alive)
{
    return alive; // report success only when the bot is alive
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
