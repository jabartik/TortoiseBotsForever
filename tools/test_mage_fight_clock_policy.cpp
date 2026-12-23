// Standalone test for the mage area-spell fight clock.
//   g++ -std=c++17 -Wall -Wextra tools/test_mage_fight_clock_policy.cpp -o /tmp/test_mage_fight_clock
#include "../ai/playerbot/policy/class/MageFightClockPolicy.h"

#include <cstdio>
#include <cstdlib>

using namespace ai;

#define CHECK(cond) do { \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

int main()
{
    // Re-entries every 5 s inside one fight: Blizzard allowed 10 s after the first engage.
    {
        MageFightClock c;
        for (std::time_t t = 100; t <= 111; ++t)
            c.Touch(t); // combat ticks, with re-entries among them
        CHECK(c.start == 100);
        CHECK(c.Elapsed(111) == 11);
        CHECK(c.OpenerOver(111));
        CHECK(!c.OpenerOver(110)); // exactly 10 s is not over yet (> 10)
    }
    // Touches 4 s apart (re-entry with a short gap) do not restart it.
    {
        MageFightClock c;
        c.Touch(100);
        c.Touch(104);
        c.Touch(108);
        c.Touch(112);
        CHECK(c.start == 100);
        CHECK(c.OpenerOver(112));
    }
    // A pull order (engage touch) inside the fight leaves it alone.
    {
        MageFightClock c;
        c.Touch(100);
        c.Touch(103);
        c.Touch(103); // pull order in the same second
        c.Touch(106);
        CHECK(c.start == 100);
    }
    // 6 s out of combat: a new fight, a new clock.
    {
        MageFightClock c;
        c.Touch(100);
        c.Touch(103);
        c.Touch(109); // gap 6 s
        CHECK(c.start == 109);
        CHECK(!c.OpenerOver(113));
        for (std::time_t t = 110; t <= 120; ++t)
            c.Touch(t);
        CHECK(c.start == 109);
        CHECK(c.OpenerOver(120));
    }
    // The last fight ended 28 s ago and a new pack is on a hunter's pet, not observed yet: closed, then its own 10 s.
    {
        MageFightClock c;
        c.Touch(100);
        c.Touch(102);
        CHECK(!c.OpenerOver(131));
        c.Touch(131);
        CHECK(c.start == 131);
        for (std::time_t t = 132; t <= 142; ++t)
            c.Touch(t);
        CHECK(!c.OpenerOver(141));
        CHECK(c.OpenerOver(142));
    }
    // A long fight seen 4 s ago is still open, 5 s ago it is over.
    {
        MageFightClock c;
        for (std::time_t t = 100; t <= 120; ++t)
            c.Touch(t);
        CHECK(c.OpenerOver(124));
        CHECK(!c.OpenerOver(125));
    }
    // Gap of exactly 5 s starts a new fight; 4 s does not.
    {
        MageFightClock c;
        c.Touch(100);
        c.Touch(104);
        CHECK(c.start == 100);
        c.Touch(109);
        CHECK(c.start == 109);
    }
    // An 8 s channel: the clock is touched on every update (not only on decision turns), so no restart.
    {
        MageFightClock c;
        for (std::time_t t = 100; t <= 112; ++t)
            c.Touch(t);
        CHECK(c.start == 100);
        CHECK(c.OpenerOver(112));
    }
    // A pre-combat approach never touches the clock: still closed at 15 s, opens 10 s after real combat starts.
    {
        MageFightClock c;
        CHECK(!c.OpenerOver(115));
        c.Touch(115);
        CHECK(!c.OpenerOver(119));
        for (std::time_t t = 116; t <= 126; ++t)
            c.Touch(t);
        CHECK(c.OpenerOver(126));
    }
    // Never seen a fight: closed.
    {
        MageFightClock c;
        CHECK(!c.OpenerOver(1000));
        CHECK(c.Elapsed(1000) == 0);
    }
    // Frost packs: the Blizzard row applies from 5 targets (4 stays Flamestrike first).
    CHECK(kFrostBlizzardPackTargets == 5);

    // Group fight. Tank in combat, mage idle 10 s, then ready: Blizzard allowed at once.
    {
        MageFightMemberFacts tank;
        tank.alive = tank.sameMap = tank.inCombat = tank.enemyAttacksMember = true;
        tank.distance = 20.0f;
        MageFightClock c;
        for (std::time_t t = 100; t <= 111; ++t)
        {
            CHECK(MageFightObserved(false, &tank, 1));
            c.Touch(t);
        }
        CHECK(c.OpenerOver(111)); // the mage was idle (not in combat) the whole time
    }
    // Tank fights 100 yd away: not this mage's fight.
    {
        MageFightMemberFacts tank;
        tank.alive = tank.sameMap = tank.inCombat = tank.enemyAttacksMember = true;
        tank.distance = 100.0f;
        CHECK(!MageFightObserved(false, &tank, 1));
    }
    // A player of the group fights alone: same fight.
    {
        MageFightMemberFacts player;
        player.alive = player.sameMap = player.inCombat = player.enemyAttacksMember = true;
        player.distance = 30.0f;
        CHECK(MageFightObserved(false, &player, 1));
    }
    // Pull order given, nobody hit yet: no member in combat, clock not started.
    {
        MageFightMemberFacts tank;
        tank.alive = tank.sameMap = true;
        tank.distance = 10.0f;
        MageFightClock c;
        CHECK(!MageFightObserved(false, &tank, 1));
        CHECK(!c.OpenerOver(150) && c.start == 0);
    }
    // Other map / dead / no enemy on a member: no fight. The mage's own combat always counts.
    {
        MageFightMemberFacts m;
        m.alive = m.sameMap = m.inCombat = m.enemyAttacksMember = true;
        m.distance = 5.0f;
        MageFightMemberFacts other = m; other.sameMap = false;
        MageFightMemberFacts dead = m; dead.alive = false;
        MageFightMemberFacts calm = m; calm.enemyAttacksMember = false;
        CHECK(!MageFightObserved(false, &other, 1));
        CHECK(!MageFightObserved(false, &dead, 1));
        CHECK(!MageFightObserved(false, &calm, 1));
        CHECK(MageFightObserved(true, &other, 1));
        CHECK(!MageFightObserved(false, nullptr, 0)); // solo, not in combat
    }
    // Observation gate: at most every 250 ms.
    {
        MageFightObserveGate g;
        CHECK(g.Due(1000));
        CHECK(!g.Due(1100));
        CHECK(g.Due(1250));
        CHECK(!g.Due(1400));
    }

    std::puts("test_mage_fight_clock_policy: ALL PASSED");
    return 0;
}
