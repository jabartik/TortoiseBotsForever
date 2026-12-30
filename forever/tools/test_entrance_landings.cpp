// The host's entrance choice (forever/src/host/TbEntrancePure.h), core-free.
//   g++ -std=c++17 -Wall -Wextra -I forever/src forever/tools/test_entrance_landings.cpp -o /tmp/t && /tmp/t
#include "host/TbEntrancePure.h"

#include <cstdio>

namespace E = TortoiseBots::entrance;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL line %d (map %u): %s\n", __LINE__, map, #cond); ++failures; } } while (0)

int main()
{
    struct Case { unsigned map, row; };
    Case const cases[] = { { 2959, 1104130 }, { 2970, 1104120 }, { 2974, 1104126 }, { 2994, 1104124 },
        { 2999, 1104100 }, { 3001, 1104128 }, { 3039, 1104122 }, { 3065, 1104102 } };
    for (Case const& c : cases)
    {
        unsigned const map = c.map;
        int asked = 0;
        auto none = [&asked]() -> unsigned { ++asked; return 0; };
        // The core's data has no entrance: the table answers.
        CHECK(E::SafeLocFor(map, 0, none) == c.row);
        CHECK(asked == 1);
        // The core's data has one: it is used, the table is not.
        CHECK(E::SafeLocFor(map, 0, []() -> unsigned { return 7001; }) == 7001);
        // The entry's own trigger comes before both.
        asked = 0;
        CHECK(E::SafeLocFor(map, 7002, none) == 7002);
        CHECK(asked == 0);
    }
    // Every row of the table is one of the cases above, once.
    unsigned map = 0;
    CHECK(sizeof E::kLandings / sizeof E::kLandings[0] == sizeof cases / sizeof cases[0]);
    // A map that is not listed and has no core entrance keeps none (Ragefire Chasm and the rest work from the core's data).
    map = 389;
    CHECK(E::SafeLocFor(map, 0, []() -> unsigned { return 0; }) == 0);
    CHECK(E::LandingOf(map) == 0);

    if (failures)
        return 1;
    std::printf("RESULT: PASS (test_entrance_landings)\n");
    return 0;
}
