// Standalone test for the hostile-town guard-name matcher
// (ai/playerbot/policy/travel/TownGuardNamePolicy.h).
//
// The indexer treats a title match as a town guard. The furbolg camps name
// their own camp guard "... Den Watcher"; indexing those as towns made the
// order farm leg refuse the camp's ground (w14 Myraniel/Varcus).
#include "../ai/playerbot/policy/travel/TownGuardNamePolicy.h"

#include <cstdio>

using namespace ai;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

int main()
{
    // Real town guards: the guard bit is missing on these, the name match is
    // what indexes them.
    CHECK(TownGuardNameIsGuardTitle("Guard Clarke"));
    CHECK(TownGuardNameIsGuardTitle("Stormwind City Guard"));
    CHECK(TownGuardNameIsGuardTitle("Watcher Bukouris"));      // Duskwood Night Watch
    CHECK(TownGuardNameIsGuardTitle("Sen'jin Watcher"));
    CHECK(TownGuardNameIsGuardTitle("Deathguard Lundmark"));
    CHECK(TownGuardNameIsGuardTitle("Mountaineer Stormpike"));
    CHECK(TownGuardNameIsGuardTitle("Gardien du village"));     // FR client locale
    CHECK(TownGuardNameIsGuardTitle("Schildwache der Allianz")); // DE client locale

    // Furbolg camp guards: not towns. Every spawn name the DB carries.
    CHECK(!TownGuardNameIsGuardTitle("Deadwood Den Watcher"));
    CHECK(!TownGuardNameIsGuardTitle("Winterfall Den Watcher"));
    CHECK(!TownGuardNameIsGuardTitle("Timbermaw Den Watcher"));
    CHECK(!TownGuardNameIsGuardTitle("Foulweald Den Watcher"));
    CHECK(!TownGuardNameIsGuardTitle("Barkskin Den Watcher"));
    CHECK(!TownGuardNameIsGuardTitle("Thistlefur Den Watcher"));
    CHECK(!TownGuardNameIsGuardTitle("Blackmaw Den Watcher"));

    // No guard title at all: fail open (the faction routing drops monsters).
    CHECK(!TownGuardNameIsGuardTitle("Hive'Zora Waywatcher")); // lowercase w
    CHECK(!TownGuardNameIsGuardTitle("Wolf"));
    CHECK(!TownGuardNameIsGuardTitle(""));
    CHECK(!TownGuardNameIsGuardTitle(nullptr));

    if (failures != 0)
    {
        std::printf("%d TownGuardNamePolicy checks FAILED\n", failures);
        return 1;
    }
    std::printf("All TownGuardNamePolicy tests PASSED!\n");
    return 0;
}
