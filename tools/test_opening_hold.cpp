#include "../runtime/IdleClearPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

int main()
{
    using ai::OpeningHold;
    // The incoming pack is still beyond the tank and the player.
    CHECK(OpeningHold(10.f, 11.f, 14.f, 10.f, false, 1000));
    // The party is above the target. The sleeper is near the target below.
    CHECK(OpeningHold(24.f, 24.f, 13.f, 10.f, false, 1200));
    CHECK(!OpeningHold(24.f, 24.f, 13.f, 10.f, true, 1200));
    // A single melee hit ends the hold even after three seconds without another hit.
    CHECK(!OpeningHold(24.f, 24.f, 13.f, 10.f, true, 4400));
    // A different target uses the original pull's age, even on its first damage at five seconds.
    CHECK(OpeningHold(12.f, 13.f, 11.f, 10.f, false, 5000));
    CHECK(!OpeningHold(12.f, 13.f, 11.f, 10.f, false, 6000));
    CHECK(OpeningHold(10.f, 11.f, 15.f, 10.f, false, 5999));
    CHECK(!OpeningHold(10.f, 11.f, 15.f, 10.f, false, 6000));
    CHECK(!OpeningHold(8.f, 11.f, 14.f, 10.f, false, 1000));
    CHECK(!OpeningHold(10.f, 8.f, 14.f, 10.f, false, 1000));
    CHECK(!OpeningHold(10.f, 11.f, 0.f, 0.f, false, 1000));
    // A sleeper next to the bot is still too far from the enemy.
    CHECK(!OpeningHold(24.f, 24.f, 23.f, 10.f, false, 1200));
}
