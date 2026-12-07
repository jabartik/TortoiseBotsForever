// Standalone test of the long-stuck rescue rules (ai/playerbot/policy/travel/LongStuckRescuePolicy.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_long_stuck_rescue_policy.cpp -o /tmp/test_long_stuck_rescue_policy && /tmp/test_long_stuck_rescue_policy
//
// The rescue chain swaps the bot's position for a graveyard, its spawn or its homebind, and all three are
// continent maps. The fallback pick stays as it was (graveyard first, homebind only when the graveyard is
// no rescue); the new rule is that a bot standing in a dungeon or raid is never a rescue target at all:
// its party's run owns the way out, and the abandoned-instance sweep takes a bot nobody keeps.
#include "ai/playerbot/policy/travel/LongStuckRescuePolicy.h"

#include <cstdio>

using ai::LongStuckFallbackTarget;
using ai::PickLongStuckFallbackTarget;
using ai::StuckRescueMayRelocate;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main()
{
    // The world rescue keeps its old target order.
    CHECK(PickLongStuckFallbackTarget(false, true, 500.0f, 5000.0f) == LongStuckFallbackTarget::None);
    CHECK(PickLongStuckFallbackTarget(true, true, 500.0f, 5000.0f) == LongStuckFallbackTarget::Graveyard);
    CHECK(PickLongStuckFallbackTarget(true, true, 50.0f, 5000.0f) == LongStuckFallbackTarget::Homebind);
    CHECK(PickLongStuckFallbackTarget(true, true, 50.0f, 50.0f) == LongStuckFallbackTarget::None);
    CHECK(PickLongStuckFallbackTarget(true, false, 0.0f, 150.0f) == LongStuckFallbackTarget::Homebind);
    // The 100-yd relocation floor is exact: 100 yd is not a rescue, just past it is.
    CHECK(PickLongStuckFallbackTarget(true, true, 100.0f, 5000.0f) == LongStuckFallbackTarget::Homebind);
    CHECK(PickLongStuckFallbackTarget(true, true, 100.5f, 5000.0f) == LongStuckFallbackTarget::Graveyard);

    // A world bot may be relocated by the rescue chain.
    CHECK(StuckRescueMayRelocate(false));

    // A bot standing in a dungeon or raid never is, however good the graveyard would be. This is the
    // shape of the run's lead: a still bot in an instance is the run's, not the world rescue's.
    CHECK(!StuckRescueMayRelocate(true));
    if (StuckRescueMayRelocate(true))
        std::printf("FAIL the instance guard lets a dungeon or raid bot be relocated to a continent map\n");

    if (g_fail)
    {
        std::printf("RESULT: FAIL (%d of %d checks)\n", g_fail, g_checks);
        return 1;
    }
    std::printf("RESULT: PASS (%d checks)\n", g_checks);
    return 0;
}
