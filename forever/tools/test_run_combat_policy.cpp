// Standalone check of #830 (forever/src/host/run/TbRunCombatPure.h): what a `skip` reads as the party's fight. A
// combat flag with no victim and nothing attacking is not a fight, so the skip goes through; a member, its pet or
// the player leading a player-led run in a fight refuses it.
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_run_combat_policy.cpp -o /tmp/test_run_combat_policy && /tmp/test_run_combat_policy
#include "forever/src/host/run/TbRunCombatPure.h"

#include <cstdio>
#include <vector>

namespace cb = TortoiseBots::run::combat;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static cb::FightRead Read(bool alive = true, bool victim = false, bool attackers = false, bool petAlive = false,
    bool petVictim = false, bool petAttackers = false)
{
    cb::FightRead r;
    r.alive = alive;
    r.hasVictim = victim;
    r.hasAttackers = attackers;
    r.petAlive = petAlive;
    r.petHasVictim = petVictim;
    r.petHasAttackers = petAttackers;
    return r;
}

static void TestOneUnit()
{
    CHECK(!cb::InFight(Read()));
    CHECK(cb::InFight(Read(true, true)));
    CHECK(cb::InFight(Read(true, false, true)));
    CHECK(cb::InFight(Read(true, false, false, true, true)));
    CHECK(cb::InFight(Read(true, false, false, true, false, true)));
    // A dead unit is no fight, whatever its flags say; nor is a dead pet's target.
    CHECK(!cb::InFight(Read(false, true, true, true, true, true)));
    CHECK(!cb::InFight(Read(true, false, false, false, true, true)));
}

static void TestParty()
{
    // A stale combat flag on every member (no victim, nobody attacking) and no fight the run counts: no fight, the
    // skip goes through.
    std::vector<cb::FightRead> quiet = {Read(), Read(), Read()};
    CHECK(!cb::PartyFighting(quiet, false, Read(), false));
    // One member with a victim or under attack holds the skip.
    std::vector<cb::FightRead> victim = {Read(), Read(true, true)};
    CHECK(cb::PartyFighting(victim, false, Read(), false));
    std::vector<cb::FightRead> attacked = {Read(), Read(true, false, true)};
    CHECK(cb::PartyFighting(attacked, false, Read(), false));
    std::vector<cb::FightRead> pet = {Read(), Read(true, false, false, true, true)};
    CHECK(cb::PartyFighting(pet, false, Read(), false));
    // A dead member is not looked at.
    std::vector<cb::FightRead> dead = {Read(false, true)};
    CHECK(!cb::PartyFighting(dead, false, Read(), false));
    // No member at all is no fight.
    CHECK(!cb::PartyFighting({}, false, Read(), false));
    // The run still counts a fight (a boss or event phase holding the flag with no victim): the skip waits, though
    // no member has a victim and nothing is attacking.
    CHECK(cb::PartyFighting(quiet, false, Read(), true));
}

static void TestPlayerLed()
{
    // The player leading the run is the one fighting: the skip waits, though every bot carries a stale flag only.
    std::vector<cb::FightRead> quiet = {Read(), Read()};
    CHECK(cb::PartyFighting(quiet, true, Read(true, true), false));
    CHECK(cb::PartyFighting(quiet, true, Read(true, false, true), false));
    // The player's pet in the fight counts too.
    CHECK(cb::PartyFighting(quiet, true, Read(true, false, false, true, true), false));
    // The player's own stale flag is no fight: the skip goes through.
    CHECK(!cb::PartyFighting(quiet, true, Read(), false));
    // A bot-led run never reads the player passed for the player-led case.
    CHECK(!cb::PartyFighting(quiet, false, Read(true, true), false));
    // The player's fight holds the skip even while the run's own clock has let the fight go.
    CHECK(cb::PartyFighting(quiet, true, Read(true, true), true));
}

int main()
{
    TestOneUnit();
    TestParty();
    TestPlayerLed();
    if (g_fail == 0)
        std::printf("PASS: %d checks\n", g_checks);
    else
        std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
