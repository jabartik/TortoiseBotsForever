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
    // Tank at 15 % with one melee mob on him (no cast): stun.
    CHECK(PaladinKeptStunFires(false, 15, 60, 50));
    // Healthy and no cast: the stun is kept.
    CHECK(!PaladinKeptStunFires(false, 80, 60, 50));
    // A cast: stun, whatever the health.
    CHECK(PaladinKeptStunFires(true, 100, 5, 50));
    // Low health without the mana for it.
    CHECK(!PaladinKeptStunFires(false, 15, 10, 50));
    // The health line itself is not below it.
    CHECK(!PaladinKeptStunFires(false, 50, 60, 50));

    std::printf("All %d paladin stun checks PASSED!\n", checks);
    return 0;
}
