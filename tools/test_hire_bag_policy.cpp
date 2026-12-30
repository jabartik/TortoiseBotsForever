// Standalone test for the hired companions' bag policy.
//
//   g++ -std=c++17 -Wall -Wextra -I. tools/test_hire_bag_policy.cpp -o /tmp/test_hire_bag_policy

#include "../runtime/PoolBagPolicy.h"
#include "../runtime/policy/hire/HireBagPolicy.h"
#include "../runtime/policy/hire/HireStockPolicy.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace TortoiseBots::hirebags;
namespace fk = TortoiseBots::fieldkit;
namespace hs = TortoiseBots::hirestock;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

#define CHECK_ENTRY(id) CHECK(hs::IsStockEntry(id) && !MayLeaveReceived(id))

// A hire's exit answer for an item of this entry, as the host asks it: stock is the entry list, the item was received
// (handed over, traded in, mailed, looted) and was not conjured by the hire.
static bool MayLeaveReceived(std::uint32_t entry)
{
    return HireItemMayLeave(true, true, hs::IsStockEntry(entry), false);
}

template <typename Row, std::size_t N>
static void EveryRowIsStock(Row const (&rows)[N])
{
    for (Row const& row : rows)
    {
        CHECK_ENTRY(row.itemId);
    }
}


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


    // One list of what we stock, over the entry. A stack a player traded in is topped up by the refill, so no stock entry
    // leaves, received or not. Every row of every table the refills read must be in it.
    EveryRowIsStock(fk::kReagents);
    EveryRowIsStock(fk::kHealingPotions);
    EveryRowIsStock(fk::kManaPotions);
    EveryRowIsStock(fk::kBandages);
    EveryRowIsStock(fk::kThrown);
    EveryRowIsStock(fk::kWizardOils);
    EveryRowIsStock(fk::kManaOils);
    EveryRowIsStock(fk::kSharpeningStones);
    EveryRowIsStock(fk::kWeightstones);
    EveryRowIsStock(fk::kInstantPoisons);
    EveryRowIsStock(fk::kDeadlyPoisons);
    EveryRowIsStock(fk::kCripplingPoisons);
    EveryRowIsStock(fk::kMindPoisons);
    CHECK_ENTRY(fk::kDarkRuneItemId);
    CHECK_ENTRY(TortoiseBots::combatitems::kThistleTeaItemId);
    CHECK_ENTRY(TortoiseBots::combatitems::kGoblinSapperChargeItemId);
    CHECK_ENTRY(TortoiseBots::combatitems::kStoneshieldPotionItemId);
    CHECK_ENTRY(TortoiseBots::combatitems::kFreeActionPotionItemId);
    // The three the item tables do not call reagents: a traded Symbol of Kings, Arcane Powder and Light Feather.
    CHECK_ENTRY(21177);
    CHECK_ENTRY(17020);
    CHECK_ENTRY(17056);
    CHECK(!HireItemMayLeave(true, true, hs::IsStockEntry(21177), false));   // traded in, refilled to a full stack, still ours
    // Food and drink, hunter ammunition, shaman totems, mage runes, tools.
    for (auto const& tier : TortoiseBots::autofood::kRationTiers)
    {
        for (std::uint32_t id : tier.foodIds)
            CHECK_ENTRY(id);
        CHECK_ENTRY(tier.drinkId);
    }
    for (unsigned level = 1; level <= 60; ++level)
        for (bool bullet : { false, true })
            CHECK_ENTRY(TortoiseBots::HunterStarterAmmoId(bullet, static_cast<std::uint8_t>(level)));
    for (auto const& totem : TortoiseBots::kShamanStarterTotems)
        CHECK_ENTRY(totem.itemId);
    CHECK_ENTRY(17031);
    CHECK_ENTRY(17032);
    CHECK_ENTRY(hs::kArcaniteRodItemId);
    CHECK_ENTRY(hs::kBaseFishingPoleItemId);
    CHECK_ENTRY(TortoiseBots::GuildOrders::kBestFishingLureItemId);
    // Everything every planner can return, for every class and level 1-60, is in the list.
    for (std::uint8_t classId = 1; classId <= 11; ++classId)
        for (unsigned level = 1; level <= 60; ++level)
            for (unsigned flags = 0; flags < 8; ++flags)
            {
                fk::KitFacts facts;
                facts.classId = classId;
                facts.level = static_cast<std::uint8_t>(level);
                facts.manaUser = (flags & 1) != 0;
                facts.tank = (flags & 2) != 0;
                facts.healer = (flags & 4) != 0;
                facts.firstAidSkill = 300;
                facts.engineeringSkill = 300;
                auto const stack = [](std::uint32_t) -> std::uint32_t { return 20; };
                fk::KitPlan const kit = fk::BuildKit(facts, stack);
                for (std::size_t i = 0; i < kit.count; ++i)
                    CHECK_ENTRY(kit.slots[i].itemId);
                fk::ConsumablePlan const cons = fk::BuildConsumables(classId, facts.level, (flags & 4) != 0, stack);
                for (std::size_t i = 0; i < cons.count; ++i)
                    CHECK_ENTRY(cons.slots[i].itemId);
                fk::CombatPlan const combat = fk::BuildCombatItems(facts, stack);
                for (std::size_t i = 0; i < combat.count; ++i)
                    CHECK_ENTRY(combat.slots[i].itemId);
            }
    // Not stock: cloth, a hearthstone, a sword. These may leave once received.
    CHECK(!hs::IsStockEntry(2589));
    CHECK(!hs::IsStockEntry(6948));
    CHECK(MayLeaveReceived(2589));
    CHECK(!hs::IsStockEntry(0));

    // Mail: only an item a PLAYER mailed counts as received; system, auction and own mail do not.
    CHECK(MailItemReceived(true, false, false, false));
    CHECK(!MailItemReceived(true, true, false, false));      // system / GM stationery
    CHECK(!MailItemReceived(true, false, true, false));      // auction
    CHECK(!MailItemReceived(true, false, false, true));      // the hire's own mailbox (replaced gear)
    CHECK(!MailItemReceived(false, false, false, false));    // not a normal mail

    // #1314: an item a master looter handed over counts as received only when slots were taken, the entry is not stock
    // and as many new guids of the entry appeared in his bags as slots were taken.
    {
        std::vector<std::uint64_t> const before = {10, 11};
        CHECK(NewItemGuids(before, {10, 11}).empty());
        CHECK(NewItemGuids(before, {10, 11, 12}).size() == 1 && NewItemGuids(before, {10, 11, 12})[0] == 12);
        CHECK(NewItemGuids(before, {10, 12, 13}).size() == 2);
        CHECK(NewItemGuids({}, {7}).size() == 1);
        CHECK(MasterGivesAreReceived(false, 1, 1));
        CHECK(!MasterGivesAreReceived(false, 0, 1));   // the core refused: the slot is still there
        CHECK(!MasterGivesAreReceived(true, 1, 1));    // a stock entry never counts
        CHECK(!MasterGivesAreReceived(false, 1, 0));   // merged into a held stack: no new guid to name
        CHECK(!MasterGivesAreReceived(false, 1, 2));   // something else arrived too: cannot be told apart
        // Two equal drops handed over within one update: two slots, two new guids, both count.
        CHECK(NewItemGuids(before, {10, 11, 12, 13}).size() == 2);
        CHECK(MasterGivesAreReceived(false, 2, NewItemGuids(before, {10, 11, 12, 13}).size()));
        CHECK(!MasterGivesAreReceived(false, 2, 1));   // one of the two merged: none
        CHECK(!MasterGivesAreReceived(false, 0, 0));
    }

    // A buyback that merged: only the stacks that grew are the hire's own purchase.
    {
        std::vector<HeldStack> const before = {{10, 5}, {11, 20}};
        CHECK(GrownStacks(before, {{10, 5}, {11, 20}}).empty());
        CHECK(GrownStacks(before, {{10, 8}, {11, 20}}) == std::vector<std::uint64_t>{10});
        CHECK((GrownStacks(before, {{10, 20}, {11, 20}, {12, 3}}) == std::vector<std::uint64_t>{10, 12}));
        CHECK(GrownStacks(before, {{10, 4}}).empty());     // used up in between: nothing was added to it
    }

    // The upkeep runs only while provisioning, only for a hire, only with the key on, and once.
    CHECK(HireUpkeepRuns(true, true, true, 0));
    CHECK(!HireUpkeepRuns(false, true, true, 0));    // key off: today's upkeep
    CHECK(!HireUpkeepRuns(true, false, true, 0));    // not a hire: today's upkeep
    CHECK(!HireUpkeepRuns(true, true, false, 0));    // login, level-up, audit: nothing for a hire
    CHECK(!HireUpkeepRuns(true, true, true, 4));     // already given

    std::printf("hire bag policy: %d checks passed\n", checks);
    return 0;
}
