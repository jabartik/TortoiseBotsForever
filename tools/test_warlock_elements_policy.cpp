// Standalone test for runtime/policy/class/WarlockElementsPolicy.h: the
// affliction warlock curses elites with the Elements only for a caster in the
// party, and never over a curse the player chose.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_warlock_elements_policy.cpp -o /tmp/test_wle && /tmp/test_wle

#include "../runtime/policy/class/WarlockElementsPolicy.h"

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
    CHECK(WarlockElementsProfits(8, true, false));      // mage
    CHECK(WarlockElementsProfits(9, true, false));      // a second warlock
    CHECK(WarlockElementsProfits(5, true, false));      // shadow priest
    CHECK(!WarlockElementsProfits(5, true, true));      // healing priest
    CHECK(WarlockElementsProfits(11, true, false));     // balance druid
    CHECK(!WarlockElementsProfits(11, false, false));   // feral druid
    CHECK(WarlockElementsProfits(7, true, false));      // elemental shaman
    CHECK(!WarlockElementsProfits(7, false, false));    // enhancement
    CHECK(!WarlockElementsProfits(1, false, false));    // warrior
    CHECK(!WarlockElementsProfits(2, true, false));     // paladin
    CHECK(!WarlockElementsProfits(3, true, false));     // hunter
    CHECK(!WarlockElementsProfits(4, false, false));    // rogue

    WarlockElementsInputs in;
    in.eliteTarget = true;
    in.casterInParty = true;
    CHECK(WarlockElementsByItself(in));

    in.curseSlotChosen = true;
    CHECK(!WarlockElementsByItself(in));
    in.curseSlotChosen = false;

    in.ownCurseOnTarget = true;
    CHECK(!WarlockElementsByItself(in));
    in.ownCurseOnTarget = false;

    in.eliteTarget = false;
    CHECK(!WarlockElementsByItself(in));
    in.eliteTarget = true;

    in.casterInParty = false;
    CHECK(!WarlockElementsByItself(in));

    std::printf("All %d warlock elements checks PASSED!\n", checks);
    return 0;
}
