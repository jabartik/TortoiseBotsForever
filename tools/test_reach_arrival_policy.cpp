#include "../ai/playerbot/policy/combat/ReachArrivalPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::DelayAfterArrival;
using ai::ReachArrivalFacts;

int main()
{
    std::cout << "Starting TortoiseBots reach arrival policy tests...\n";

    ReachArrivalFacts arrived;
    arrived.sameSleep = true;
    arrived.hostileAlive = true;
    arrived.inMelee = true;

    // Asleep 2000 ms on a melee reach, the enemy is here: decide after the reaction delay.
    CHECK(DelayAfterArrival(arrived, 2000, 100) == 100);
    // A sleep already that short is left alone.
    CHECK(DelayAfterArrival(arrived, 100, 100) == 100);
    CHECK(DelayAfterArrival(arrived, 40, 100) == 40);
    std::cout << "  [PASS] arriving ends the walk's sleep\n";

    ReachArrivalFacts f = arrived;
    f.inMelee = false;          // still walking
    CHECK(DelayAfterArrival(f, 2000, 100) == 2000);
    f = arrived;
    f.sameSleep = false;        // a meal, a flee, a leash walk or a cast set a sleep since
    CHECK(DelayAfterArrival(f, 2000, 100) == 2000);
    f = arrived;
    f.hostileAlive = false;     // dead, gone or friendly
    CHECK(DelayAfterArrival(f, 2000, 100) == 2000);
    f = arrived;
    f.casting = true;
    CHECK(DelayAfterArrival(f, 2000, 100) == 2000);
    f = arrived;
    f.waiting = true;           // a scripted wait
    CHECK(DelayAfterArrival(f, 2000, 100) == 2000);
    // A tank held at a stand on "stay" books no reach, so nothing here is its sleep: it sleeps on.
    CHECK(DelayAfterArrival(ReachArrivalFacts(), 2000, 100) == 2000);
    std::cout << "  [PASS] every other sleep is kept\n";

    std::cout << "All reach arrival policy tests passed.\n";
    return 0;
}
