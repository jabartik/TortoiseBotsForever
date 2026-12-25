// TortoiseBots.Run.MemberFloorRescue (default off): a dungeon run's member on another floor than its party with no way to
// the lead bot (Lower Blackrock Spire step 507: the healer walked through a hole in the walk mesh and stood 20 yd below) is
// brought to the lead bot, in a fight too unless an enemy can reach it. Core-free: tools/test_run_off_level_policy.cpp.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace offlevel
{

constexpr float kDzYd = 12.0f;              // farther above or below than this is another floor
constexpr std::uint32_t kForMs = 3000;      // this long in a row before it is brought
constexpr std::uint32_t kAgainMs = 10000;   // between two brings of one member
constexpr std::uint32_t kPerStep = 2;       // brings of one member on one plan row

struct Facts
{
    bool onPurpose = false;   // the plan or the run parts the party here (hop, sneak, portal, event, its own walk back)
    bool exempt = false;      // held, frozen, falling, swimming, elsewhere, or staying at a stay point on its own floor
    bool noWayToLead = false; // a fresh read: no path reaches the lead bot
    bool afloat = false;      // it swims or stands on a transport itself
    bool waitTransport = false; // it is waiting for a transport (a lift or a dock)
    bool liftRow = false;     // the run's present row or next one uses a lift (transport)
    bool leadAfloat = false;  // the lead bot does: a dive of 12 yd and more is no fall of those still ashore
    bool reachable = false;   // an enemy attacks it and has a way to it
    float z = 0.0f;
    float leadZ = 0.0f;
};

// Off its whole party: another floor than the lead bot's, and fewer than a quarter of the others on its own (in a party of
// five that is nobody; a raid may lose several into one hole, a quarter of it down there is a floor of its own).
inline bool Off(Facts const& f, std::vector<float> const& otherZ)
{
    if (f.onPurpose || f.exempt || f.reachable || f.afloat || f.waitTransport || f.liftRow || f.leadAfloat ||
        !f.noWayToLead || !(std::fabs(f.z - f.leadZ) > kDzYd))
        return false;
    std::size_t beside = 0;
    for (float const other : otherZ)
        beside += std::fabs(f.z - other) <= kDzYd;
    return beside * 4 < otherZ.size();
}

struct Watch
{
    std::uint32_t sinceMs = 0; // off since (0: not off)
    std::uint32_t sentMs = 0;  // the last bring
    std::size_t step = static_cast<std::size_t>(-1);
    std::uint32_t sent = 0;    // brings on this row
};

// True on the tick the member is brought.
inline bool Due(Watch& w, bool off, std::uint32_t nowMs, std::size_t step)
{
    if (w.step != step)
    {
        w.step = step;
        w.sent = 0;
        w.sinceMs = 0;
    }
    if (!off)
    {
        w.sinceMs = 0;
        return false;
    }
    if (!w.sinceMs)
        w.sinceMs = nowMs ? nowMs : 1;
    if (nowMs - w.sinceMs < kForMs || w.sent >= kPerStep || (w.sentMs && nowMs - w.sentMs < kAgainMs))
        return false;
    ++w.sent;
    w.sentMs = nowMs ? nowMs : 1;
    w.sinceMs = 0;
    return true;
}

} // namespace offlevel
} // namespace run
} // namespace TortoiseBots
