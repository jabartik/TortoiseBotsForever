// Standalone regression test for the group-buff port (issue #468): refresh a
// buff inside the window before it expires, and upgrade singles to the group
// variant only at quorum, trained and stocked. Guards the rules that keep
// reagent-less bots off the group cast and blessings out of the map.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_group_buff_policy.cpp -o /tmp/test_group_buff
//   /tmp/test_group_buff

#include "../ai/playerbot/GroupBuffPolicy.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

using namespace ai;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

// Refresh: missing always rebuffs; a LONG aura inside the window rebuffs;
// outside it holds. Permanent auras (remaining <= 0) never count. Short
// auras (Slice and Dice, Rupture: max well under 5 min) only rebuff on
// fall-off, even inside the window - otherwise the trigger would stay
// permanently active and clip them.
static void TestRefreshWindow()
{
    static int32_t const LONG = 30 * 60 * 1000;
    // Missing counts regardless of durations passed: callers pass hasAura
    // from `aura != nullptr`, so a null aura must read as needs-refresh
    // (regression: `== nullptr` inverted this at 3 call sites).
    CHECK(BuffNeedsRefresh(false, 0, 0));
    CHECK(BuffNeedsRefresh(false, -1, 0));
    CHECK(BuffNeedsRefresh(false, 0, LONG));
    CHECK(BuffNeedsRefresh(false, 14000, LONG));
    // Long aura inside the window rebuffs; at/over the edge holds.
    CHECK(BuffNeedsRefresh(true, 1, LONG));
    CHECK(BuffNeedsRefresh(true, 14000, LONG));
    CHECK(!BuffNeedsRefresh(true, 15000, LONG));
    CHECK(!BuffNeedsRefresh(true, 30 * 60 * 1000, LONG));
    // Permanent auras never count.
    CHECK(!BuffNeedsRefresh(true, 0, LONG));
    CHECK(!BuffNeedsRefresh(true, -1, LONG));
    // Short auras only rebuff once gone, never early.
    CHECK(BuffNeedsRefresh(false, 0, 12000));
    CHECK(!BuffNeedsRefresh(true, 1, 12000));
    CHECK(!BuffNeedsRefresh(true, 11000, 12000));
    CHECK(!BuffNeedsRefresh(true, 14000, 36000));
    CHECK(!BuffNeedsRefresh(true, 14000, 299999));
    // Boundary: max exactly 5 min still refreshes early.
    CHECK(BuffNeedsRefresh(true, 14000, 5 * 60 * 1000));
}

// The window, quorum and duration floor are ported donor constants: pin them
// so a stray edit has to face this test.
static void TestPortedConstants()
{
    CHECK(kBuffRefreshWindowMs == 15000);
    CHECK(kGroupBuffMinMissing == 3);
    CHECK(kBuffRefreshMinMaxDurationMs == 5 * 60 * 1000);
}

// Mana floor: pool bots wait for 40% (70% charge buffs); a bot with a real
// player master buffs on the master's schedule, so the floor drops to
// 20% (40% charge). Heals keep their own reserve via HealerManaPolicy.
static void TestManaFloor()
{
    CHECK(BuffManaFloor(false, false) == 40);
    CHECK(BuffManaFloor(true, false) == 70);
    CHECK(BuffManaFloor(false, true) == 20);
    CHECK(BuffManaFloor(true, true) == 40);
    CHECK(kBuffMinManaPercent == 40);
    CHECK(kChargeBuffMinManaPercent == 70);
    CHECK(kHiredBuffMinManaPercent == 20);
    CHECK(kHiredChargeBuffMinManaPercent == 40);
}

// Upkeep rules hold unless the bot is really fighting (flag AND combat
// engine): the non-combat engine with the flag still on keeps the floor.
static void TestUpkeepRulesApply()
{
    CHECK(UpkeepBuffRulesApply(false, false));
    CHECK(UpkeepBuffRulesApply(true, false));
    CHECK(UpkeepBuffRulesApply(false, true));
    CHECK(!UpkeepBuffRulesApply(true, true));
}

