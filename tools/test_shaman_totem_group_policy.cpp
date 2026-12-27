#include "../ai/playerbot/strategy/shaman/ShamanTotemGroupPolicy.h"
#include "../ai/playerbot/policy/combat/AreaSpellSafetyPolicy.h"

#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { \
    if (!(x)) { \
        std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); \
        std::exit(1); \
    } \
} while (0)

using ai::AddShamanSelfToCensus;
using ai::BestAirTotemForSubgroup;
using ai::BestEarthTotemForSubgroup;
using ai::BestWaterTotemForSubgroup;
using ai::CountTotemSubgroup;
using ai::ManaTideShouldFire;
using ai::TotemAutoChoiceForSlot;
using ai::TotemDropForNearbyGroup;
using ai::TotemGroupMember;
using ai::TotemNameIsAir;
using ai::TotemNameIsFire;
using ai::TotemNeedsWakeGuard;
using ai::TotemSubgroupCensus;

static TotemSubgroupCensus CasterGroup()
{
    // Resto shaman + priest healer + mage + warlock: no melee, all mana.
    TotemGroupMember m[4] = {{true, false, true}, {false, false, true}, {false, false, true}, {false, false, true}};
    return CountTotemSubgroup(m, 4);
}

static TotemSubgroupCensus MeleeGroup()
{
    // Resto shaman + warrior + rogue + hunter pet-less: 2 melee, mana on shaman only... shaman excluded.
    TotemGroupMember m[4] = {{true, false, true}, {false, true, false}, {false, true, false}, {false, false, true}};
    return CountTotemSubgroup(m, 4);
}

