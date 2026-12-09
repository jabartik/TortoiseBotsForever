// Standalone test for the farm leg's escape rule when a death zone has no
// reachable flight master (forever/src/host/TbHostGuildOrderFarmPure.h).
#include "../forever/src/host/TbHostGuildOrderFarmPure.h"

#include <cstdint>
#include <cstdio>

using namespace tbhost::guild_order_farm;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

int main()
{
    {
        // Only a zone the death rule asked to leave, with no flight plan,
        // before the bot stands on it, is a hearth case: a planned flight
        // already escapes, an arrival is not an escape, and a healthy zone
        // never hears of the stone.
        CHECK(HearthEscapeWanted(true, false, false));
        CHECK(!HearthEscapeWanted(true, true, false));
        CHECK(!HearthEscapeWanted(true, false, true));
        CHECK(!HearthEscapeWanted(false, false, false));
        CHECK(!HearthEscapeWanted(false, true, false));
        CHECK(!HearthEscapeWanted(false, false, true));
    }
    {
        // The settle window holds the leg while the cast lands, then gives it
        // back; a trip that never hearths has no window at all.
        CHECK(!HearthEscapeSettling(100000, 0));
        CHECK(HearthEscapeSettling(100000, 90000));
        CHECK(HearthEscapeSettling(100000 + kHearthEscapeSettleMs - 1, 100000));
        CHECK(!HearthEscapeSettling(100000 + kHearthEscapeSettleMs, 100000));
        CHECK(!HearthEscapeSettling(100000 + kHearthEscapeSettleMs + 5000, 100000));
        // The ms clock wraps; the subtraction stays inside the window.
        CHECK(HearthEscapeSettling(100, std::uint32_t(0) - 1000));
        CHECK(!HearthEscapeSettling(100 + kHearthEscapeSettleMs, std::uint32_t(0) - 1000));
    }

    if (failures)
        std::printf("%d hearth-escape checks failed\n", failures);
    return failures ? 1 : 0;
}
