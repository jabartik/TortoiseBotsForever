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
struct Bot
{
    bool swimming = false;
    int starts = 0;
    int stops = 0;

    void Update(bool liquid, float z, float floor, bool alive = true, bool teleported = false)
    {
        bool const next = TortoiseBots::swim::ShouldSwim(alive && liquid, swimming && !teleported, z, 10.0f, floor, 2.0f);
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

int main()
{
    Bot bot;
    bot.Update(false, 9.0f, 9.0f);
    bot.Update(true, 9.0f, 9.0f);
    CHECK(!bot.swimming && bot.starts == 0 && bot.stops == 0);

    bot.Update(true, 9.0f, 7.0f);
    for (int i = 0; i < 5; ++i)
        bot.Update(true, 9.0f, 7.0f);
    CHECK(bot.swimming && bot.starts == 1 && bot.stops == 0);

    for (int i = 0; i < 5; ++i)
    {
        bot.Update(true, 10.05f, 8.05f);
        bot.Update(true, 9.95f, 7.95f);
    }
    CHECK(bot.swimming && bot.starts == 1 && bot.stops == 0);
    bot.Update(true, 9.0f, 9.0f);
    CHECK(!bot.swimming && bot.starts == 1 && bot.stops == 1);

    bot.Update(true, 9.0f, 7.0f, true, true);
    CHECK(bot.swimming && bot.starts == 2 && bot.stops == 1);
    bot.Update(true, 9.0f, 8.05f, true, true);
    CHECK(!bot.swimming && bot.starts == 2 && bot.stops == 2);
    bot.Update(true, 9.0f, 7.0f);
    bot.Update(false, 11.0f, 7.0f, true, true);
    CHECK(!bot.swimming && bot.starts == 3 && bot.stops == 3);

    bot.Update(true, 9.0f, 7.0f);
    bot.Update(true, 11.0f, 7.0f);
    CHECK(!bot.swimming && bot.starts == 4 && bot.stops == 4);
    bot.Update(true, 9.0f, 7.0f);
    bot.Update(true, 9.0f, 7.0f, false);
    bot.Update(false, 11.0f, 7.0f, false, true);
    CHECK(!bot.swimming && bot.starts == 5 && bot.stops == 5);
    bot.Update(true, 9.0f, 7.0f);
    CHECK(bot.swimming && bot.starts == 6 && bot.stops == 5);
}
