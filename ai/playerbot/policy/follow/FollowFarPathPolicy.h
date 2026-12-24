#pragma once

#include <cmath>
#include <cstdint>

// Pure policy for a follower that is far behind its follow target (pathfind
// detail=follow, MovementAction::Follow).
//
// Why a far follower asked a full-map path: Follow() moves a bot more than
// sightDistance (60 yd) from its target with MoveTo(target) -> MoveTo2 ->
// ResolveMovePath. With travel nodes loaded that is a node route whose start
// and end legs are navmesh paths; without them it is GetPathTo directly. The
// core's PathGenerator gives a bot player 512 polygons / 512 points (2048 yd)
// instead of the default 74 (296 yd), and 8192 A* nodes instead of the old
// 1024, so one far-follow leg can explore thousands of nodes on the world
// thread.
//
// Fix: one follow leg asks at most the core's default path length (296 yd);
// a search that failed or took >= 1 s is not repeated for 10 s. The bot still
// walks toward the target (the next leg is planned when this one is done).
namespace ai
{
    // 74 polygons * SMOOTH_PATH_STEP_SIZE (4 yd) = the core default path.
    constexpr float kFollowFarPathLegYd = 296.0f;
    constexpr std::uint32_t kFollowFarPathSlowMs = 1000;
    constexpr std::uint32_t kFollowFarPathLockMs = 10000;
    constexpr float kFollowFarPathMeshSnapYd = 10.0f;

    struct FollowFarPathLeg
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        bool clamped = false;
    };

    inline FollowFarPathLeg FollowFarPathLegTo(float botX, float botY, float botZ,
        float targetX, float targetY, float targetZ, float legYd = kFollowFarPathLegYd)
    {
        FollowFarPathLeg leg;
        float const dx = targetX - botX;
        float const dy = targetY - botY;
        float const dist2d = std::sqrt(dx * dx + dy * dy);
        if (dist2d <= legYd || dist2d <= 0.0001f)
        {
            leg.x = targetX;
            leg.y = targetY;
            leg.z = targetZ;
            return leg;
        }
        float const scale = legYd / dist2d;
        leg.x = botX + dx * scale;
        leg.y = botY + dy * scale;
        leg.z = botZ + (targetZ - botZ) * scale;
        leg.clamped = true;
        return leg;
    }

    // Unsigned subtraction handles the 32-bit millisecond wrap; 0 = no lock.
    // A live lock lies at most kFollowFarPathLockMs ahead of now: a value further
    // ahead is an old lock from before the wrap and must not lock the bot again.
    inline bool FollowFarPathAllowed(std::uint32_t lockUntilMs, std::uint32_t nowMs)
    {
        if (!lockUntilMs)
            return true;
        if (static_cast<std::int32_t>(nowMs - lockUntilMs) >= 0)
            return true;
        return static_cast<std::int32_t>(lockUntilMs - nowMs) > static_cast<std::int32_t>(kFollowFarPathLockMs);
    }

    // A far-follow cap point must be on the mesh: try the full leg first (the
    // caller snaps to nearest ground within kFollowFarPathMeshSnapYd), and if
    // none is there try nearer points along the line instead.
    template <class TryMesh>
    inline bool FollowFarPathLegOnMesh(float botX, float botY, float botZ,
        float targetX, float targetY, float targetZ, float legYd,
        TryMesh&& tryMesh, FollowFarPathLeg& out)
    {
        static float const fractions[] = { 1.0f, 0.75f, 0.5f, 0.25f };
        for (float fraction : fractions)
        {
            FollowFarPathLeg const candidate = FollowFarPathLegTo(botX, botY, botZ,
                targetX, targetY, targetZ, legYd * fraction);
            if (!candidate.clamped)
                continue;
            float snappedX = candidate.x, snappedY = candidate.y, snappedZ = candidate.z;
            if (!tryMesh(snappedX, snappedY, snappedZ))
                continue;
            out.x = snappedX;
            out.y = snappedY;
            out.z = snappedZ;
            out.clamped = true;
            return true;
        }
        return false;
    }

    // A failed move locks only after a real path failure, never after stun,
    // root, fear, fall, leash, arrived or another non-path refusal.
    inline bool FollowFarPathFailureIsPath(bool moved, std::uint32_t failReason, std::uint32_t emptyRoute,
        std::uint32_t shortcutEmpty, std::uint32_t noLandPath)
    {
        return !moved && (failReason == emptyRoute || failReason == shortcutEmpty || failReason == noLandPath);
    }

    // 0 = no lock. Called after the MoveTo attempt with its result and duration.
    inline std::uint32_t FollowFarPathLockAfter(bool moved, std::uint32_t tookMs, std::uint32_t nowMs)
    {
        if (!moved || tookMs >= kFollowFarPathSlowMs)
            return nowMs + kFollowFarPathLockMs;
        return 0;
    }
}
