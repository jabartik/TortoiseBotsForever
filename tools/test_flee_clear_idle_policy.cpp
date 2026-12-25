// Standalone check for ai/playerbot/policy/combat/FleeClearIdlePolicy.h (TortoiseBots.Run.HoldClearOfIdle flee and blink back).
#include "../ai/playerbot/policy/combat/FleeClearIdlePolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

int main()
{
    // Every way refused: no new flee order for 2 s.
    {
        CHECK(!FleeClearBackedOff(0, 5000));
        CHECK(FleeClearBackedOff(1000, 1000));
        CHECK(FleeClearBackedOff(1000, 2999));
        CHECK(!FleeClearBackedOff(1000, 3000));
        CHECK(FleeClearBackedOff(0xFFFFFF00u, 0x00000100u)); // wraparound: 512 ms
        CHECK(FleeClearBackedOff(0xFFFFFF00u, 0x00000600u)); // wraparound: 1792 ms
        CHECK(!FleeClearBackedOff(0xFFFFFF00u, 0x00000800u)); // wraparound: 2304 ms
    }

    // The straight line wakes a pack the landing point itself is clear of; a pack away from it does not.
    {
        StandPullIdlePack const onLine[1] = { StandPullIdlePack{-10.0f, 0.0f, 3.0f, 0.0f} };
        CHECK(BlinkBackLineWakes(0.0f, 0.0f, 0.0f, -20.0f, 0.0f, 0.0f, onLine, 1));
        StandPullIdlePack const far[1] = { StandPullIdlePack{-10.0f, 20.0f, 3.0f, 0.0f} };
        CHECK(!BlinkBackLineWakes(0.0f, 0.0f, 0.0f, -20.0f, 0.0f, 0.0f, far, 1));
        StandPullIdlePack const onLanding[1] = { StandPullIdlePack{-20.0f, 0.0f, 3.0f, 0.0f} };
        CHECK(BlinkBackLineWakes(0.0f, 0.0f, 0.0f, -20.0f, 0.0f, 0.0f, onLanding, 1));
        CHECK(!BlinkBackLineWakes(0.0f, 0.0f, 0.0f, -20.0f, 0.0f, 0.0f, nullptr, 0));
    }

    // The landing test honours the pack's height gap (floorYd): a pack on another floor does not wake a landing below it.
    {
        StandPullIdlePack const otherFloor[1] = { StandPullIdlePack{-22.0f, 0.0f, 15.0f, 10.0f, 0, 5.0f} };
        CHECK(!BlinkBackLineWakes(0.0f, 0.0f, 0.0f, -20.0f, 0.0f, 0.0f, otherFloor, 1));
        StandPullIdlePack const sameFloor[1] = { StandPullIdlePack{-22.0f, 0.0f, 15.0f, 4.0f, 0, 5.0f} };
        CHECK(BlinkBackLineWakes(0.0f, 0.0f, 0.0f, -20.0f, 0.0f, 0.0f, sameFloor, 1));
    }
    return 0;
}
