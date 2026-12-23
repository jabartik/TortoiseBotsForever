// Standalone test for runtime/policy/class/ShadowWordDeathPolicy.h: the shadow
// priest casts Shadow Word: Death by itself only on a target the hit kills, so
// the backlash is never paid, and never below half health.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_shadow_word_death_policy.cpp -o /tmp/test_swd && /tmp/test_swd

#include "../runtime/policy/class/ShadowWordDeathPolicy.h"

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

static ShadowWordDeathInputs Dying()
{
    ShadowWordDeathInputs in;
    in.targetHealth = 400;
    in.leastHit = 450;
    in.selfHealth = 2000;
    in.selfMaxHealth = 2000;
    in.backlashPct = 30;
    return in;
}

int main()
{
    CHECK(ShadowWordDeathFinishes(Dying()));

    ShadowWordDeathInputs in = Dying();
    in.targetHealth = 450;              // exactly the smallest hit
    CHECK(ShadowWordDeathFinishes(in));
    in.targetHealth = 451;              // one point survives: backlash
    CHECK(!ShadowWordDeathFinishes(in));

    in = Dying();
    in.leastHit = 0;                    // damage unknown
    CHECK(!ShadowWordDeathFinishes(in));

    in = Dying();
    in.targetShielded = true;
    CHECK(!ShadowWordDeathFinishes(in));

    in = Dying();
    in.selfHealth = 1000;               // half is not above half
    CHECK(!ShadowWordDeathFinishes(in));
    in.selfHealth = 1001;
    CHECK(ShadowWordDeathFinishes(in));

    in = Dying();
    in.backlashPct = 100;               // a backlash that could kill
    CHECK(!ShadowWordDeathFinishes(in));

    in = Dying();
    in.targetHealth = 0;
    CHECK(!ShadowWordDeathFinishes(in));

    CHECK(ShadowWordDeathLeastHit(1000, 0.1f) >= 949 && ShadowWordDeathLeastHit(1000, 0.1f) <= 950);
    CHECK(ShadowWordDeathLeastHit(1000, -0.1f) == ShadowWordDeathLeastHit(1000, 0.1f));
    CHECK(ShadowWordDeathLeastHit(1000, 0.0f) == 1000);
    CHECK(ShadowWordDeathLeastHit(0, 0.1f) == 0);
    CHECK(ShadowWordDeathLeastHit(-5, 0.1f) == 0);
    CHECK(ShadowWordDeathLeastHit(1000, 2.0f) == 0);

    std::printf("All %d shadow word death checks PASSED!\n", checks);
    return 0;
}
