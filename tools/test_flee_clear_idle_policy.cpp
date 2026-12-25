// Standalone check for ai/playerbot/policy/combat/FleeClearIdlePolicy.h (TortoiseBots.Run.HoldClearOfIdle flee and blink back).
#include "../ai/playerbot/policy/combat/FleeClearIdlePolicy.h"
#include "../ai/playerbot/policy/combat/BlinkIdleGuardPolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

int main()
{
    // The first way the guard did not refuse is taken; none when all are refused.
    {
        bool const firstRefused[3] = { true, false, false };
        CHECK(IdleClearFirstAllowed(firstRefused, 3) == 1);
        bool const secondRefused[3] = { false, true, false };
        CHECK(IdleClearFirstAllowed(secondRefused, 3) == 0);
        bool const allRefused[3] = { true, true, true };
        CHECK(IdleClearFirstAllowed(allRefused, 3) == -1);
        bool const allClear[2] = { false, false };
        CHECK(IdleClearFirstAllowed(allClear, 2) == 0);
        CHECK(IdleClearFirstAllowed(nullptr, 0) == -1);
    }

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

    // Blink back tries straight away from the target, then 45, -45 and 90 degrees off.
    {
        float offsets[kBlinkBackDirectionCount];
        BlinkBackDirectionOffsets(offsets);
        CHECK(offsets[0] == 0.0f);
        CHECK(std::fabs(offsets[1] - float(M_PI) / 4.0f) < 0.001f);
        CHECK(std::fabs(offsets[2] + float(M_PI) / 4.0f) < 0.001f);
        CHECK(std::fabs(offsets[3] - float(M_PI) / 2.0f) < 0.001f);
    }

    // The landing must be at least 5 yd farther from the target than the mage stands now.
    {
        CHECK(BlinkBackAwayEnough(0.0f, 0.0f, 0.0f, 10.0f, 0.0f, 0.0f, -20.0f, 0.0f, 0.0f));  // 30 vs 10
        CHECK(BlinkBackAwayEnough(0.0f, 0.0f, 0.0f, 10.0f, 0.0f, 0.0f, 25.0f, 0.0f, 0.0f));   // 15 vs 10: exactly +5
        CHECK(!BlinkBackAwayEnough(0.0f, 0.0f, 0.0f, 10.0f, 0.0f, 0.0f, 24.0f, 0.0f, 0.0f));  // 14: only +4
        CHECK(!BlinkBackAwayEnough(0.0f, 0.0f, 0.0f, 10.0f, 0.0f, 0.0f, 9.0f, 0.0f, 0.0f));   // 1: closer than now
    }

    // Blink with 1 of 4 directions free: three landings sit in a pack, the 90-degree one is clear.
    {
        float const bx = 0.0f, by = 0.0f, bz = 0.0f;
        float const tx = 10.0f, ty = 0.0f, tz = 0.0f;
        float const away = std::atan2(ty - by, tx - bx) + float(M_PI);
        float offsets[kBlinkBackDirectionCount];
        BlinkBackDirectionOffsets(offsets);
        float lx[kBlinkBackDirectionCount], ly[kBlinkBackDirectionCount], lz[kBlinkBackDirectionCount];
        for (int i = 0; i < kBlinkBackDirectionCount; ++i)
            BlinkIdleLandingPoint(bx, by, away + offsets[i], 20.0f, 0.0f, lx[i], ly[i], lz[i]);
        std::vector<StandPullIdlePack> const packs{
            StandPullIdlePack{lx[0], ly[0], 3.0f, 0.0f},
            StandPullIdlePack{lx[1], ly[1], 3.0f, 0.0f},
            StandPullIdlePack{lx[2], ly[2], 3.0f, 0.0f},
        };
        bool refused[kBlinkBackDirectionCount] = {};
        for (int i = 0; i < kBlinkBackDirectionCount; ++i)
            refused[i] = !BlinkBackAwayEnough(bx, by, bz, tx, ty, tz, lx[i], ly[i], lz[i]) ||
                BlinkBackLineWakes(bx, by, bz, lx[i], ly[i], lz[i], packs.data(), packs.size());
        int const chosen = IdleClearFirstAllowed(refused, kBlinkBackDirectionCount);
        CHECK(chosen == 3);
        // And the other half of the table: the straight landing free, all three turns blocked.
        std::vector<StandPullIdlePack> const turns{
            StandPullIdlePack{lx[1], ly[1], 3.0f, 0.0f},
            StandPullIdlePack{lx[2], ly[2], 3.0f, 0.0f},
            StandPullIdlePack{lx[3], ly[3], 3.0f, 0.0f},
        };
        for (int i = 0; i < kBlinkBackDirectionCount; ++i)
            refused[i] = !BlinkBackAwayEnough(bx, by, bz, tx, ty, tz, lx[i], ly[i], lz[i]) ||
                BlinkBackLineWakes(bx, by, bz, lx[i], ly[i], lz[i], turns.data(), turns.size());
        CHECK(IdleClearFirstAllowed(refused, kBlinkBackDirectionCount) == 0);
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
    return 0;
}