// The floor holds for the mana left after the cast. Uldaman priest, 3051 max,
// 20% hired floor: Fortitude (240) at 698 would leave 458 (15%) - refused;
// at 930 it leaves 690 (22.6%) - allowed. Zero max (no mana bar) never vetoes.
static void TestManaStaysAboveFloor()
{
    CHECK(!ManaStaysAboveFloor(698, 3051, 240, 20));
    CHECK(ManaStaysAboveFloor(930, 3051, 240, 20));
    CHECK(ManaStaysAboveFloor(1000, 1000, 0, 100));
    CHECK(!ManaStaysAboveFloor(100, 1000, 200, 0));
    CHECK(ManaStaysAboveFloor(600, 1000, 200, 40));
    CHECK(!ManaStaysAboveFloor(599, 1000, 200, 40));
    CHECK(ManaStaysAboveFloor(0, 0, 50, 40));
}

// Variant map: the five 1.12 group buffs, blessings excluded.
static void TestVariantMap()
{
    CHECK(GroupBuffVariantFor("mark of the wild") == "gift of the wild");
    CHECK(GroupBuffVariantFor("arcane intellect") == "arcane brilliance");
    CHECK(GroupBuffVariantFor("power word: fortitude") == "prayer of fortitude");
    CHECK(GroupBuffVariantFor("divine spirit") == "prayer of spirit");
    CHECK(GroupBuffVariantFor("shadow protection") == "prayer of shadow protection");
    CHECK(GroupBuffVariantFor("blessing of might").empty());
    CHECK(GroupBuffVariantFor("blessing of wisdom").empty());
    CHECK(GroupBuffVariantFor("thorns").empty());
}

// Pair scope: only recognized pairs route through the quorum/reagent gates,
// so the paladin greater-blessing path keeps its own behavior untouched.
static void TestUpgradePairScope()
{
    CHECK(IsGroupBuffUpgradePair("gift of the wild", "mark of the wild"));
    CHECK(IsGroupBuffUpgradePair("arcane brilliance", "arcane intellect"));
    CHECK(IsGroupBuffUpgradePair("prayer of fortitude", "power word: fortitude"));
    CHECK(IsGroupBuffUpgradePair("prayer of spirit", "divine spirit"));
    CHECK(IsGroupBuffUpgradePair("prayer of shadow protection", "shadow protection"));
    CHECK(!IsGroupBuffUpgradePair("greater blessing of might", "blessing of might"));
    CHECK(!IsGroupBuffUpgradePair("gift of the wild", "arcane intellect"));
    CHECK(!IsGroupBuffUpgradePair("gift of the wild", ""));
}

// Upgrade: quorum plus trained plus stocked.
static void TestUpgradeQuorum()
{
    CHECK(ShouldUpgradeToGroupBuff(true, true, 3));
    CHECK(ShouldUpgradeToGroupBuff(true, true, 5));
    CHECK(!ShouldUpgradeToGroupBuff(true, true, 2));
    CHECK(!ShouldUpgradeToGroupBuff(true, true, 0));
}

// Untrained group spell or no reagent: singles.
static void TestUpgradeStock()
{
    CHECK(!ShouldUpgradeToGroupBuff(false, true, 5));
    CHECK(!ShouldUpgradeToGroupBuff(true, false, 5));
    CHECK(!ShouldUpgradeToGroupBuff(false, false, 5));
}

// Mana buffs only target mana users (Slice 8: 48 refused Arcane Intellect casts on a warrior and a rogue). A mana user needs the mana display power AND a pool.
static void TestManaBuffTargets()
{
    CHECK(BuffNeedsManaUser("arcane intellect"));
    CHECK(BuffNeedsManaUser("arcane brilliance"));
    CHECK(BuffNeedsManaUser("divine spirit"));
    CHECK(BuffNeedsManaUser("prayer of spirit"));
    CHECK(!BuffNeedsManaUser("mark of the wild"));
    CHECK(!BuffNeedsManaUser("power word: fortitude"));
    CHECK(!BuffNeedsManaUser(""));
    // the warrior (rage), rogue (energy): never a target of a mana buff; a priest or a mage is
    CHECK(!BuffTargetFits("arcane intellect", false, 0));
    CHECK(!BuffTargetFits("arcane intellect", false, 1300));
    // a display power that says mana on a class with no pool is not a mana user either (the core would refuse the cast)
    CHECK(!BuffTargetFits("arcane intellect", true, 0));
    CHECK(BuffTargetFits("arcane intellect", true, 764));
    CHECK(BuffTargetFits("arcane brilliance", true, 1296));
    // an ordinary buff fits every unit
    CHECK(BuffTargetFits("mark of the wild", false, 0));
    CHECK(BuffTargetFits("mark of the wild", true, 0));
}

