// Standalone test for runtime/policy/class/WarlockElementsPolicy.h: the
// affliction warlock curses a boss with the Elements only while it is above 60 %
// health, he is above 30 % mana and a caster in the party profits, and never
// over a curse the player chose. Below level 30 only a mage profits.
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

static WarlockElementsInputs Boss()
{
    WarlockElementsInputs in;
    in.bossTarget = true;
    in.targetHealthPct = 100.0f;
    in.ownManaPct = 100;
    in.casterInParty = true;
    return in;
}

int main()
{
    // From level 30 every magic damage dealer profits.
    CHECK(WarlockElementsProfits(8, true, false, 30));      // mage
    CHECK(WarlockElementsProfits(9, true, false, 30));      // a second warlock
    CHECK(WarlockElementsProfits(5, true, false, 30));      // shadow priest
    CHECK(!WarlockElementsProfits(5, true, true, 30));      // healing priest
    CHECK(WarlockElementsProfits(11, true, false, 30));     // balance druid
    CHECK(!WarlockElementsProfits(11, false, false, 30));   // feral druid
    CHECK(WarlockElementsProfits(7, true, false, 30));      // elemental shaman
    CHECK(!WarlockElementsProfits(7, false, false, 30));    // enhancement
    CHECK(!WarlockElementsProfits(1, false, false, 60));    // warrior
    CHECK(!WarlockElementsProfits(2, true, false, 60));     // paladin
    CHECK(!WarlockElementsProfits(3, true, false, 60));     // hunter
    CHECK(!WarlockElementsProfits(4, false, false, 60));    // rogue

    // Below 30 the first rank helps fire and frost only: a mage alone.
    CHECK(WarlockElementsProfits(8, true, false, 29));
    CHECK(!WarlockElementsProfits(9, true, false, 29));
    CHECK(!WarlockElementsProfits(5, true, false, 29));
    CHECK(!WarlockElementsProfits(11, true, false, 29));
    CHECK(!WarlockElementsProfits(7, true, false, 29));

    CHECK(WarlockElementsByItself(Boss()));

    WarlockElementsInputs in = Boss();
    in.targetHealthPct = 60.0f;             // 60 % is not above 60 %
    CHECK(!WarlockElementsByItself(in));
    in.targetHealthPct = 60.5f;
    CHECK(WarlockElementsByItself(in));
    in.targetHealthPct = 5.0f;
    CHECK(!WarlockElementsByItself(in));

    in = Boss();
    in.ownManaPct = 30;                     // 30 % is not above 30 %
    CHECK(!WarlockElementsByItself(in));
    in.ownManaPct = 31;
    CHECK(WarlockElementsByItself(in));

    in = Boss(); in.bossTarget = false;       CHECK(!WarlockElementsByItself(in));
    in = Boss(); in.curseSlotChosen = true;   CHECK(!WarlockElementsByItself(in));
    in = Boss(); in.ownCurseOnTarget = true;  CHECK(!WarlockElementsByItself(in));
    in = Boss(); in.casterInParty = false;    CHECK(!WarlockElementsByItself(in));

    std::printf("All %d warlock elements checks PASSED!\n", checks);
    return 0;
}
