// Standalone check for ai/playerbot/policy/class/DruidRotationPolicy.h:
//   g++ -std=c++17 -Wall -Wextra -I. tools/test_druid_rotation_policy.cpp -o /tmp/t && /tmp/t
#include "../ai/playerbot/policy/class/DruidRotationPolicy.h"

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
    CHECK(!ShoutCoversRoar(0, -131));    // no shout
    CHECK(ShoutCoversRoar(-141, -131));  // a stronger shout: the roar would not stick
    CHECK(ShoutCoversRoar(-131, -131));  // an equal one: nothing to gain
    CHECK(!ShoutCoversRoar(-36, -131));  // a weaker shout does not hold the roar back

    CHECK(ShouldTimedBite(false, 0, 35));
    CHECK(ShouldTimedBite(true, 4000, 60));
    CHECK(!ShouldTimedBite(true, 3999, 100));
    CHECK(!ShouldTimedBite(true, 12000, 59));

    CHECK(ShouldShiftForEnergy(0));
    CHECK(ShouldShiftForEnergy(50));
    CHECK(!ShouldShiftForEnergy(51));

    std::cout << "druid rotation policy tests passed\n";
    return 0;
}
