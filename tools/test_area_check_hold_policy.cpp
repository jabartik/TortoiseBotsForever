#include "../ai/playerbot/policy/combat/AreaCheckHoldPolicy.h"

#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::AreaCheckHeld;
using ai::TriggerCheckDue;

namespace
{
    // The bot cannot cast from `fromMs` up to (not including) `toMs`.
    struct Busy { int fromMs; int toMs; bool gcdOnly; };

    // An engine awake every 100 ms for `endMs`; returns the times the area check was made.
    std::vector<int> Checks(std::vector<Busy> const& busy, int endMs, int interval = 2)
    {
        std::vector<int> made;
        std::time_t last = 0;
        for (int ms = 0; ms < endMs; ms += 100)
        {
            bool cast = false;
            std::uint32_t gcd = 0;
            for (Busy const& b : busy)
                if (ms >= b.fromMs && ms < b.toMs)
                {
                    if (b.gcdOnly)
                        gcd = std::uint32_t(b.toMs - ms);
                    else
                        cast = true;
                }
            if (TriggerCheckDue(last, 1000 + ms / 1000, interval, AreaCheckHeld(cast, gcd)))
                made.push_back(ms);
        }
        return made;
    }

    bool Has(std::vector<int> const& made, int ms)
    {
        for (int m : made)
            if (m == ms)
                return true;
        return false;
    }
}

int main()
{
    CHECK(!AreaCheckHeld(false, 0));
    CHECK(AreaCheckHeld(true, 0));
    CHECK(AreaCheckHeld(false, 1));
    CHECK(AreaCheckHeld(true, 1500));

    struct Row
    {
        char const* name;
        std::vector<Busy> busy;
        int firstFreeMs; // the check must be made on this tick
    };
    std::vector<Row> const rows = {
        // A 2.9 s Frostbolt: the interval runs out inside the bar.
        { "cast bar", { { 100, 3000, false } }, 3000 },
        // The interval runs out inside an instant's global cooldown.
        { "global cooldown", { { 1900, 3400, true } }, 3400 },
        // Cast after cast: the check is made between two of them.
        { "two casts", { { 100, 2900, false }, { 3000, 6000, false } }, 2900 },
        // An own channel is an own cast too.
        { "channel", { { 100, 8200, false } }, 8200 },
    };
    for (Row const& row : rows)
    {
        std::vector<int> const made = Checks(row.busy, row.firstFreeMs + 100);
        if (!Has(made, row.firstFreeMs))
        {
            std::cerr << "row: " << row.name << "\n";
            CHECK(!"the check is made on the first free tick");
        }
        for (int ms : made)
            for (Busy const& b : row.busy)
                CHECK(ms < b.fromMs || ms >= b.toMs);
    }

    // An idle bot checks every 2 s, as before.
    CHECK((Checks({}, 10000) == std::vector<int>{ 0, 2000, 4000, 6000, 8000 }));
    // Never more checks than an idle bot makes, however the casts fall.
    CHECK(Checks({ { 200, 1700, true }, { 1800, 4700, false }, { 4800, 6300, true }, { 6400, 9300, false } }, 10000).size() <= 5);
    // A trigger that looks on every tick is not held.
    CHECK(Checks({ { 0, 1000, false } }, 1000, 1).size() == 10);

    std::cout << "area check hold policy tests passed\n";
    return 0;
}
