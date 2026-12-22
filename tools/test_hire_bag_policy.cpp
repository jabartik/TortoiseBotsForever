// Standalone test for the hired companions' bag policy.
//
//   g++ -std=c++17 -Wall -Wextra tools/test_hire_bag_policy.cpp -o /tmp/test_hire_bag_policy

#include "../runtime/PoolBagPolicy.h"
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

    // A hunter: three normal bags before the gear, the fourth slot for the quiver or pouch after it; others fill four.
    CHECK(HireBagsThisPass(true, false) == 3);
    CHECK(HireBagsThisPass(true, true) == 4);
    CHECK(HireBagsThisPass(false, false) == 4);
    unsigned hunterGiven = 0;
    for (int slot = 0; slot < 4; ++slot)
        if (hunterGiven < HireBagsThisPass(true, false) && MayGiveHireBag(hunterGiven, true))
            ++hunterGiven;
    CHECK(hunterGiven == 3);
    for (int slot = 0; slot < 4; ++slot)
        if (hunterGiven < HireBagsThisPass(true, true) && MayGiveHireBag(hunterGiven, true))
            ++hunterGiven;
    CHECK(hunterGiven == 4);                   // the quiver counts towards the four, never a fifth

    // The fourth slot of a hunter follows dev's own choice: a bow a quiver, a gun a pouch, no weapon yet the loaded ammo.
    namespace pb = TortoiseBots::poolbags;
    CHECK(pb::WantedAmmoBagKind(true, pb::kWeaponSubclassBow, false, 0) == pb::AmmoBagKind::Quiver);
    CHECK(pb::WantedAmmoBagKind(true, pb::kWeaponSubclassGun, false, 0) == pb::AmmoBagKind::Pouch);
    CHECK(pb::WantedAmmoBagKind(false, 0, false, 0) == pb::AmmoBagKind::None);

    // Starter ammo bag (initial provisioning). Dwarf: starter pouch, bow kit -> a quiver is wanted, the pouch is the wrong kind.
    pb::Candidate quiver16{ 1, 16, 0, 1, 1, std::uint8_t(pb::kQuiverSubclass) };
    CHECK(pb::AmmoBagIsUpgrade(pb::kAmmoPouchSubclass, 6, 1, 1, quiver16));        // wrong kind
    CHECK(DecideStarterAmmo(true, true, true, true, false) == StarterAmmo::Replace);
    // A matching starter quiver at level 60: six slots against the pick -> replaced when larger; the same size stays.
    CHECK(pb::AmmoBagIsUpgrade(pb::kQuiverSubclass, 6, 1, 1, quiver16));
    CHECK(!pb::AmmoBagIsUpgrade(pb::kQuiverSubclass, 16, 1, 1, quiver16));
    CHECK(DecideStarterAmmo(true, true, false, true, true) == StarterAmmo::Keep);
    // Ammunition that does not fit: the right kind stays with its bag; ammunition the weapon cannot use may go.
    CHECK(DecideStarterAmmo(true, true, true, false, true) == StarterAmmo::Keep);
    CHECK(DecideStarterAmmo(true, true, true, false, false) == StarterAmmo::Replace);
    CHECK(!MayDropStarterAmmo(true));
    CHECK(MayDropStarterAmmo(false));
    // No weapon, or no suitable bag for the level: the starter bag stays.
    CHECK(DecideStarterAmmo(false, true, true, true, false) == StarterAmmo::Keep);
    CHECK(DecideStarterAmmo(true, false, true, true, false) == StarterAmmo::Keep);

    // The gear audit swaps no bag of a hire with the key on; every other bot and the key off are as before.
    CHECK(!AuditMaySwapBag(true, true));
    CHECK(AuditMaySwapBag(false, true));
    CHECK(AuditMaySwapBag(true, false));

    // Default deny at the exit. Only a RECEIVED item that is not a stocked entry may leave a hire; pool bots and alts are not asked.
    //                         hired  received stock  conjured
    CHECK(!HireItemMayLeave(true,  false,  false, false));   // a bag, armour or refit/.autogear piece we gave
    CHECK(!HireItemMayLeave(true,  false,  true,  false));   // an arrow topped up from one the player handed over
    CHECK(!HireItemMayLeave(true,  true,   true,  false));   // handed over, but a stocked entry: stacks merge
    CHECK(HireItemMayLeave(true,   true,   false, false));   // an item the player handed over: sale and return
    CHECK(HireItemMayLeave(true,   true,   false, false));   // a looted grey item: received by loot
    CHECK(!HireItemMayLeave(true,  false,  false, false));   // after a split or swap the new stack is not in the set
    CHECK(HireItemMayLeave(true,   false,  true,  true));    // what he conjures himself may be shared
    CHECK(HireItemMayLeave(false,  false,  false, false));   // pool bot, alt: never asked
    CHECK(HireItemMayLeave(false,  true,   true,  false));

    // Mail: only an item a PLAYER mailed counts as received; system, auction and own mail do not.
    CHECK(MailItemReceived(true, false, false, false));
    CHECK(!MailItemReceived(true, true, false, false));      // system / GM stationery
    CHECK(!MailItemReceived(true, false, true, false));      // auction
    CHECK(!MailItemReceived(true, false, false, true));      // the hire's own mailbox (replaced gear)
    CHECK(!MailItemReceived(false, false, false, false));    // not a normal mail

    // The upkeep runs only while provisioning, only for a hire, only with the key on, and once.
    CHECK(HireUpkeepRuns(true, true, true, 0));
    CHECK(!HireUpkeepRuns(false, true, true, 0));    // key off: today's upkeep
    CHECK(!HireUpkeepRuns(true, false, true, 0));    // not a hire: today's upkeep
    CHECK(!HireUpkeepRuns(true, true, false, 0));    // login, level-up, audit: nothing for a hire
    CHECK(!HireUpkeepRuns(true, true, true, 4));     // already given

    std::printf("hire bag policy: %d checks passed\n", checks);
    return 0;
}
