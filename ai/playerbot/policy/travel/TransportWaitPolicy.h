#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ai
{

enum class TransportWaitStep : std::uint8_t
{
    Wait = 0,
    Board = 1,
    Leave = 2,
    GiveUp = 3,
    Approach = 4,  // stopped but not yet on the deck: walk onto it, never jump
    StepOff = 5    // overdue: the ride did not end at its dock, get off at this stop
};

struct TransportWaitInput
{
    bool mapReady = false;
    bool onBoard = false;
    bool transportFound = false;
    bool transportStopped = false;
    bool atDestinationDock = false;
    float distanceToDeck = 0.0f;
    float maxBoardRange = 15.0f;
    float approachRange = 60.0f;
    bool hasDeckZ = true;
    float botZ = 0.0f;
    float deckZ = 0.0f;
    float maxDeckZDiff = 2.5f;
    bool approachPathFailed = false;
    std::uint32_t waitedMs = 0;
    std::uint32_t totalPathTimeMs = 0;
    std::uint32_t marginMs = 15000;
    std::uint32_t missingTimeoutMs = 30000;
    std::uint32_t boardedMs = 0;          // time since this ride boarded, not since the order was issued
    std::uint32_t expectedArrivalMs = 0;  // from boarding to the next dock stop of the route
};

inline bool IsOnTransportDeck(bool hasDeckZ, float botZ, float deckZ, float maxZDiff)
{
    if (!hasDeckZ)
        return false;
    return std::fabs(botZ - deckZ) <= maxZDiff;
}

inline bool ShouldRescanTransport(
    bool transportFound,
    std::uint32_t waitedMs,
    std::uint32_t nextRescanMs)
{
    // Also while aboard: a map flip can leave the entry lookup on the new map empty for a while, and a
    // ride that keeps its old transportGuid must still find the transport's dock on the new instance.
    return !transportFound && waitedMs >= nextRescanMs;
}

// A stop on the route's own clock: when the transport arrives, and how long it stands.
struct TransportStop
{
    std::uint32_t arrivalMs = 0;
    std::uint32_t delayMs = 0;
};

// Time from the transport's clock to the start of the first dock stop after the hold it stands in now.
// The stop being held is skipped whole: a ride boarded at this dock must not take this same dock for its
// destination. With one stop the next visit of that same dock is the answer; with none, a full cycle.
inline std::uint32_t ExpectedArrivalMs(
    std::vector<TransportStop> const& stops,
    std::uint32_t timerMs,
    std::uint32_t periodMs)
{
    if (periodMs == 0 || stops.empty())
        return periodMs;

    std::uint32_t const timer = timerMs % periodMs;
    std::uint32_t scan = timer;
    for (TransportStop const& stop : stops)
    {
        std::uint32_t const at = stop.arrivalMs % periodMs;
        std::uint32_t const sinceArrival = (timer + periodMs - at) % periodMs;
        if (sinceArrival < stop.delayMs)
        {
            scan = (at + stop.delayMs) % periodMs;
            break;
        }
    }

    std::uint32_t best = periodMs;
    for (TransportStop const& stop : stops)
    {
        std::uint32_t const at = stop.arrivalMs % periodMs;
        std::uint32_t const untilArrival = (at + periodMs - scan) % periodMs;
        if (untilArrival < best)
            best = untilArrival;
    }
    return best;
}

// One full cycle after the stop the ride expected went by: get off at the next stop instead of riding forever.
inline bool RideOverdue(
    std::uint32_t boardedMs,
    std::uint32_t expectedArrivalMs,
    std::uint32_t periodMs,
    std::uint32_t marginMs)
{
    if (periodMs == 0)
        return false;
    std::uint64_t const deadline = std::uint64_t(expectedArrivalMs) + std::uint64_t(periodMs) + std::uint64_t(marginMs);
    return std::uint64_t(boardedMs) >= deadline;
}

// The transport never stopped again: a second full cycle past the expected stop is the hard bound.
inline bool RideMissedAllStops(
    std::uint32_t boardedMs,
    std::uint32_t expectedArrivalMs,
    std::uint32_t periodMs)
{
    if (periodMs == 0)
        return false;
    return std::uint64_t(boardedMs) >= std::uint64_t(expectedArrivalMs) + 2 * std::uint64_t(periodMs);
}

inline std::string RideOrderResult(
    bool active,
    bool boarded,
    bool arrived,
    bool offDeckRefused,
    std::string const& failCode)
{
    if (!failCode.empty())
        return "fail:" + failCode;
    if (arrived)
        return "ok";
    if (boarded)
        return "pending:aboard";
    if (offDeckRefused)
        return "pending:off-deck";
    if (active)
        return "pending:waiting";
    return {};
}

// Pure decision for waiting at a dock, boarding a stopped transport, leaving at the destination,
// or giving up after one full transport cycle plus margin (or missingTimeoutMs when cycle is unknown).
inline TransportWaitStep DecideTransportWait(TransportWaitInput const& in)
{
    if (!in.mapReady)
        return TransportWaitStep::Wait;

    if (in.onBoard)
    {
        if (in.transportFound && in.transportStopped && in.atDestinationDock)
            return TransportWaitStep::Leave;

        // A ride still aboard one cycle after the dock it expected must not go on forever: at the next
        // stop it gets off (the order fails with the reason), and if the transport never stops again a
        // second cycle is the hard bound.
        if (RideOverdue(in.boardedMs, in.expectedArrivalMs, in.totalPathTimeMs, in.marginMs))
        {
            if (in.transportStopped)
                return TransportWaitStep::StepOff;
            if (RideMissedAllStops(in.boardedMs, in.expectedArrivalMs, in.totalPathTimeMs))
                return TransportWaitStep::GiveUp;
        }
        return TransportWaitStep::Wait;
    }

    if (in.approachPathFailed)
        return TransportWaitStep::GiveUp;

    bool const onDeck = IsOnTransportDeck(in.hasDeckZ, in.botZ, in.deckZ, in.maxDeckZDiff);
    if (in.transportFound && in.transportStopped && !in.atDestinationDock && in.distanceToDeck <= in.maxBoardRange && onDeck)
        return TransportWaitStep::Board;

    std::uint32_t const timeoutMs = (in.totalPathTimeMs > 0)
        ? (in.totalPathTimeMs + in.marginMs)
        : in.missingTimeoutMs;
    if (timeoutMs > 0 && in.waitedMs >= timeoutMs)
        return TransportWaitStep::GiveUp;

    if (in.transportFound && in.transportStopped && !in.atDestinationDock && in.distanceToDeck <= in.approachRange)
        return TransportWaitStep::Approach;

    return TransportWaitStep::Wait;
}

// #215: a point on the transport's deck that a waiting bot walks to (world coordinates), found by sampling the deck
// surface around the transport's origin. The origin of a zeppelin or ship model is not a place a bot can stand on.
struct DeckPoint
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

// The boarding point: of the deck samples, the one nearest the bot (3D) whose height is within maxZDiff of the bot's
// (the dock and a docked deck are about level; a sample far below is the hull's bottom, far above the balloon).
// False when no sample qualifies.
inline bool PickBoardingPoint(std::vector<DeckPoint> const& samples, float botX, float botY, float botZ, float maxZDiff, DeckPoint& out)
{
    bool found = false;
    float best = 0.0f;
    for (DeckPoint const& p : samples)
    {
        if (std::fabs(p.z - botZ) > maxZDiff)
            continue;
        float const dx = p.x - botX;
        float const dy = p.y - botY;
        float const dz = p.z - botZ;
        float const d = dx * dx + dy * dy + dz * dz;
        if (!found || d < best)
        {
            found = true;
            best = d;
            out = p;
        }
    }
    return found;
}

enum class DeckApproachMode : std::uint8_t
{
    Navmesh = 0,   // far: walk the navmesh to the floor edge at the deck's level next to it (the deck itself is off the navmesh)
    Direct = 1     // near: a straight step from the dock onto the deck point
};

// A deck is not on the navmesh, so the last metres are a straight move; anything farther walks the navmesh path first.
inline DeckApproachMode ChooseDeckApproach(float dist2DToDeckPoint, float directStepYd)
{
    return dist2DToDeckPoint <= directStepYd ? DeckApproachMode::Direct : DeckApproachMode::Navmesh;
}

// #577: the last navmesh point before a deck that stands at station-floor height over a trench, the
// water or a shaft (the tram car over its track trench at 6.9, the Deeprun lift over the shaft, a ship over the sea).
// A path to the deck point can end on the polygon BELOW such a deck, the bot walks down it and ends under the floor
// (live: z 2.6 / -0.7 / -11.5 under the tram stop, z -2.5 under the Ironforge floor). The walk instead ends at the first
// ground point at the deck's own level on the line from the deck point toward the bot (the platform edge, the pier), and
// the deck is one straight step from there. FloorAt(x, y, floorZ) answers the ground under a point, false for none.
// Pure: the caller supplies the map ray.
template <typename FloorAt>
inline bool FindDeckEdgePoint(float deckX, float deckY, float deckZ, float botX, float botY, float band, FloorAt floorAt,
                              DeckPoint& out)
{
    float const dx = botX - deckX;
    float const dy = botY - deckY;
    float const d = std::sqrt(dx * dx + dy * dy);
    if (d < 0.01f)
        return false;
    constexpr float kEdgeStepYd = 1.0f;
    int const steps = static_cast<int>(std::ceil(d / kEdgeStepYd));
    for (int i = 0; i <= steps; ++i)
    {
        float const along = std::min(i * kEdgeStepYd, d);
        float const t = along / d;
        float const x = deckX + dx * t;
        float const y = deckY + dy * t;
        float floorZ = 0.0f;
        if (floorAt(x, y, floorZ) && std::fabs(floorZ - deckZ) <= band)
        {
            out.x = x;
            out.y = y;
            out.z = floorZ;
            return true;
        }
        if (along >= d)
            break;
    }
    return false;
}

// #215 stale state: a bot that boarded and is no longer a passenger (it fell off, or something moved it) has lost the
// ride. Lost for graceMs in a row (a cross-map hop removes and re-adds the passenger for a moment) fails the order.
inline bool HasLostTransport(bool boarded, bool arrived, bool onBoardNow, std::uint32_t lostMs, std::uint32_t graceMs)
{
    return boarded && !arrived && !onBoardNow && lostMs >= graceMs;
}

// #215 follow vs ride: while a ride errand waits, walks to the deck or rides, the ride alone moves the bot: the party
// follow and the bot's own movement would walk it off the dock or out of the deck in world space.
inline bool RideHoldsMovement(bool active, bool arrived)
{
    return active && !arrived;
}

// Type-11 animated transports (e.g. Deeprun Tram) pause at stations via consecutive animation
// nodes that share identical coordinates.
inline bool IsTransportAnimPaused(
    float x1, float y1, float z1,
    float x2, float y2, float z2)
{
    constexpr float kEps = 0.001f;
    float const dx = x1 - x2;
    float const dy = y1 - y2;
    float const dz = z1 - z2;
    return (dx * dx + dy * dy + dz * dz) <= (kEps * kEps);
}

// A boarded rider has left the start dock only after changing maps or moving past minLeaveDist
// while the transport is in motion (prevents immediate Leave if boarded near maxBoardRange).
inline bool HasLeftStartDock(
    bool sameMap,
    bool transportStopped,
    float distFromStart,
    float minLeaveDist)
{
    if (!sameMap)
        return true;
    return !transportStopped && distFromStart > minLeaveDist;
}

// Only transports whose routes stay within classic maps (0, 1, or 369 for the tram if present)
// are allowed by default; custom transports require an explicit allow-list entry.
inline bool IsAllowedClassicTransportRoute(
    std::uint32_t entry,
    std::vector<std::uint32_t> const& legMapIds,
    std::vector<std::uint32_t> const& customAllowedEntries,
    bool allowTramMap)
{
    for (std::uint32_t allowed : customAllowedEntries)
        if (allowed == entry)
            return true;

    if (legMapIds.empty())
        return false;

    for (std::uint32_t mapId : legMapIds)
    {
        if (mapId == 0 || mapId == 1)
            continue;
        if (allowTramMap && mapId == 369)
            continue;
        return false;
    }
    return true;
}

} // namespace ai
