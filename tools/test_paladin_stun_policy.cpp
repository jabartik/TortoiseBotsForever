// Standalone test for runtime/policy/class/PaladinStunPolicy.h.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_paladin_stun_policy.cpp -o /tmp/test_pstun && /tmp/test_pstun

#include "../runtime/policy/class/PaladinStunPolicy.h"

#include <cstdio>
#include <cstdlib>

using namespace TortoiseBots;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

int main()
{
    // Tank at 15 % with one melee mob on him: stun.
    CHECK(PaladinEmergencyStun(15, 60, 50));
    // Healthy: the stun is kept for a cast.
    CHECK(!PaladinEmergencyStun(80, 60, 50));
    // Low health without the mana for it.
    CHECK(!PaladinEmergencyStun(15, 10, 50));
    // The health line itself is not below it.
    CHECK(!PaladinEmergencyStun(50, 60, 50));

    // The threat floor: 15 % of a 1862 bar is 279 mana, and the stun costs 33.
    CHECK(PaladinStunAffordable(312, 1862, 33, 15));
    CHECK(!PaladinStunAffordable(311, 1862, 33, 15));
    CHECK(!PaladinStunAffordable(20, 1862, 33, 0));

    // Every paladin: his own target. A tank: also another enemy casting at a party member.
    CHECK(PaladinStunConsiders(true, false, false));
    CHECK(PaladinStunConsiders(false, true, true));
    CHECK(!PaladinStunConsiders(false, false, true));
    CHECK(!PaladinStunConsiders(false, true, false));

    std::printf("All %d paladin stun checks PASSED!\n", checks);
    return 0;
}
