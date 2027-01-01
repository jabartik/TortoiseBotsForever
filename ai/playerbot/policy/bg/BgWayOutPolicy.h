// The shared objective layer's way out of a refused route, core-free so the rule is testable on its own.
//
// After routeFailed and a real stall of kBgWayOutAfterMs, the host probes a short ring around the bot and starts one small
// step. A spot allows kBgWayOutMaxTries attempts with a pause; a good route or a new spot clears the count, while a chain of
// our own steps is capped at kBgWayOutMaxTries so a blocked route cannot step around for ever.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "BgObjectiveMove.h"
#include "BgLimits.h"

namespace TortoiseBots
{
namespace bg
{

struct BgWayOutPoint
{
    float x = 0;
    float y = 0;
    float z = 0;
};

struct BgWayOutPreconditions
{
    bool inWsg = false;
    bool freeBot = false;
    bool alive = false;
    bool crowdControlled = false;
    bool inCombat = false;
    bool casting = false;
    bool onTransport = false;
    bool holdOrder = false;
    bool atPoint = false;
    bool carrierAtScoringSpot = false;
    bool carrierHeld = false;
    bool moving = false;
};

inline bool BgWayOutEligible(BgWayOutPreconditions const& facts)
{
    return facts.inWsg && facts.freeBot && facts.alive && !facts.crowdControlled && !facts.inCombat && !facts.casting &&
        !facts.onTransport && !facts.holdOrder && !facts.atPoint && !facts.carrierAtScoringSpot && !facts.carrierHeld &&
        !facts.moving;
}

inline float BgWayOutDistance2d(BgWayOutPoint const& a, BgWayOutPoint const& b)
{
    float const dx = a.x - b.x;
    float const dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

inline std::uint32_t BgWayOutElapsed(std::uint32_t from, std::uint32_t now)
{
    return now >= from ? now - from : 0xFFFFFFFFu - from + now + 1u;
}

struct BgWayOutMemory
{
    bool hasOrder = false;
    bool hasSpot = false;
    bool failed = false;
    BgWayOutPoint order{};
    BgWayOutPoint spot{};
    BgWayOutPoint lastPos{};
    std::uint32_t sinceMs = 0;
    std::uint32_t lastTryMs = 0;
    std::uint8_t tries = 0;
    std::uint8_t chainTries = 0;
};

inline void BgWayOutClear(BgWayOutMemory& memory)
{
    memory = BgWayOutMemory{};
}

// Returns Try when this tick may probe a step. `ownStep` is true while the bot moves on a spline this way out launched; that
// movement clears the per-spot count, while only a movement outside our chain (or a new order point / a good route) clears
// the chain cap. `paused` covers every state that must not count toward the stall (crowd control, combat, casting, a held
// carrier, a transport, a hold order); it restarts the stall clock.
inline bool BgWayOutObserve(BgWayOutMemory& memory, BgWayOutPoint const& position, BgWayOutPoint const& order, bool routeFailed,
    bool goodRoute, bool ownStep, bool paused, std::uint32_t now)
{
    bool const newOrder = !memory.hasOrder || BgObjectiveMoved(BgWayOutDistance2d(memory.order, order));
    if (goodRoute || newOrder)
    {
        memory = BgWayOutMemory{};
        memory.hasOrder = true;
        memory.order = order;
        memory.hasSpot = true;
        memory.spot = position;
        memory.lastPos = position;
        if (!routeFailed)
            return false;
        memory.failed = true;
        memory.sinceMs = now;
        return false;
    }
    if (!routeFailed)
    {
        memory.failed = false;
        memory.lastPos = position;
        return false;
    }
    if (!memory.hasSpot)
    {
        memory.hasSpot = true;
        memory.spot = position;
        memory.lastPos = position;
    }
    if (!memory.failed)
    {
        memory.failed = true;
        memory.lastPos = position;
        memory.sinceMs = now;
        return false;
    }
    if (paused)
    {
        memory.lastPos = position;
        memory.sinceMs = now;
        return false;
    }
    if (BgWayOutDistance2d(memory.lastPos, position) > kMoveSampleYd)
    {
        memory.lastPos = position;
        memory.sinceMs = now;
        if (BgWayOutDistance2d(memory.spot, position) > kBgWayOutSpotMovedYd)
        {
            memory.spot = position;
            memory.tries = 0;
            if (!ownStep)
                memory.chainTries = 0;
        }
    }
    if (memory.tries >= kBgWayOutMaxTries || memory.chainTries >= kBgWayOutMaxTries)
        return false;
    if (BgWayOutElapsed(memory.sinceMs, now) < kBgWayOutAfterMs)
        return false;
    if (memory.lastTryMs && BgWayOutElapsed(memory.lastTryMs, now) < kBgWayOutPauseMs)
        return false;
    return true;
}

inline void BgWayOutRecordTry(BgWayOutMemory& memory, std::uint32_t now)
{
    if (memory.tries < kBgWayOutMaxTries)
        ++memory.tries;
    if (memory.chainTries < kBgWayOutMaxTries)
        ++memory.chainTries;
    memory.lastTryMs = now;
}

struct BgWayOutRingPoint
{
    BgWayOutPoint point{};
    float orderDistance = 0;
    std::uint8_t index = 0;
};

// The candidate ring around `from`, ordered nearest-to-order first so the host can stop at the first complete order route.
inline std::array<BgWayOutRingPoint, kBgWayOutDirections> BgWayOutRing(BgWayOutPoint const& from, BgWayOutPoint const& order)
{
    std::array<BgWayOutRingPoint, kBgWayOutDirections> ring{};
    for (std::size_t i = 0; i < kBgWayOutDirections; ++i)
    {
        float const angle = 2 * kBgWayOutPi * float(i) / float(kBgWayOutDirections);
        BgWayOutRingPoint& point = ring[i];
        point.point = { from.x + std::cos(angle) * kBgWayOutRingYd, from.y + std::sin(angle) * kBgWayOutRingYd, from.z };
        point.orderDistance = BgWayOutDistance2d(point.point, order);
        point.index = static_cast<std::uint8_t>(i);
    }
    std::sort(ring.begin(), ring.end(), [](BgWayOutRingPoint const& a, BgWayOutRingPoint const& b)
    {
        if (a.orderDistance != b.orderDistance)
            return a.orderDistance < b.orderDistance;
        return a.index < b.index;
    });
    return ring;
}

struct BgWayOutCandidate
{
    BgWayOutRingPoint ring{};
    bool groundOk = false;
    bool lineOk = false;
    bool reachable = false;
    bool orderRoute = false;
};

inline bool BgWayOutUsable(BgWayOutCandidate const& candidate)
{
    return candidate.groundOk && candidate.lineOk && candidate.reachable;
}

// Pick the usable candidate with a complete route to the order when there is one, otherwise the nearest to the order.
inline int BgWayOutPick(std::array<BgWayOutCandidate, kBgWayOutDirections> const& candidates)
{
    int best = -1;
    for (std::size_t i = 0; i < candidates.size(); ++i)
    {
        BgWayOutCandidate const& candidate = candidates[i];
        if (!BgWayOutUsable(candidate))
            continue;
        if (best < 0)
        {
            best = int(i);
            continue;
        }
        BgWayOutCandidate const& kept = candidates[std::size_t(best)];
        if (candidate.orderRoute != kept.orderRoute)
        {
            if (candidate.orderRoute)
                best = int(i);
            continue;
        }
        if (candidate.ring.orderDistance < kept.ring.orderDistance)
            best = int(i);
    }
    return best;
}

} // namespace bg
} // namespace TortoiseBots
