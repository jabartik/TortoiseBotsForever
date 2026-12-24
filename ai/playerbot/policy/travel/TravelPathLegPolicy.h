#pragma once

#include <cmath>
#include <cstdint>

// Pure policy for one travel-move navmesh leg (MoveToTravelTargetAction /
// ResolveMovePath, pathfind detail=move_to_travel_target).
//
// A bot player's PathGenerator gets 512 polygons / 512 points (2048 yd)
// instead of the core default 74 polygons (296 yd). A long travel walk or a
// node walk leg therefore asked a full-map path search in one turn, and an
// inline search (workers off, a grouped bot, a transport) held the world
// thread for seconds. Fix: cap each search leg to the core default 296 yd;
// the next leg is planned on a later turn. A failed search is not repeated
// for 10 s, the same shape as FollowFarPathPolicy.h.
namespace ai
{
    // 74 polygons * SMOOTH_PATH_STEP_SIZE (4 yd) = the core default path.
    constexpr float kTravelPathLegYd = 296.0f;
    constexpr std::uint32_t kTravelPathLockMs = 10000;

    struct TravelPathLeg
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        bool clamped = false;
    };

    inline TravelPathLeg TravelPathLegTo(float startX, float startY, float startZ,
        float endX, float endY, float endZ, float legYd = kTravelPathLegYd)
    {
        TravelPathLeg leg;
        float const dx = endX - startX;
        float const dy = endY - startY;
        float const dist2d = std::sqrt(dx * dx + dy * dy);
        if (dist2d <= legYd || dist2d <= 0.0001f)
        {
            leg.x = endX;
            leg.y = endY;
            leg.z = endZ;
            return leg;
        }
        float const scale = legYd / dist2d;
        leg.x = startX + dx * scale;
        leg.y = startY + dy * scale;
        leg.z = startZ + (endZ - startZ) * scale;
        leg.clamped = true;
        return leg;
    }

    // Unsigned subtraction handles the 32-bit millisecond wrap; 0 = no lock.
    // A live lock lies at most kTravelPathLockMs ahead of now: a value further
    // ahead is an old lock from before the wrap and must not lock the bot again.
    inline bool TravelPathLegAllowed(std::uint32_t lockUntilMs, std::uint32_t nowMs)
    {
        if (!lockUntilMs)
            return true;
        if (static_cast<std::int32_t>(nowMs - lockUntilMs) >= 0)
            return true;
        return static_cast<std::int32_t>(lockUntilMs - nowMs) > static_cast<std::int32_t>(kTravelPathLockMs);
    }

    // What a full path asks: over the cap the node route is asked first and the
    // direct 296 yd leg is only the no-node-route fallback; an uncapped direct
    // path that already reaches the destination wins as before.
    enum class TravelPathChoice
    {
        DirectPath,
        NodeRoute
    };

    inline TravelPathChoice TravelFullPathChoice(bool capped, bool directReachesDestination, bool hasNodeRoute)
    {
        if (!capped && directReachesDestination)
            return TravelPathChoice::DirectPath;
        if (hasNodeRoute)
            return TravelPathChoice::NodeRoute;
        return TravelPathChoice::DirectPath;
    }

    // 0 = no lock. Called after the move attempt with its result.
    inline std::uint32_t TravelPathLegLockAfter(bool moved, std::uint32_t nowMs)
    {
        if (!moved)
            return nowMs + kTravelPathLockMs;
        return 0;
    }

    // A capped leg that comes back empty (the cap point lies in a mesh hole,
    // a building or a cliff) gets ONE uncapped try to the walkable destination
    // before the walk fails, so whatever dev could walk still works.
    template <class Path, class Failed, class TryCapped, class TryUncapped>
    inline Path TravelPathWithUncappedTry(Failed&& failed, TryCapped&& tryCapped, TryUncapped&& tryUncapped)
    {
        Path path = tryCapped();
        if (failed(path))
            path = tryUncapped();
        return path;
    }
}
