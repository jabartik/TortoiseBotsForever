#include "../forever/src/host/TbSwimStatePolicy.h"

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
enum LiquidStatus : unsigned
{
    WaterWalk = 0x02,
    OceanFloor = 0x10,
};

struct Bot
{
    bool swimming = false;
    bool pointMove = false;
    bool splineRunning = false;
    unsigned liquidStatus = 0;
    bool waterWalking = false;
    int starts = 0;
    int stops = 0;

    void Update(bool inWater, float z, float floor, bool alive = true, bool underWater = false, bool hasLiquid = true)
    {
        bool const touchesWater = inWater || underWater || ((liquidStatus & WaterWalk) != 0 && !waterWalking);
        if (alive && swimming && TortoiseBots::swim::KeepSwimWhileMoving(touchesWater, pointMove, splineRunning))
            return;
        bool const deepEnough = hasLiquid ? TortoiseBots::swim::ShouldSwim(inWater, z, 10.0f, floor, 2.0f, floor) : inWater;
        bool const next = alive && (underWater || (deepEnough && (inWater || !waterWalking)));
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

static void TestShallowMovement()
{
    Bot bot;
    bot.Update(true, 9.0f, 7.0f);

    bot.pointMove = true;
    bot.Update(true, 9.0f, 9.0f);
    CHECK(bot.swimming && bot.starts == 1 && bot.stops == 0);

    bot.pointMove = false;
    bot.splineRunning = true;
    bot.Update(true, 9.0f, 9.0f);
    CHECK(bot.swimming && bot.starts == 1 && bot.stops == 0);

    bot.splineRunning = false;
    bot.Update(true, 9.0f, 9.0f);
    bot.Update(true, 9.0f, 9.0f);
    CHECK(!bot.swimming && bot.starts == 1 && bot.stops == 1);

    bot.Update(true, 9.0f, 7.0f);
    bot.splineRunning = true;
    bot.Update(false, 11.0f, 10.5f);
    bot.Update(false, 11.0f, 10.5f);
    CHECK(!bot.swimming && bot.starts == 2 && bot.stops == 2);
}

static void TestSurfaceMovement()
{
    Bot bot;
    bot.Update(true, 9.0f, 7.0f);
    bot.pointMove = true;
    bot.liquidStatus = WaterWalk | OceanFloor;
    bot.Update(false, 10.0f, 9.5f);
    CHECK(bot.swimming && bot.starts == 1 && bot.stops == 0);

    bot.waterWalking = true;
    bot.liquidStatus = 0;
    bot.Update(false, 8.0f, 7.0f, true, true);
    CHECK(bot.swimming && bot.starts == 1 && bot.stops == 0);

    bot.liquidStatus = WaterWalk;
    bot.Update(false, 10.0f, 7.0f);
    bot.Update(false, 10.0f, 7.0f);
    CHECK(!bot.swimming && bot.starts == 1 && bot.stops == 1);
}

int main()
{
    TestTransitions();
    TestSubmergedLedge();
    TestShallowMovement();
    TestSurfaceMovement();
}
