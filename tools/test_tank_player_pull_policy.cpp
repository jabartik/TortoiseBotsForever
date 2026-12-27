#include "../ai/playerbot/policy/combat/TankPlayerPullPolicy.h"

#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::NewPlayerAttacker;
using ai::PlayerAttackerCounts;
using ai::PlayerAttackerFacts;
using ai::TankWatchFacts;
using ai::TankWatchesPlayers;

namespace
{
    int Watchers(int members, int tanks)
    {
        int watching = 0;
        for (int i = 0; i < members; ++i)
        {
            TankWatchFacts f;
            f.tank = i < tanks;
            if (TankWatchesPlayers(f))
                ++watching;
        }
        return watching;
    }
}

int main()
{
    std::cout << "Starting TortoiseBots tank / player pull policy tests...\n";

    // A hit clears the current pickup. A new victim has to wait its own three seconds.
    {
        ai::TankLoosePickup<int> first, before, due;
        CHECK(!first.Observe({}, 3, 4, 1000));
        CHECK(!before.Observe(first, 3, 4, 3999));
        CHECK(due.Observe(before, 3, 4, 4000));

        due.enemy = 3;
        CHECK(!due.NoteHit(2));
        CHECK(due.NoteHit(3));
        ai::TankLoosePickup<int> afterHit, changedVictim;
        CHECK(!afterHit.Observe(due, 3, 4, 4100));
        CHECK(!changedVictim.Observe(due, 3, 5, 4100));
        ai::TankLoosePickup<int> afterSwitch;
        CHECK(afterSwitch.Observe(changedVictim, 3, 5, 7100));
    }

    // An existing pickup stays ahead of the other damage dealer. A healer still comes first.
    int const next = ai::TankLoosePickupRank(false, false);
    int const active = ai::TankLoosePickupRank(false, true);
    int const healer = ai::TankLoosePickupRank(true, false);
    CHECK(next < active && active < healer);

    // The same choice before and after enabling the option in a bot-led run.
    auto const decision = [](bool enabled, bool botLed) { return ai::TankLoosePickupEnabled(enabled, botLed) ? 3 : 2; };
    CHECK(decision(false, true) == decision(true, true));
    CHECK(decision(false, false) != decision(true, false));

    // Tanks only; every tank of a party or a raid.
    CHECK(Watchers(5, 1) == 1);
    CHECK(Watchers(40, 4) == 4);

    TankWatchFacts tank;
    tank.tank = true;
    CHECK(TankWatchesPlayers(tank));
    // The player's orders win.
    TankWatchFacts f = tank;
    f.stay = true;              // also a tank held at a stand: it stays there
    CHECK(!TankWatchesPlayers(f));
    f = tank;
    f.passive = true;
    CHECK(!TankWatchesPlayers(f));
    // A run a player leads is no bot-led one (botLedRun false): the tank watches him. A bot-led run's stand pulls and
    // holds are the run's own.
    f = tank;
    f.botLedRun = false;
    CHECK(TankWatchesPlayers(f));
    f.botLedRun = true;
    CHECK(!TankWatchesPlayers(f));
    std::cout << "  [PASS] only a free tank watches the players\n";

    CHECK(ai::PlayerOpeningPriorityActive(100, 8099));
    CHECK(!ai::PlayerOpeningPriorityActive(100, 8100));
    CHECK(ai::PlayerOpeningPriorityActive(UINT32_MAX - 1, 1));
    CHECK(ai::PlayerOpeningYieldsToHealer(0, 2));
    CHECK(ai::PlayerOpeningYieldsToHealer(1, 2));
    CHECK(!ai::PlayerOpeningYieldsToHealer(1, 1));
    CHECK(!ai::PlayerOpeningYieldsToHealer(2, 2));

    PlayerAttackerFacts enemy;
    enemy.alive = true;
    enemy.hostile = true;
    enemy.distanceYd = 30.0f;
    CHECK(PlayerAttackerCounts(enemy, 60.0f));
    PlayerAttackerFacts e = enemy;
    e.alive = false;
    CHECK(!PlayerAttackerCounts(e, 60.0f));
    e = enemy;
    e.hostile = false;
    CHECK(!PlayerAttackerCounts(e, 60.0f));
    e = enemy;
    e.leftAlone = true;         // evading, or a walk ignores it as unattackable
    CHECK(!PlayerAttackerCounts(e, 60.0f));
    e = enemy;
    e.distanceYd = 60.1f;       // beyond the normal scan range
    CHECK(!PlayerAttackerCounts(e, 60.0f));
    std::cout << "  [PASS] dead, friendly, evading and far enemies do not count\n";

    // One fresh read per enemy, never one per tick.
    int noticed = 0;
    CHECK(!NewPlayerAttacker(std::vector<int>{}, noticed));
    CHECK(NewPlayerAttacker(std::vector<int>{ 7 }, noticed));
    CHECK(!NewPlayerAttacker(std::vector<int>{ 7 }, noticed));
    CHECK(!NewPlayerAttacker(std::vector<int>{ 9, 7 }, noticed));
    CHECK(NewPlayerAttacker(std::vector<int>{ 9 }, noticed));
    CHECK(!NewPlayerAttacker(std::vector<int>{ 9 }, noticed));
    // The players are free again: the next hit is new, the same enemy's too.
    CHECK(!NewPlayerAttacker(std::vector<int>{}, noticed));
    CHECK(NewPlayerAttacker(std::vector<int>{ 9 }, noticed));
    std::cout << "  [PASS] an enemy is noticed once\n";

    std::cout << "All tank / player pull policy tests passed.\n";
    return 0;
}
