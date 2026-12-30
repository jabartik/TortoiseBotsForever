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
