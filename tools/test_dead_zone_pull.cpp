// A run's tank does not back away from a pull target that stands inside his shot's dead zone (Stratholme living step
// 20, 12-24: the body pull's chase kept the bow's distance, he ended 24 yd off in the next pack and the priest died).
#include "../ai/playerbot/policy/pull/DeadZonePullPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::DeadZonePull;
using ai::DeadZonePullFacts;
using ai::DecideDeadZonePull;

static DeadZonePullFacts Beside()
{
    DeadZonePullFacts f;
    f.inRun = true;
    f.tank = true;
    f.tooClose = true;
    f.inSight = true;
    f.distYd = 1.8f; // the live case
    f.meleeYd = 5.0f;
    return f;
}

int main()
{
    CHECK(DecideDeadZonePull(Beside()) == DeadZonePull::Here);

    // Past melee reach but inside the dead zone: toward the target, never away from it.
    DeadZonePullFacts f = Beside();
    f.distYd = 7.0f;
    CHECK(DecideDeadZonePull(f) == DeadZonePull::StepIn);
    f.distYd = 1.8f;
    f.inSight = false;
    CHECK(DecideDeadZonePull(f) == DeadZonePull::StepIn);

    // He never leaves a stand or fight point for it.
    f = Beside();
    f.holdsPoint = true;
    f.distYd = 7.0f;
    CHECK(DecideDeadZonePull(f) == DeadZonePull::Here);
    f.inSight = false;
    CHECK(DecideDeadZonePull(f) == DeadZonePull::Here);

    // Unchanged: outside a run, for anybody but a tank (a hunter keeps his distance), and for a shot that is not blocked
    // by the dead zone.
    f = Beside(); f.inRun = false;    CHECK(DecideDeadZonePull(f) == DeadZonePull::None);
    f = Beside(); f.tank = false;     CHECK(DecideDeadZonePull(f) == DeadZonePull::None);
    f = Beside(); f.tooClose = false; CHECK(DecideDeadZonePull(f) == DeadZonePull::None);

    // Per member: five with one tank, forty with four tanks and ten healers.
    int const sizes[][2] = { { 5, 1 }, { 40, 4 } };
    for (auto const& size : sizes)
    {
        int here = 0;
        for (int i = 0; i < size[0]; ++i)
        {
            f = Beside();
            f.tank = i < size[1];
            here += DecideDeadZonePull(f) == DeadZonePull::Here ? 1 : 0;
        }
        CHECK(here == size[1]);
    }

    std::cout << "PASS test_dead_zone_pull\n";
    return 0;
}
