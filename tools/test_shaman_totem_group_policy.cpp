#include "../ai/playerbot/strategy/shaman/ShamanTotemGroupPolicy.h"

#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { \
    if (!(x)) { \
        std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); \
        std::exit(1); \
    } \
} while (0)

using ai::BestAirTotemForSubgroup;
using ai::BestEarthTotemForSubgroup;
using ai::BestWaterTotemForSubgroup;
using ai::CountTotemSubgroup;
using ai::ManaTideShouldFire;
using ai::TotemGroupMember;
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

    std::puts("All shaman totem group policy checks PASSED!");
    return 0;
}
