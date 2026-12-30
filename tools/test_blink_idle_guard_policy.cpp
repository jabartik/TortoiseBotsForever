// Standalone check for ai/playerbot/policy/combat/BlinkIdleGuardPolicy.h (TortoiseBots.Run.BlinkIdleGuard):
//   g++ -std=c++17 -O0 -I. -Iruntime tools/test_blink_idle_guard_policy.cpp -o /tmp/test_blink_idle_guard_policy && /tmp/test_blink_idle_guard_policy
#include "../ai/playerbot/policy/combat/BlinkIdleGuardPolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

namespace
{
StandPullIdlePack Pack(float x, float y, float radius, float z = 0.0f)
{
    return StandPullIdlePack{x, y, radius, z};
}
}

int main()
{
    std::cout << "Starting TortoiseBots Blink idle-guard tests...\n";

    // The landing point is 20 yd along the facing, at the ground height given.
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        BlinkIdleLandingPoint(100.0f, 200.0f, 0.0f, 20.0f, -12.5f, x, y, z);
        CHECK(std::fabs(x - 120.0f) < 0.001f && std::fabs(y - 200.0f) < 0.001f && z == -12.5f);
        BlinkIdleLandingPoint(100.0f, 200.0f, float(M_PI) * 0.5f, 20.0f, 3.0f, x, y, z);
        CHECK(std::fabs(x - 100.0f) < 0.001f && std::fabs(y - 220.0f) < 0.001f && z == 3.0f);
        // The reported Scholomance jump south (261.3 70.9 -> 260.4 90.9) lands 20 yd along the facing.
        BlinkIdleLandingPoint(261.3f, 70.9f, float(M_PI) * 1.5f, 20.0f, 8.0f, x, y, z);
        CHECK(std::fabs(x - 261.3f) < 0.01f && std::fabs(y - 50.9f) < 0.01f);
    }

    // A landing inside or on an idle pack's wake range is not clear; one past it is.
    {
        StandPullIdlePack const packs[1] = {Pack(25.0f, 0.0f, 10.0f)};
        CHECK(!BlinkIdleLandingClear(20.0f, 0.0f, 0.0f, packs, 1));     // 5 yd from the pack, inside its 10 yd range
        CHECK(!BlinkIdleLandingClear(15.0f, 0.0f, 0.0f, packs, 1));     // on the range edge counts as inside
        CHECK(BlinkIdleLandingClear(9.9f, 0.0f, 0.0f, packs, 1));       // 15.1 yd away
        CHECK(BlinkIdleLandingClear(60.0f, 0.0f, 0.0f, packs, 1));      // far past it
    }

    // Every idle pack in the read is asked, not only the first or nearest.
    {
        StandPullIdlePack const packs[3] = {
            Pack(100.0f, 100.0f, 10.0f), Pack(-100.0f, -100.0f, 10.0f), Pack(26.0f, 0.0f, 10.0f)};
        CHECK(!BlinkIdleLandingClear(20.0f, 0.0f, 0.0f, packs, 3));
        StandPullIdlePack const clear[3] = {
            Pack(100.0f, 100.0f, 10.0f), Pack(-100.0f, -100.0f, 10.0f), Pack(36.0f, 0.0f, 10.0f)};
        CHECK(BlinkIdleLandingClear(20.0f, 0.0f, 0.0f, clear, 3));
    }

    // The clearance is measured in 3D like the core's waking reach: a ledge above or below the pack can clear it.
    {
        StandPullIdlePack const packs[1] = {Pack(29.0f, 0.0f, 10.0f)};
        CHECK(!BlinkIdleLandingClear(20.0f, 0.0f, 0.0f, packs, 1));     // 9 yd on the level: blocked
        CHECK(!BlinkIdleLandingClear(20.0f, 0.0f, 3.0f, packs, 1));     // sqrt(81 + 9) = 9.49 yd: still inside
        CHECK(BlinkIdleLandingClear(20.0f, 0.0f, 12.0f, packs, 1));     // 15 yd in 3D: clear
    }

    // A pack with no waking range (radius 0) vetoes nothing; an empty read is clear.
    {
        StandPullIdlePack const zero[1] = {Pack(20.0f, 0.0f, 0.0f)};
        CHECK(BlinkIdleLandingClear(20.0f, 0.0f, 0.0f, zero, 1));
        CHECK(BlinkIdleLandingClear(20.0f, 0.0f, 0.0f, nullptr, 0));
    }

    std::cout << "All Blink idle-guard tests passed.\n";
    return 0;
}
