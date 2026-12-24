// Pure checks for the far-follow path policy (pathfind detail=follow).
//
// A follower hundreds of yards behind its target asked one full-map navmesh
// path (each tick): bot players get 512 polygons / 2048 yd while the core's own
// default path is 74 polygons / 296 yd. The policy asks the real goal with the
// leg cap passed to MoveTo (so the node route wins when there is one and the
// capped straight leg is only its fallback) and locks out a retry after a
// failed search.
#include "../ai/playerbot/policy/follow/FollowFarPathPolicy.h"

#include <cassert>
#include <cmath>
#include <cstdint>

int main()
{
    using namespace ai;

    // A cap point on the mesh can still be unreachable (a ridge, a river bank
    // or a walled camp lies between): the follower asks its real goal with the
    // 296 yd leg cap, never a straight-line cap point of its own.
    FollowFarPathGoal goal = FollowFarPathGoalFor(500.0f, 40.0f, 12.0f);
    assert(goal.x == 500.0f && goal.y == 40.0f && goal.z == 12.0f);
    assert(goal.maxLegYd == kFollowFarPathLegYd);

    // A quick successful search leaves no lock.
    std::uint32_t lock = FollowFarPathLockAfter(true, 1000);
    assert(lock == 0);
    assert(FollowFarPathAllowed(lock, 1001));

    // A successful search that took 1 s or more leaves no lock either.
    lock = FollowFarPathLockAfter(true, 5000);
    assert(lock == 0);
    assert(FollowFarPathAllowed(lock, 5001));

    // A failed search is not repeated at once.
    lock = FollowFarPathLockAfter(false, 1000);
    assert(lock == 1000 + kFollowFarPathLockMs);
    assert(!FollowFarPathAllowed(lock, 1000 + kFollowFarPathLockMs - 1));
    assert(FollowFarPathAllowed(lock, 1000 + kFollowFarPathLockMs));

    // 32-bit wrap is handled by the signed millisecond difference.
    assert(!FollowFarPathAllowed(100, 50));
    assert(FollowFarPathAllowed(100, 100));

    // No lock (0) is never locked once the clock has passed 2^31; an old lock
    // value from before the wrap does not lock the bot again.
    assert(FollowFarPathAllowed(0, 0x80000001u));
    assert(FollowFarPathAllowed(0x7ffffff0u, 0x00000010u));

    // A lock set just before the wrap still holds across it.
    std::uint32_t wrapLock = FollowFarPathLockAfter(false, 0xfffffff0u);
    assert(wrapLock == 0xfffffff0u + kFollowFarPathLockMs);
    assert(!FollowFarPathAllowed(wrapLock, 0xfffffff0u + 1000u));
    assert(FollowFarPathAllowed(wrapLock, wrapLock));

    // A failed move locks only after a real path failure, never after a stun,
    // root, fear, fall, leash or arrival.
    assert(FollowFarPathFailureIsPath(false, 4, 4, 5, 15));
    assert(FollowFarPathFailureIsPath(false, 5, 4, 5, 15));
    assert(FollowFarPathFailureIsPath(false, 15, 4, 5, 15));
    assert(!FollowFarPathFailureIsPath(false, 2, 4, 5, 15));
    assert(!FollowFarPathFailureIsPath(false, 3, 4, 5, 15));
    assert(!FollowFarPathFailureIsPath(false, 17, 4, 5, 15));
    assert(!FollowFarPathFailureIsPath(true, 4, 4, 5, 15));
    return 0;
}
