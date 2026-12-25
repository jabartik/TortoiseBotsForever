// The Tactical Mastery count of the warrior stance rows on Forever (#210).

#include "../ai/playerbot/WarriorWwStancePolicy.h"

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
    CHECK(WARRIOR_TACTICAL_MASTERY_BASELINE == 1310185);

    // A damage dealer counts what the two auras keep, whatever the rank spells say.
    CHECK(StanceSwapRank(0, 10, false, false) == 2); // baseline only: 10 rage
    CHECK(StanceSwapRank(1, 15, false, false) == 3); // + talent rank 1
    CHECK(StanceSwapRank(1, 25, false, false) == 5); // + talent rank 3
    CHECK(StanceSwapRank(1, 40, false, false) == 5); // never past the five steps
    CHECK(StanceSwapRank(0, 0, false, false) == 0);  // below 14 without the talent
    CHECK(StanceSwapRank(1, -5, false, false) == 0);

    // Pummel costs 10: the rank spells alone (0 here) never pay it, the baseline aura does.
    CHECK(!ShouldPummelStanceDance(true, false, 30, 0, true));
    CHECK(ShouldPummelStanceDance(true, false, 30, StanceSwapRank(0, 10, false, false), true));

    // A tank keeps the old count with the key off, and the real one with it on.
    CHECK(StanceSwapRank(0, 10, true, false) == 0);
    CHECK(StanceSwapRank(1, 25, true, false) == 1);
    CHECK(StanceSwapRank(0, 10, true, true) == 2);
    CHECK(StanceSwapRank(1, 25, true, true) == 5);
    CHECK(!ShouldMockingBlow(true, true, false, true, true, RageAfterStanceSwap(false, 30, StanceSwapRank(1, 25, true, false))));
    CHECK(ShouldMockingBlow(true, true, false, true, true, RageAfterStanceSwap(false, 30, StanceSwapRank(1, 25, true, true))));

    std::cout << "warrior tactical mastery policy: PASS\n";
    return 0;
}
