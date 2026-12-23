// Standalone regression test for the warlock demon Grimoire picker (runtime/policy/pet/PetGrimoirePolicy.h): every
// Grimoire row names a spell the demon ladders know at the level the item needs, no spell appears twice, a pick is
// always an unknown, affordable, level-allowed top rank, and the party rows (Seduction, Spell Lock, Devour Magic) go
// before the rest.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_pet_grimoire_policy.cpp -o /tmp/test_pet_grimoire
//   /tmp/test_pet_grimoire

#include "../runtime/policy/pet/PetGrimoirePolicy.h"

#include <cstdio>
#include <cstdlib>
#include <set>

using namespace TortoiseBots;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

static uint64_t Price(uint32_t) { return 1000; }

int main()
{
    std::set<uint32_t> spells, items;
    for (PetGrimoire const& row : PetGrimoires())
    {
        CHECK(spells.insert(row.spellId).second);
        CHECK(items.insert(row.itemId).second);
        CHECK(row.priority <= 2);
    }
    CHECK(PetGrimoireItemIds().size() == PetGrimoires().size());

    // Every row is a spell some demon ladder or single-rank row names, at the level its item needs.
    std::set<uint32_t> ladderIds;
    for (uint32_t id : WarlockPetRankSpellIds())
        ladderIds.insert(id);
    for (PetGrimoire const& row : PetGrimoires())
        CHECK(ladderIds.count(row.spellId));

    // The core's own default spells have no book.
    for (uint32_t core : { 3110u, 3716u, 7814u, 19505u })
        CHECK(!FindPetGrimoireBySpell(core));

    CHECK(FindPetGrimoireBySpell(6358) && FindPetGrimoireBySpell(6358)->itemId == 16379);
    CHECK(FindPetGrimoireBySpell(6358)->minLevel == 26);
    CHECK(FindPetGrimoireByItem(16379) && FindPetGrimoireByItem(16379)->spellId == 6358);
    CHECK(!FindPetGrimoireByItem(6265));

    auto knowsNothing = [](uint32_t) { return false; };

    // Succubus at 24: Soothing Kiss (22) and Lash 28 is out; Seduction (26) is not allowed yet.
    PetGrimoirePick pick = PickPetGrimoire(1863, 24, 24, 100000, knowsNothing, Price);
    CHECK(pick && pick.spellId == 6360);
    // At 26 Seduction comes first, ahead of the cheaper rows.
    pick = PickPetGrimoire(1863, 26, 26, 100000, knowsNothing, Price);
    CHECK(pick && pick.spellId == 6358 && pick.itemId == 16379 && pick.price == 1000);
    // Once Seduction is known the next row is picked.
    pick = PickPetGrimoire(1863, 26, 26, 100000, [](uint32_t s) { return s == 6358; }, Price);
    CHECK(pick && pick.spellId == 6360);
    // The top rank only: a level 36 succubus wants Lash rank 3, never rank 2.
    pick = PickPetGrimoire(1863, 36, 36, 100000, [](uint32_t s) { return s == 6358 || s == 7813; }, Price);
    CHECK(pick && pick.spellId == 7816);
    // A pet above its owner's level cannot ask for a book the owner may not read.
    pick = PickPetGrimoire(1863, 30, 22, 100000, knowsNothing, Price);
    CHECK(pick && pick.spellId == 6360);
    pick = PickPetGrimoire(1863, 30, 21, 100000, knowsNothing, Price);
    CHECK(!pick);

    // Affordability: a quarter of the price stays behind.
    CHECK(!PetGrimoireAffordable(1249, 1000));
    CHECK(PetGrimoireAffordable(1250, 1000));
    CHECK(!PetGrimoireAffordable(100000, 0));
    CHECK(!PickPetGrimoire(1863, 26, 26, 1249, knowsNothing, Price));
    // Nobody selling it (price 0) is never picked.
    CHECK(!PickPetGrimoire(1863, 26, 26, 100000, knowsNothing, [](uint32_t) { return uint64_t(0); }));
    // A cheaper row wins inside one priority.
    pick = PickPetGrimoire(1863, 26, 26, 100000, [](uint32_t s) { return s == 6358; },
        [](uint32_t item) { return uint64_t(item == 16375 ? 500 : 900); });
    CHECK(pick && pick.spellId == 6360);

    // Felhunter at 52 takes Spell Lock 2 before Devour Magic (priority ties break on price, then table order).
    pick = PickPetGrimoire(417, 52, 52, 1000000, knowsNothing,
        [](uint32_t item) { return uint64_t(item == 16389 ? 18000 : 20000); });
    CHECK(pick && pick.spellId == 19647);
    // A demon the module has no ladder for asks for nothing.
    CHECK(!PickPetGrimoire(1234, 60, 60, 1000000, knowsNothing, Price));

    std::printf("test_pet_grimoire_policy: %d checks passed\n", checks);
    return 0;
}