// Fortitude first (class test priest-holy-fort-ooc): out of combat the priest's other upkeep buffs wait while
// somebody in reach lacks Fortitude and she can cast it now, or is low enough to drink for it first.
static void TestFortitudeFirst()
{
    // the held buffs, and not Fortitude itself, Prayer of Fortitude, a heal or a combat cast
    CHECK(BuffFollowsFortitude("shadow protection"));
    CHECK(BuffFollowsFortitude("shadow protection on party"));
    CHECK(BuffFollowsFortitude("prayer of shadow protection on party"));
    CHECK(BuffFollowsFortitude("divine spirit"));
    CHECK(BuffFollowsFortitude("divine spirit on party"));
    CHECK(BuffFollowsFortitude("prayer of spirit on party"));
    CHECK(BuffFollowsFortitude("inner fire"));
    CHECK(!BuffFollowsFortitude("power word: fortitude"));
    CHECK(!BuffFollowsFortitude("power word: fortitude on party"));
    CHECK(!BuffFollowsFortitude("prayer of fortitude on party"));
    CHECK(!BuffFollowsFortitude("renew on party"));

    // inCombat, missingInReach, possible, useful, manaShort, manaPct, drinkStartPct
    CHECK(HoldBuffForFortitude(false, true, true, true, false, 90, 65));    // it can go out: it goes first
    CHECK(HoldBuffForFortitude(false, true, false, false, true, 39, 65));   // she drinks for it: keep the mana
    CHECK(HoldBuffForFortitude(false, true, true, false, false, 60, 65));   // under the mana floor, she drinks
    CHECK(!HoldBuffForFortitude(false, true, true, false, false, 80, 65));  // no drink would start
    CHECK(!HoldBuffForFortitude(false, true, false, true, false, 90, 65));  // the core says no: no hold
    CHECK(!HoldBuffForFortitude(false, true, false, false, false, 39, 65)); // nor when mana is not why
    CHECK(!HoldBuffForFortitude(false, false, true, true, false, 39, 65));  // the group has it
    CHECK(!HoldBuffForFortitude(true, true, true, true, false, 90, 65));    // never a fight
}

// A cast that is refused after the core allowed it must not starve the other buffs.
static void TestFortitudeHoldEnds()
{
    std::int32_t refused = 5;
    FortitudeHold hold;
    CHECK(!hold.Update(false, 1000, 0, refused));
    CHECK(hold.Update(true, 2000, 0, refused));    // begins, older refusals forgotten
    CHECK(refused == 0);
    refused = 1;
    CHECK(hold.Update(true, 6000, 0, refused));
    refused = 2;
    CHECK(!hold.Update(true, 7000, 0, refused));   // the second refused cast ends it
    CHECK(!hold.Update(true, 66000, 0, refused));
    CHECK(hold.Update(true, 67000, 0, refused));   // asked again 60 s later
    CHECK(hold.Update(true, 72000, 0, refused));
    CHECK(!hold.Update(true, 77000, 0, refused));  // 10 s after it began
    CHECK(!hold.Update(true, 78000, 0, refused));

    // Every landed Fortitude starts the 10 s again, so the round over the group is not cut.
    FortitudeHold round;
    CHECK(round.Update(true, 1000, 0, refused));
    CHECK(round.Update(true, 9000, 8000, refused));
    CHECK(round.Update(true, 17000, 16000, refused));

    // Not asked for more than 10 s (a drink, a fight): a new hold.
    FortitudeHold drink;
    CHECK(drink.Update(true, 1000, 0, refused));
    CHECK(drink.Update(true, 31000, 0, refused));
}

int main()
{
    TestRefreshWindow();
    TestPortedConstants();
    TestManaFloor();
    TestUpkeepRulesApply();
    TestManaStaysAboveFloor();
    TestVariantMap();
    TestUpgradePairScope();
    TestUpgradeQuorum();
    TestUpgradeStock();
    TestManaBuffTargets();
    TestFortitudeFirst();
    TestFortitudeHoldEnds();
    std::printf("test_group_buff_policy: %d checks passed\n", checks);
    return 0;
}
