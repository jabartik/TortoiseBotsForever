#include "../forever/src/host/TbSwimStatePolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

namespace
{
struct Bot
{
    bool swimming = false;
    int starts = 0;
    int stops = 0;

    void Update(bool inWater, float z, float floor, bool alive = true, bool underWater = false, bool hasLiquid = true)
    {
        bool const next = alive && (underWater ||
            (hasLiquid ? TortoiseBots::swim::ShouldSwim(inWater, z, 10.0f, floor, 2.0f, floor) : inWater));
        if (next == swimming)
            return;
        swimming = next;
        if (swimming)
            ++starts;
        else
            ++stops;
    }
};
}

static void TestTransitions()
{
    Bot bot;
    bot.Update(false, 13.0f, 13.0f, true, false, false);
    bot.Update(true, 9.0f, 9.0f);
    CHECK(!bot.swimming && bot.starts == 0 && bot.stops == 0);

    bot.Update(true, 9.0f, 7.0f);
    for (int i = 0; i < 5; ++i)
        bot.Update(true, 9.0f, 7.0f);
    CHECK(bot.swimming && bot.starts == 1 && bot.stops == 0);

    for (int i = 0; i < 5; ++i)
    {
        bot.Update(false, 11.2f, 7.0f);
        bot.Update(true, 9.95f, 7.0f);
    }
    CHECK(bot.swimming && bot.starts == 1 && bot.stops == 0);
    bot.Update(true, 9.0f, 9.0f);
    CHECK(!bot.swimming && bot.starts == 1 && bot.stops == 1);

    bot.Update(false, 11.0f, 7.0f);
    CHECK(bot.swimming && bot.starts == 2 && bot.stops == 1);
    bot.Update(false, 11.0f, 10.5f); // Ground under the feet on a bank or bridge.
    CHECK(!bot.swimming && bot.starts == 2 && bot.stops == 2);
    bot.Update(false, 9.0f, 0.0f, true, true, false); // Teleport into dynamic liquid with no terrain sample.
    CHECK(bot.swimming && bot.starts == 3 && bot.stops == 2);
    bot.Update(false, 13.0f, 13.0f, true, false, false); // Teleport onto land.
    CHECK(!bot.swimming && bot.starts == 3 && bot.stops == 3);

    bot.Update(true, 9.0f, 7.0f);
    bot.Update(false, 11.21f, 7.0f); // Jump out of the tolerance band.
    CHECK(!bot.swimming && bot.starts == 4 && bot.stops == 4);
    bot.Update(true, 9.0f, 7.0f);
    bot.Update(true, 9.0f, 7.0f, false);
    bot.Update(false, 9.0f, 7.0f, false, true); // Released while still in water.
    CHECK(!bot.swimming && bot.starts == 5 && bot.stops == 5);
    bot.Update(true, 9.0f, 7.0f);
    CHECK(bot.swimming && bot.starts == 6 && bot.stops == 5);
}

static void TestSubmergedLedge()
{
    using TortoiseBots::swim::ShouldSwim;
    CHECK(!ShouldSwim(true, 9.75f, 10.0f, 2.0f, 2.0f, 9.0f));
    CHECK(ShouldSwim(true, 9.75f, 10.0f, 2.0f, 2.0f, 8.5f));
    CHECK(ShouldSwim(true, 9.75f, 10.0f, 2.0f, 2.0f, 10.0f));
    CHECK(ShouldSwim(true, 8.75f, 10.0f, 2.0f, 2.0f, 7.75f));
}

static void TestBreathAscent()
{
    using TortoiseBots::swim::BreathSurfaceZ;
    CHECK(std::fabs(BreathSurfaceZ(true, -56.0f, -65.0f, 1.2f) + 56.72f) < 0.001f);
    CHECK(std::fabs(BreathSurfaceZ(true, -56.0f, -65.0f, 2.0f) + 57.2f) < 0.001f);
    CHECK(std::fabs(BreathSurfaceZ(true, -56.0f, -65.0f, 3.0f) + 57.8f) < 0.001f);
    CHECK(BreathSurfaceZ(true, 2.0f, 0.0f, 2.5f) == 0.5f);
    CHECK(BreathSurfaceZ(true, 1.5f, 0.0f, 2.0f) == 2.5f);
    CHECK(BreathSurfaceZ(true, 0.5f, 0.0f, 2.0f) == 1.5f);
    CHECK(BreathSurfaceZ(false, 0.0f, 0.0f, 2.0f) == 8.0f);
}

int main()
{
    TestTransitions();
    TestSubmergedLedge();
    TestBreathAscent();
}
