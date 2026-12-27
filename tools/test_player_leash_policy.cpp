#include "../ai/playerbot/HunterSwitchPolicy.h"
#include "../ai/playerbot/policy/combat/FleeClearIdlePolicy.h"
#include "../ai/playerbot/policy/combat/PlayerLeashPolicy.h"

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
    StandPullIdlePack const sleeper{6.0f, 0.0f, 3.0f, 0.0f};
    std::vector<StandPullWalkPoint> const across{{0.0f, 0.0f, 0.0f}, {12.0f, 0.0f, 0.0f}};
    std::vector<StandPullWalkPoint> const away{{0.0f, 0.0f, 0.0f}, {-12.0f, 0.0f, 0.0f}};
    CHECK(!HunterStepOutPackAllowed(true, 0.0f, 0.0f, across, sleeper));
    CHECK(HunterStepOutPackAllowed(true, 0.0f, 0.0f, away, sleeper));
    CHECK(BlinkBackLineWakes(0.0f, 0.0f, 0.0f, 12.0f, 0.0f, 0.0f, &sleeper, 1));
    CHECK(!BlinkBackLineWakes(0.0f, 0.0f, 0.0f, -12.0f, 0.0f, 0.0f, &sleeper, 1));

    std::vector<ShootingSpotCandidate> choices{{0.0f, true, 10.0f}, {2.0f, true, 8.0f}};
    CHECK(ChooseShootingSpot(choices) == 0);
    choices[1].partySide = true;
    CHECK(ChooseShootingSpot(choices) == 1);
    choices[1].seesTarget = false;
    CHECK(ChooseShootingSpot(choices) == 0);
    choices[0].seesTarget = false;
    CHECK(ChooseShootingSpot(choices) == 1);
    choices[0].seesTarget = true;
    choices[0].refused = true;
    CHECK(ChooseShootingSpot(choices) == 1);
    choices[1].refused = true;
    CHECK(ChooseShootingSpot(choices) == choices.size());

    PlayerLeashHoldNotice notice;
    CHECK(notice.ShouldTell(1, {0.0f, 0.0f, 0.0f}));
    CHECK(!notice.ShouldTell(1, {0.0f, 0.0f, 0.0f}));
    CHECK(!notice.ShouldTell(1, {0.5f, 0.0f, 0.0f}));
    CHECK(notice.ShouldTell(1, {2.0f, 0.0f, 0.0f}));
    CHECK(notice.ShouldTell(2, {2.0f, 0.0f, 0.0f}));
    return 0;
}
