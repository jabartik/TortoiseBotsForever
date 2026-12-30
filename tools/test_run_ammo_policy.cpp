// Standalone test for the dungeon run's hunter ammo refill selection.
//
//   g++ -std=c++17 -Wall -Wextra -I. -Iruntime tools/test_run_ammo_policy.cpp -o /tmp/test_run_ammo_policy && /tmp/test_run_ammo_policy

#include "runtime/RunAmmoPolicy.h"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <vector>

using namespace TortoiseBots::runammo;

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
    // Weapon families: bow/crossbow -> arrows, gun -> bullets, thrown/other -> none.
    CHECK(KindForWeapon(kWeaponSubclassBow) == AmmoKind::Arrow);
    CHECK(KindForWeapon(kWeaponSubclassCrossbow) == AmmoKind::Arrow);
    CHECK(KindForWeapon(kWeaponSubclassGun) == AmmoKind::Bullet);
    CHECK(KindForWeapon(16) == AmmoKind::None);
    CHECK(KindForWeapon(0) == AmmoKind::None);

    // Best arrow by required level: vendor/crafted only, highest added DPS.
    CHECK(BestAmmoForWeapon(kWeaponSubclassBow, 1) == 2512);
    CHECK(BestAmmoForWeapon(kWeaponSubclassBow, 9) == 2512);
    CHECK(BestAmmoForWeapon(kWeaponSubclassBow, 10) == 2515);
    CHECK(BestAmmoForWeapon(kWeaponSubclassCrossbow, 24) == 2515);
    CHECK(BestAmmoForWeapon(kWeaponSubclassBow, 25) == 3030);
    CHECK(BestAmmoForWeapon(kWeaponSubclassCrossbow, 39) == 3030);
    CHECK(BestAmmoForWeapon(kWeaponSubclassBow, 40) == 11285);
    CHECK(BestAmmoForWeapon(kWeaponSubclassCrossbow, 50) == 11285);
    CHECK(BestAmmoForWeapon(kWeaponSubclassBow, 51) == 19316);
    CHECK(BestAmmoForWeapon(kWeaponSubclassBow, 52) == 18042);
    CHECK(BestAmmoForWeapon(kWeaponSubclassCrossbow, 60) == 18042);

    // Best bullet by required level, including crafted upgrades between vendor tiers.
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 1) == 2516);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 4) == 2516);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 5) == 8067);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 9) == 8067);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 10) == 2519);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 14) == 2519);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 15) == 8068);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 24) == 8068);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 25) == 3033);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 29) == 3033);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 30) == 8069);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 36) == 8069);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 37) == 10512);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 39) == 10512);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 40) == 11284);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 43) == 11284);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 44) == 10513);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 50) == 10513);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 51) == 19317);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 52) == 15997);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 60) == 15997);

    // Thrown and unknown weapons get no ammo selection.
    CHECK(BestAmmoForWeapon(16, 60) == 0);
    CHECK(BestAmmoForWeapon(0, 60) == 0);
    CHECK(RankedAmmo(AmmoKind::None, 60).empty());

    // Level-60 Forever crafted ammo is opt-in: off, the Thorium tier stands.
    CHECK(BestAmmoForWeapon(kWeaponSubclassBow, 60) == 18042);
    CHECK(BestAmmoForWeapon(kWeaponSubclassBow, 60, true) == 274387);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 60) == 15997);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 60, true) == 274388);
    CHECK(BestAmmoForWeapon(kWeaponSubclassBow, 59, true) == 18042);
    CHECK(BestAmmoForWeapon(kWeaponSubclassGun, 59, true) == 15997);
    CHECK(BestAmmoForWeapon(kWeaponSubclassCrossbow, 60, true) == 274387);
    CHECK(BestAmmoForWeapon(16, 60, true) == 0);
    std::vector<AmmoChoice> const arrowsAt60Off = RankedAmmo(AmmoKind::Arrow, 60, false);
    CHECK(arrowsAt60Off.front().itemId == 18042);
    for (AmmoChoice const& ammo : arrowsAt60Off)
        CHECK(ammo.itemId != 274387 && ammo.itemId != 274388);
    std::vector<AmmoChoice> const arrowsAt60On = RankedAmmo(AmmoKind::Arrow, 60, true);
    CHECK(!arrowsAt60On.empty() && arrowsAt60On.front().itemId == 274387);
    CHECK(arrowsAt60On.front().dps > 17.5);

    // Quest-only and drop-only ammo never appears in the table.
    for (std::uint32_t level : { 1u, 10u, 25u, 35u, 40u, 54u, 60u })
        for (std::uint32_t weapon : { kWeaponSubclassBow, kWeaponSubclassCrossbow, kWeaponSubclassGun })
        {
            std::uint32_t const id = BestAmmoForWeapon(weapon, level);
            CHECK(id != 3464);   // Feathered Arrow (quest)
            CHECK(id != 9399);   // Precision Arrow (boss drop)
            CHECK(id != 12654);  // Doomshot (boss drop)
            CHECK(id != 3465);   // Exploding Shot (quest)
            CHECK(id != 11630);  // Rockshard Pellets (boss drop)
            CHECK(id != 13377);  // Miniature Cannon Balls (boss drop)
        }

    // Best ammo bag by weapon family and level.
    CHECK(BestBagForWeapon(kWeaponSubclassBow, 1) == 5439);
    CHECK(BestBagForWeapon(kWeaponSubclassCrossbow, 9) == 5439);
    CHECK(BestBagForWeapon(kWeaponSubclassBow, 10) == 11362);
    CHECK(BestBagForWeapon(kWeaponSubclassBow, 29) == 11362);
    CHECK(BestBagForWeapon(kWeaponSubclassBow, 30) == 7371);
    CHECK(BestBagForWeapon(kWeaponSubclassBow, 39) == 7371);
    CHECK(BestBagForWeapon(kWeaponSubclassBow, 40) == 8217);
    CHECK(BestBagForWeapon(kWeaponSubclassBow, 54) == 8217);
    CHECK(BestBagForWeapon(kWeaponSubclassBow, 55) == 19319);
    CHECK(BestBagForWeapon(kWeaponSubclassCrossbow, 60) == 19319);

    CHECK(BestBagForWeapon(kWeaponSubclassGun, 1) == 5441);
    CHECK(BestBagForWeapon(kWeaponSubclassGun, 9) == 5441);
    CHECK(BestBagForWeapon(kWeaponSubclassGun, 10) == 11363);
    CHECK(BestBagForWeapon(kWeaponSubclassGun, 29) == 11363);
    CHECK(BestBagForWeapon(kWeaponSubclassGun, 30) == 7372);
    CHECK(BestBagForWeapon(kWeaponSubclassGun, 39) == 7372);
    CHECK(BestBagForWeapon(kWeaponSubclassGun, 40) == 8218);
    CHECK(BestBagForWeapon(kWeaponSubclassGun, 54) == 8218);
    CHECK(BestBagForWeapon(kWeaponSubclassGun, 55) == 19320);
    CHECK(BestBagForWeapon(kWeaponSubclassGun, 60) == 19320);

    CHECK(BestBagForWeapon(16, 60) == 0);
    CHECK(BestBagForWeapon(0, 60) == 0);
    CHECK(RankedBags(AmmoKind::None, 60).empty());

    // Ranked lists put the selected best first and stay within the level.
    std::vector<BagChoice> const bagsAt40 = RankedBags(AmmoKind::Arrow, 40);
    CHECK(bagsAt40.size() == 4);
    CHECK(bagsAt40.front().itemId == 8217);
    CHECK(bagsAt40.front().slots == 16);
    for (BagChoice const& bag : bagsAt40)
        CHECK(bag.requiredLevel <= 40 && bag.subClass == kQuiverSubclass);
    std::vector<BagChoice> const bagsAt55 = RankedBags(AmmoKind::Bullet, 55);
    CHECK(bagsAt55.front().itemId == 19320);
    CHECK(bagsAt55.size() == 5);
    for (BagChoice const& bag : bagsAt55)
        CHECK(bag.requiredLevel <= 55 && bag.subClass == kAmmoPouchSubclass);

    std::vector<AmmoChoice> const arrowsAt51 = RankedAmmo(AmmoKind::Arrow, 51);
    CHECK(arrowsAt51.front().itemId == 19316);
    CHECK(arrowsAt51.front().dps == 16.5);
    for (AmmoChoice const& ammo : arrowsAt51)
        CHECK(ammo.requiredLevel <= 51);

    // Slots to fill: the whole matching bag, or four stacks without one.
    CHECK(SlotsToFill(true, 16) == 16);
    CHECK(SlotsToFill(true, 10) == 10);
    CHECK(SlotsToFill(true, 8) == 8);
    CHECK(SlotsToFill(false, 0) == 4);
    CHECK(SlotsToFill(true, 0) == 4);

    // Per-bot refill cooldown.
    CHECK(RefillDue(0, 123456));
    CHECK(RefillDue(1000, 1000) == false);
    CHECK(RefillDue(1000, 60999) == false);
    CHECK(RefillDue(1000, 61000));
    CHECK(RefillDue(0xFFFFFF00u, 100));

    // Quiver fill plan: foreign stacks stay in place (never destroyed), matching stacks top up, empty slots move in
    // the bot's own selected-ammo stacks before creating new ones.
    {
        std::vector<QuiverSlot> slots(16);
        for (int i = 0; i < 4; ++i)
            slots[i] = { 18042, 200, false };
        for (int i = 4; i < 6; ++i)
            slots[i] = { 2512, 120, false };
        std::vector<QuiverSlotPlan> const plan = PlanQuiverFill(slots, 18042);
        for (int i = 0; i < 4; ++i)
            CHECK(plan[i].action == QuiverFillAction::Keep);
        for (int i = 4; i < 6; ++i)
            CHECK(plan[i].action == QuiverFillAction::Skip);
        for (int i = 6; i < 16; ++i)
            CHECK(plan[i].action == QuiverFillAction::Create);
    }
    {
        std::vector<QuiverSlot> slots(16);
        slots[0] = { 18042, 200, false };
        slots[1] = { 2512, 120, true };
        slots[2] = { 18042, 37, false };
        std::vector<QuiverSlotPlan> const plan = PlanQuiverFill(slots, 18042);
        CHECK(plan[0].action == QuiverFillAction::Keep);
        CHECK(plan[1].action == QuiverFillAction::Skip);
        CHECK(plan[2].action == QuiverFillAction::TopUp);
        for (int i = 3; i < 16; ++i)
            CHECK(plan[i].action == QuiverFillAction::Create);
        for (QuiverSlotPlan const& entry : plan)
            CHECK(entry.action == QuiverFillAction::Keep || entry.action == QuiverFillAction::TopUp ||
                entry.action == QuiverFillAction::MoveIn || entry.action == QuiverFillAction::Create ||
                entry.action == QuiverFillAction::Skip);
    }
    {
        std::vector<QuiverSlot> slots(16);
        std::vector<OutsideAmmoStack> outside(14, { 18042, 200, false });
        std::vector<QuiverSlotPlan> const plan = PlanQuiverFill(slots, 18042, outside);
        for (int i = 0; i < 14; ++i)
        {
            CHECK(plan[i].action == QuiverFillAction::MoveIn);
            CHECK(!plan[i].topUpAfterMove);
        }
        for (int i = 14; i < 16; ++i)
            CHECK(plan[i].action == QuiverFillAction::Create);

        std::vector<OutsideAmmoStack> wrong(14, { 2512, 200, false });
        std::vector<QuiverSlotPlan> const control = PlanQuiverFill(slots, 18042, wrong);
        for (QuiverSlotPlan const& entry : control)
            CHECK(entry.action == QuiverFillAction::Create);
    }
    {
        std::vector<QuiverSlot> slots(16);
        std::vector<OutsideAmmoStack> outside = { { 18042, 37, false } };
        std::vector<QuiverSlotPlan> const plan = PlanQuiverFill(slots, 18042, outside);
        CHECK(plan[0].action == QuiverFillAction::MoveIn);
        CHECK(plan[0].topUpAfterMove);
        for (int i = 1; i < 16; ++i)
            CHECK(plan[i].action == QuiverFillAction::Create);
    }
    {
        std::vector<QuiverSlot> slots(16);
        std::vector<OutsideAmmoStack> outside = { { 18042, 200, true } };
        std::vector<QuiverSlotPlan> const plan = PlanQuiverFill(slots, 18042, outside);
        for (QuiverSlotPlan const& entry : plan)
            CHECK(entry.action == QuiverFillAction::Create);
    }

    // No-ammo-bag fallback reserve: new stacks only, never top-ups; 0 keeps today's four stacks.
    CHECK(NewStacksAllowed(12, 0, 4) == 4);
    CHECK(NewStacksAllowed(12, 4, 4) == 4);
    CHECK(NewStacksAllowed(6, 4, 4) == 2);
    CHECK(NewStacksAllowed(4, 4, 4) == 0);
    CHECK(NewStacksAllowed(2, 4, 4) == 0);
    CHECK(NewStacksAllowed(0, 0, 4) == 4);

    // Filtered selection skips candidates the caller vetoes (e.g., FORCE_USAGE_BAG or rep-gated items).
    CHECK(SelectAmmo(AmmoKind::Arrow, 60, false, [](AmmoChoice const& c) { return c.itemId != 18042; }) == 19316);
    CHECK(SelectAmmo(AmmoKind::Arrow, 60, true, [](AmmoChoice const& c) { return c.itemId != 274387 && c.itemId != 18042; }) == 19316);
    CHECK(SelectAmmo(AmmoKind::Arrow, 1, false, [](AmmoChoice const&) { return false; }) == 0);
    CHECK(SelectBag(AmmoKind::Arrow, 60, [](BagChoice const& c) { return c.itemId != 19319; }) == 8217);
    CHECK(SelectBag(AmmoKind::Bullet, 60, [](BagChoice const& c) { return c.itemId != 19320; }) == 8218);
    CHECK(SelectBag(AmmoKind::Arrow, 1, [](BagChoice const&) { return false; }) == 0);

    // Cooldown store survives run records (a new record does not clear it); guid B is unaffected; a wrapped clock is due.
    std::map<std::uint64_t, std::uint32_t> cooldowns;
    std::uint64_t const guidA = 1, guidB = 2, guidC = 3, guidD = 9;
    CHECK(RefillDueFor(cooldowns, guidA, 1000));
    RecordRefill(cooldowns, guidA, 1000);
    CHECK(!RefillDueFor(cooldowns, guidA, 30000));
    CHECK(RefillDueFor(cooldowns, guidA, 61000));
    CHECK(RefillDueFor(cooldowns, guidB, 30000));
    cooldowns[guidC] = 0xFFFFFF00u;
    CHECK(RefillDueFor(cooldowns, guidC, 100));
    cooldowns.clear();
    cooldowns[guidA] = 1000;
    cooldowns[guidB] = 2000;
    cooldowns[guidC] = 61001;
    PruneRefillCooldowns(cooldowns, 61000);
    CHECK(cooldowns.count(guidA) == 0);
    CHECK(cooldowns.count(guidB) == 1 && cooldowns[guidB] == 2000);
    CHECK(cooldowns.count(guidC) == 0);
    cooldowns.clear();
    cooldowns[guidA] = 1000;
    cooldowns[guidB] = 2000;
    RecordRefill(cooldowns, guidD, 61000);
    CHECK(cooldowns.count(guidA) == 0);
    CHECK(cooldowns.count(guidB) == 1);
    CHECK(cooldowns.count(guidD) == 1 && cooldowns[guidD] == 61000);

    std::printf("run ammo policy: %d checks passed\n", checks);
    return 0;
}
