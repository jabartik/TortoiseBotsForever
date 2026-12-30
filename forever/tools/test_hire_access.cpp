// Raid entry for hired companions (forever/src/host/hire/TbHireAccessPure.h): what the hirer must hold, what a companion
// is given, and which raid a hire outside or inside is judged against. Build and run from the module root:
//   g++ -std=c++17 -O1 -Wall -Wextra -Iforever/src forever/tools/test_hire_access.cpp -o /tmp/x && /tmp/x
#include "host/hire/TbHireAccessPure.h"

#include <cstdio>

using namespace TortoiseBots::hire;

static int checks = 0, failures = 0;
#define CHECK(condition) do { ++checks; if (!(condition)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, #condition); } } while (0)

int main()
{
    AccessNeed const onyxia{ 16309, 0, 0, 0, 0 };
    AccessNeed const bwl{ 0, 0, 7761, 7761, 0 };
    AccessNeed const split{ 0, 0, 11, 22, 0 };
    AccessHeld held;
    held.quest = held.achievement = true;   // nothing of either asked

    // The amulet: without it the hirer does not meet the row and a companion gets nothing.
    CHECK(!MeetsAccess(onyxia, held) && GrantFor(onyxia, held, true).item == 0);
    held.item = true;
    CHECK(MeetsAccess(onyxia, held) && GrantFor(onyxia, held, true).item == 16309 && GrantFor(onyxia, held, true).quest == 0);

    // The quest attunement.
    AccessHeld none;
    none.achievement = true;
    CHECK(!MeetsAccess(bwl, none) && GrantFor(bwl, none, false).quest == 0);
    none.quest = true;
    CHECK(MeetsAccess(bwl, none) && GrantFor(bwl, none, false).quest == 7761 && GrantFor(bwl, none, false).item == 0);
    // A companion of the other team gets its own team's quest.
    CHECK(GrantFor(split, none, true).quest == 11 && GrantFor(split, none, false).quest == 22);

    // Two key items: either does; the one held is the one given. A row with only a second item needs it.
    AccessNeed const either{ 1, 2, 0, 0, 0 };
    AccessHeld second;
    second.item2 = second.quest = second.achievement = true;
    CHECK(MeetsAccess(either, second) && GrantFor(either, second, true).item == 2);
    CHECK(!MeetsAccess(AccessNeed{ 0, 2, 0, 0, 0 }, held));

    // An achievement the leader lacks refuses; there is nothing to hand a companion for it.
    AccessNeed const feat{ 0, 0, 0, 0, 5 };
    AccessHeld lacking;
    lacking.quest = true;
    CHECK(!MeetsAccess(feat, lacking));

    // Outside a raid the preset names it; inside, the raid the hirer stands in is the one judged.
    CHECK(RaidHireMap(false, 0, "bwl") == 469 && RaidHireMap(false, 0, "onyxia") == 249 && RaidHireMap(false, 1, "naxx") == 533);
    CHECK(RaidHireMap(false, 0, "3t") == 0 && RaidHireMap(false, 0, "myraid") == 0);
    CHECK(RaidHireMap(true, 469, "mc") == 469 && RaidHireMap(true, 409, "bwl") == 409 && RaidHireMap(true, 533, "3t") == 533);

    if (failures)
    {
        std::printf("FAIL: %d checks, %d failures\n", checks, failures);
        return 1;
    }
    std::printf("ok: %d checks, 0 failures\n", checks);
    return 0;
}
