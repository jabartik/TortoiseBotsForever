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
        CHECK(!c.OpenerOver(115));
        CHECK(c.OpenerOver(120));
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
        CHECK(!c.OpenerOver(120));
        CHECK(c.OpenerOver(126));
    }
    // Never seen a fight: closed.
    {
        MageFightClock c;
        CHECK(!c.OpenerOver(1000));
        CHECK(c.Elapsed(1000) == 0);
    }
    // Relevance order for frost: 4 -> flamestrike first, 5 and 8 -> blizzard first.
    CHECK(!FrostBlizzardOutranksFlamestrike(4));
    CHECK(FrostBlizzardOutranksFlamestrike(5));
    CHECK(FrostBlizzardOutranksFlamestrike(8));

    std::puts("test_mage_fight_clock_policy: ALL PASSED");
    return 0;
}
