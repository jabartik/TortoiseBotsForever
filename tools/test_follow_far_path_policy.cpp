// Pure checks for the far-follow path policy (pathfind detail=follow).
//
// A follower hundreds of yards behind its target asked one full-map navmesh
// path (each tick): bot players get 512 polygons / 2048 yd while the core's own
// default path is 74 polygons / 296 yd. The policy caps one follow leg to the
// core default length and locks out a retry after a failed or slow search.
#include "../ai/playerbot/policy/follow/FollowFarPathPolicy.h"

#include <cassert>
#include <cmath>
#include <cstdint>

int main()
{
    using namespace ai;

    // A bot hundreds of yards away is capped to the core's default path leg.
    FollowFarPathLeg far = FollowFarPathLegTo(0.0f, 0.0f, 0.0f, 2000.0f, 0.0f, 0.0f);
    assert(far.clamped);
    assert(std::fabs(far.x - kFollowFarPathLegYd) < 0.01f);
    assert(std::fabs(far.y) < 0.01f);
    assert(std::fabs(far.z) < 0.01f);

    // Inside the leg budget the target itself is used: no decision changes.
    FollowFarPathLeg near = FollowFarPathLegTo(0.0f, 0.0f, 0.0f, 100.0f, 50.0f, 3.0f);
    assert(!near.clamped);
    assert(near.x == 100.0f && near.y == 50.0f && near.z == 3.0f);

    // Z follows the same fraction of the way.
    FollowFarPathLeg up = FollowFarPathLegTo(0.0f, 0.0f, 10.0f, 0.0f, 1000.0f, 210.0f);
    assert(up.clamped);
    assert(std::fabs(up.y - kFollowFarPathLegYd) < 0.01f);
    assert(std::fabs(up.z - (10.0f + (kFollowFarPathLegYd / 1000.0f) * 200.0f)) < 0.01f);

    // A quick successful search leaves no lock.
    std::uint32_t lock = FollowFarPathLockAfter(true, 50, 1000);
    assert(lock == 0);
    assert(FollowFarPathAllowed(lock, 1001));

    // A failed search is not repeated at once.
    lock = FollowFarPathLockAfter(false, 10, 1000);
    assert(lock == 1000 + kFollowFarPathLockMs);
    assert(!FollowFarPathAllowed(lock, 1000 + kFollowFarPathLockMs - 1));
    assert(FollowFarPathAllowed(lock, 1000 + kFollowFarPathLockMs));

    // A long search (even one that returned true) is not repeated at once.
    lock = FollowFarPathLockAfter(true, kFollowFarPathSlowMs, 5000);
    assert(lock == 5000 + kFollowFarPathLockMs);
    assert(!FollowFarPathAllowed(lock, 5000 + 1));
    assert(FollowFarPathAllowed(lock, lock));

    // 32-bit wrap is handled by the signed millisecond difference.
    assert(!FollowFarPathAllowed(100, 50));
    assert(FollowFarPathAllowed(100, 100));

    // No lock (0) is never locked once the clock has passed 2^31; an old lock
    // value from before the wrap does not lock the bot again.
    assert(FollowFarPathAllowed(0, 0x80000001u));
    assert(FollowFarPathAllowed(0x7ffffff0u, 0x00000010u));

    // A lock set just before the wrap still holds across it.
    std::uint32_t wrapLock = FollowFarPathLockAfter(false, 10, 0xfffffff0u);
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

    // The cap point must be on the mesh: snap to the nearest ground within
    // 10 yd, otherwise try nearer along the line (never an off-mesh cap point).
    FollowFarPathLeg meshOut;
    float lastX = 0.0f;
    auto tryMesh = [&lastX](float& x, float&, float&)
    {
        lastX = x;
        if (x > 100.0f)
            return false;
        x = 100.0f;
        return true;
    };
    assert(FollowFarPathLegOnMesh(0.0f, 0.0f, 0.0f, 2000.0f, 0.0f, 0.0f,
        kFollowFarPathLegYd, tryMesh, meshOut));
    assert(meshOut.clamped);
    assert(lastX <= kFollowFarPathLegYd * 0.5f + 0.01f);
    assert(std::fabs(meshOut.x - 100.0f) < 0.01f);
    return 0;
}
