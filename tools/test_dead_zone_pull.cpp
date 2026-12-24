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
    f.inMelee = true; // the live case: 1.8 yd off
    f.stepClear = true;
    return f;
}

int main()
{
    CHECK(DecideDeadZonePull(Beside()) == DeadZonePull::Here);

    // "Here" only in melee reach and in sight, at a stand too: else nothing is hit and the pull must not count as opened.
    DeadZonePullFacts f = Beside();
    f.inMelee = false;
    CHECK(DecideDeadZonePull(f) == DeadZonePull::StepIn);
    f.holdsPoint = true;
    f.stepFromPointYd = 7.0f;
    CHECK(DecideDeadZonePull(f) == DeadZonePull::StepIn);
    f.inMelee = true;
    f.inSight = false;
    CHECK(DecideDeadZonePull(f) == DeadZonePull::StepIn);

    // Never more than 10 yd from the stand or fight point, never into another sleeping pack: the pull is cancelled.
    f.stepFromPointYd = 10.5f;
    CHECK(DecideDeadZonePull(f) == DeadZonePull::Cancel);
    f.holdsPoint = false;
    CHECK(DecideDeadZonePull(f) == DeadZonePull::StepIn); // no point to stay near
    f.stepClear = false;
    CHECK(DecideDeadZonePull(f) == DeadZonePull::Cancel);

    // The step ends beside the target, on the tank's side of it.
    float x = 0.0f, y = 0.0f;
    ai::DeadZoneStepPoint(0.0f, 0.0f, 7.0f, 0.0f, x, y);
    CHECK(x == 7.0f - ai::kDeadZoneStepShortYd && y == 0.0f);
    ai::DeadZoneStepPoint(6.5f, 0.0f, 7.0f, 0.0f, x, y);
    CHECK(x == 6.5f && y == 0.0f); // nearer already: he stays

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
