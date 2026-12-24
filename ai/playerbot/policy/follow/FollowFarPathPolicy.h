#pragma once

#include <cstdint>

// Pure policy for a follower that is far behind its follow target (pathfind
// detail=follow, MovementAction::Follow).
//
// Why a far follower asked a full-map path: Follow() moves a bot more than
// sightDistance (60 yd) from its target with MoveTo(real target) -> MoveTo2 ->
// ResolveMovePath. With travel nodes loaded that is a node route whose start
// and end legs are navmesh paths; without them it is GetPathTo directly. The
// core's PathGenerator gives a bot player 512 polygons / 512 points (2048 yd)
// instead of the default 74 (296 yd), and 8192 A* nodes instead of the old
// 1024, so one far-follow leg can explore thousands of nodes on the world
// thread.
//
// Fix: a far follower asks its real goal (the target, or the player's last long
// move) with the leg cap passed to MoveTo (maxLegYd = 296). getFullPath then
// asks the node route first and uses the capped straight leg only as its
// fallback; a cap point on the mesh need not be reachable (ridge, river bank,
// walled camp), so the follower never asks a straight-line cap point of its
// own. A failed ask of the real target is not repeated for 10 s; a search that
// succeeded, even slowly, does not arm the lock.
namespace ai
{
    // 74 polygons * SMOOTH_PATH_STEP_SIZE (4 yd) = the core default path.
    constexpr float kFollowFarPathLegYd = 296.0f;
    constexpr std::uint32_t kFollowFarPathLockMs = 10000;

    // What a far follower asks: its real goal and the leg cap for MoveTo.
    struct FollowFarPathGoal
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        float maxLegYd = kFollowFarPathLegYd;
    };

    inline FollowFarPathGoal FollowFarPathGoalFor(float goalX, float goalY, float goalZ)
    {
        FollowFarPathGoal goal;
        goal.x = goalX;
        goal.y = goalY;
        goal.z = goalZ;
        return goal;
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

    // A failed move locks only after a real path failure, never after stun,
    // root, fear, fall, leash, arrived or another non-path refusal.
    inline bool FollowFarPathFailureIsPath(bool moved, std::uint32_t failReason, std::uint32_t emptyRoute,
        std::uint32_t shortcutEmpty, std::uint32_t noLandPath)
    {
        return !moved && (failReason == emptyRoute || failReason == shortcutEmpty || failReason == noLandPath);
    }

    // 0 = no lock. Called after the MoveTo attempt with its result.
    inline std::uint32_t FollowFarPathLockAfter(bool moved, std::uint32_t nowMs)
    {
        if (!moved)
            return nowMs + kFollowFarPathLockMs;
        return 0;
    }
}
