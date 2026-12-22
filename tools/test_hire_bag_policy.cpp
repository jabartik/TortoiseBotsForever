// Standalone test for the hired companions' bag policy.
//
//   g++ -std=c++17 -Wall -Wextra tools/test_hire_bag_policy.cpp -o /tmp/test_hire_bag_policy

#include "../runtime/policy/hire/HireBagPolicy.h"

#include <cstdio>
#include <cstdlib>

using namespace TortoiseBots::hirebags;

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
    // Only an empty slot takes a bag, and never more than one bag per bag slot over the hire's life.
    CHECK(MayGiveHireBag(0, true));
    CHECK(MayGiveHireBag(3, true));
    CHECK(!MayGiveHireBag(4, true));    // the count is used up: an empty slot stays empty
    CHECK(!MayGiveHireBag(0, false));   // a worn bag, whoever gave it, is never touched

    // Simulate a hire: four bags given, then every bag taken off, sold, given away and the hire relogged.
    unsigned given = 0;
    for (int slot = 0; slot < 4; ++slot)
        if (MayGiveHireBag(given, true))
            ++given;
    CHECK(given == 4);
    for (int refill = 0; refill < 10; ++refill)
        CHECK(!MayGiveHireBag(given, true));   // no fifth bag, however often the slots are emptied

    // The upkeep runs only while provisioning, only for a hire, only with the key on, and once.
    CHECK(HireUpkeepRuns(true, true, true, 0));
    CHECK(!HireUpkeepRuns(false, true, true, 0));    // key off: today's upkeep
    CHECK(!HireUpkeepRuns(true, false, true, 0));    // not a hire: today's upkeep
    CHECK(!HireUpkeepRuns(true, true, false, 0));    // login, level-up, audit: nothing for a hire
    CHECK(!HireUpkeepRuns(true, true, true, 4));     // already given

    std::printf("hire bag policy: %d checks passed\n", checks);
    return 0;
}