int main()
{
    // Census: self excluded.
    TotemSubgroupCensus caster = CasterGroup();
    CHECK(caster.members == 3 && caster.meleeAttackers == 0 && caster.manaUsers == 3);
    TotemSubgroupCensus melee = MeleeGroup();
    CHECK(melee.members == 3 && melee.meleeAttackers == 2 && melee.manaUsers == 1);
    TotemSubgroupCensus solo = CountTotemSubgroup(nullptr, 0);
    CHECK(solo.members == 0);
    std::puts("  [PASS] census counts subgroup mates, skips self");

    // Air: melee -> windfury; casters -> grace; unknown -> empty.
    CHECK(BestAirTotemForSubgroup(melee, true, true) == "windfury totem");
    CHECK(BestAirTotemForSubgroup(melee, false, true) == "");
    CHECK(BestAirTotemForSubgroup(caster, true, true) == "grace of air totem");
    CHECK(BestAirTotemForSubgroup(caster, false, false) == "");
    CHECK(BestAirTotemForSubgroup(solo, true, true) == "grace of air totem");
    std::puts("  [PASS] air picks windfury for melee, grace for casters");

    // Water: any mana user -> spring; pure melee -> stream.
    CHECK(BestWaterTotemForSubgroup(caster, true, true) == "mana spring totem");
    CHECK(BestWaterTotemForSubgroup(melee, true, true) == "mana spring totem");
    CHECK(BestWaterTotemForSubgroup(melee, false, true) == "healing stream totem");
    TotemGroupMember noMana[3] = {{true, false, true}, {false, true, false}, {false, true, false}};
    CHECK(BestWaterTotemForSubgroup(CountTotemSubgroup(noMana, 3), true, true) == "healing stream totem");
    CHECK(BestWaterTotemForSubgroup(caster, false, false) == "");
    std::puts("  [PASS] water picks mana spring for mana groups, stream otherwise");

    // Mana Tide: self OR subgroup healer/caster low mana.
    CHECK(ManaTideShouldFire(true, false, false));
    CHECK(ManaTideShouldFire(false, true, false));
    CHECK(ManaTideShouldFire(false, false, true));
    CHECK(!ManaTideShouldFire(false, false, false));
    std::puts("  [PASS] tide fires for subgroup healer/caster low mana, not just self");

    // Tide early: a fight that will last and the healers' average mana under 60 %.
    ai::ManaTideEarlyInput early;
    early.inCombat = true;
    early.enemies = 2;
    early.healers = 1; // five-man, the shaman is the only healer
    early.healerManaSum = 59;
    CHECK(ai::ManaTideEarly(early));
    early.healerManaSum = 60;
    CHECK(!ai::ManaTideEarly(early));
    early.healers = 2; // one healer above the line neither stops nor frees it alone
    early.healerManaSum = 90 + 25;
    CHECK(ai::ManaTideEarly(early));
    early.healerManaSum = 90 + 40;
    CHECK(!ai::ManaTideEarly(early));
    early.healers = 4;
    early.healerManaSum = 4 * 50;
    CHECK(ai::ManaTideEarly(early));
    early.enemies = 1; // one ordinary enemy: not worth a 5 minute cooldown
    CHECK(!ai::ManaTideEarly(early));
    early.bossFight = true;
    CHECK(ai::ManaTideEarly(early));
    early.inCombat = false; // never on the walk
    CHECK(!ai::ManaTideEarly(early));
    early.inCombat = true;
    early.battlegroundOrRaid = true;
    CHECK(!ai::ManaTideEarly(early));
    early.battlegroundOrRaid = false;
    early.healers = 0;
    early.healerManaSum = 0;
    CHECK(!ai::ManaTideEarly(early));
    std::puts("  [PASS] tide early in a long fight below 60 % healer mana");

    // Earth: melee -> strength; caster groups -> empty (no buff-nobody SoE).
    CHECK(BestEarthTotemForSubgroup(melee, true) == "strength of earth totem");
    CHECK(BestEarthTotemForSubgroup(melee, false) == "");
    CHECK(BestEarthTotemForSubgroup(caster, true) == "");
    CHECK(BestEarthTotemForSubgroup(solo, true) == "");
    std::puts("  [PASS] earth picks strength for melee, empty for casters");

    // Solo shaman: nobody else in totem reach means the shaman is its own party.
    TotemSubgroupCensus soloMelee = AddShamanSelfToCensus(solo, true, true);
    CHECK(soloMelee.members == 1 && soloMelee.meleeAttackers == 1 && soloMelee.manaUsers == 1);
    CHECK(BestAirTotemForSubgroup(soloMelee, true, true) == "windfury totem");
    CHECK(BestEarthTotemForSubgroup(soloMelee, true) == "strength of earth totem");
    CHECK(BestWaterTotemForSubgroup(soloMelee, true, true) == "mana spring totem");
    TotemSubgroupCensus soloCaster = AddShamanSelfToCensus(solo, false, true);
    CHECK(soloCaster.members == 1 && soloCaster.meleeAttackers == 0 && soloCaster.manaUsers == 1);
    CHECK(BestAirTotemForSubgroup(soloCaster, true, true) == "grace of air totem");
    CHECK(BestEarthTotemForSubgroup(soloCaster, true) == "");
    CHECK(BestWaterTotemForSubgroup(soloCaster, true, true) == "mana spring totem");
    std::puts("  [PASS] solo shaman counts itself");
    // M4/M5: a melee shaman (enhancement, tank) counts himself as a melee
    // beneficiary even beside a caster party: Windfury and Strength of Earth
    // stay for his own swings.
    TotemSubgroupCensus partyMelee = AddShamanSelfToCensus(caster, true, true);
    CHECK(partyMelee.members == caster.members && partyMelee.meleeAttackers == 1 && partyMelee.manaUsers == caster.manaUsers);
    CHECK(BestAirTotemForSubgroup(partyMelee, true, true) == "windfury totem");
    CHECK(BestEarthTotemForSubgroup(partyMelee, true) == "strength of earth totem");
    CHECK(BestWaterTotemForSubgroup(partyMelee, true, true) == "mana spring totem");
    // Restoration/elemental shamans (not melee) keep the caster picks.
    TotemSubgroupCensus partyCaster = AddShamanSelfToCensus(caster, false, true);
    CHECK(partyCaster.members == caster.members && partyCaster.meleeAttackers == 0 && partyCaster.manaUsers == caster.manaUsers);
    CHECK(BestAirTotemForSubgroup(partyCaster, true, true) == "grace of air totem");
    CHECK(BestEarthTotemForSubgroup(partyCaster, true) == "");
    std::puts("  [PASS] melee shaman counts himself in a party, casters unchanged");
    // M3: one auto choice function for the action rows and the drop command.
    CHECK(TotemAutoChoiceForSlot(partyMelee, 0, true, true, true, true, true) == "strength of earth totem");
    CHECK(TotemAutoChoiceForSlot(partyMelee, 1, true, true, true, true, true) == "searing totem");
    CHECK(TotemAutoChoiceForSlot(partyMelee, 2, true, true, true, true, true) == "mana spring totem");
    CHECK(TotemAutoChoiceForSlot(partyMelee, 3, true, true, true, true, true) == "windfury totem");
    CHECK(TotemAutoChoiceForSlot(partyCaster, 3, true, true, true, true, true) == "grace of air totem");
    CHECK(TotemAutoChoiceForSlot(partyCaster, 0, true, true, true, true, true) == "");
    std::puts("  [PASS] slot auto choice is one function");
    // M1: only fire totems wait beside an idle creature; orders pass; neutral
    // creatures never count.
    CHECK(TotemNameIsFire("searing totem") && TotemNameIsFire("magma totem"));
    CHECK(TotemNameIsAir("windfury totem") && TotemNameIsAir("grace of air totem"));
    CHECK(TotemNeedsWakeGuard("searing totem", false));
    CHECK(TotemNeedsWakeGuard("magma totem", false));
    CHECK(!TotemNeedsWakeGuard("searing totem", true));
    CHECK(!TotemNeedsWakeGuard("windfury totem", false));
    CHECK(!TotemNeedsWakeGuard("grace of air totem", false));
    CHECK(!TotemNeedsWakeGuard("mana spring totem", false));
    CHECK(!TotemNeedsWakeGuard("healing stream totem", false));
    CHECK(!TotemNeedsWakeGuard("strength of earth totem", false));
    ai::AreaEnemyFacts neutral;
    neutral.horizontalDistance = 5.0f;
    neutral.combatReach = 0.0f;
    neutral.attackable = true;
    neutral.neutral = true;
    CHECK(!ai::UninvolvedEnemyInReach(neutral, 20.0f, true));
    CHECK(ai::UninvolvedEnemyInReach(neutral, 20.0f, false));
    std::puts("  [PASS] only fire totems wait beside an idle hostile, neutral never counts");

    // Group totem drop rule: alone in reach still drops for self; covered members stop it.
    CHECK(TotemDropForNearbyGroup(false, false));
    CHECK(!TotemDropForNearbyGroup(true, false));
    CHECK(TotemDropForNearbyGroup(true, true));
    std::puts("  [PASS] totem drops for self when no groupmate is in reach");

    // 5-member subgroup: 1 tank and 1 healer beside the shaman.
    TotemGroupMember five[5] = {
        {true, false, true}, {false, true, false}, {false, false, true},
        {false, false, true}, {false, false, true}};
    TotemSubgroupCensus fiveCensus = CountTotemSubgroup(five, 5);
    CHECK(fiveCensus.members == 4 && fiveCensus.meleeAttackers == 1 && fiveCensus.manaUsers == 3);
    CHECK(BestAirTotemForSubgroup(fiveCensus, true, true) == "windfury totem");
    CHECK(BestEarthTotemForSubgroup(fiveCensus, true) == "strength of earth totem");
    CHECK(BestWaterTotemForSubgroup(fiveCensus, true, true) == "mana spring totem");
    // 40-member raid subgroup census: 4 tanks and 10 healers still counted in full.
    TotemGroupMember raid[40];
    for (int i = 0; i < 40; ++i)
        raid[i] = TotemGroupMember{false, i < 4, i >= 4 && i < 14};
    TotemSubgroupCensus raidCensus = CountTotemSubgroup(raid, 40);
    CHECK(raidCensus.members == 40 && raidCensus.meleeAttackers == 4 && raidCensus.manaUsers == 10);
    CHECK(BestAirTotemForSubgroup(raidCensus, true, true) == "windfury totem");
    CHECK(BestEarthTotemForSubgroup(raidCensus, true) == "strength of earth totem");
    CHECK(BestWaterTotemForSubgroup(raidCensus, true, true) == "mana spring totem");
    std::puts("  [PASS] 5-member and 40-member subgroup censuses agree");

    std::puts("All shaman totem group policy checks PASSED!");
    return 0;
}
