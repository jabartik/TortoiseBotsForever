// Standalone check for ai/playerbot/policy/combat/MoveOutCollisionPolicy.h's loot-walk guard (MoveToLootAction):
// a bot's own walk to loot in a dungeon or raid is refused when it ends in or passes inside an idle pack's waking range
// plus 2 yd, a pack wandering into a walk under way is refused, a walk under way is asked again at most once a second,
// and an ordered loot or the open world skips the guard.
//   g++ -std=c++17 -O0 -I. -Iruntime tools/test_loot_walk_wake_policy.cpp -o /tmp/test_loot_walk_wake_policy
#include "../ai/playerbot/policy/combat/MoveOutCollisionPolicy.h"
#include "../ai/playerbot/policy/loot/LootRollPolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

namespace
{
StandPullWalkPoint P(float x, float y, float z = 0.0f)
{
    return StandPullWalkPoint{x, y, z};
}

StandPullIdlePack Pack(float x, float y, float radius, float z = 0.0f)
{
    return StandPullIdlePack{x, y, radius, z};
}

std::vector<StandPullWalkPoint> Route(std::initializer_list<StandPullWalkPoint> points)
{
    return std::vector<StandPullWalkPoint>(points);
}

bool Refused(std::vector<StandPullWalkPoint> const& route, std::vector<StandPullIdlePack> const& packs)
{
    return MoveOutCollisionRouteRefused(route, packs.data(), packs.size());
}
}

int main()
{
    std::cout << "Starting TortoiseBots loot-walk wake tests...\n";

    // Measured Scholomance step 246: bot at 195,104, corpse at 196,89, idle pack at 196,78 with waking range 18.
    // The walk from the bot to the corpse enters the pack's range (18 + 2 yd) and is refused; the next corpse beside
    // the bot is accepted.
    {
        auto const measured = Route({ P(195, 104), P(196, 89) });
        std::vector<StandPullIdlePack> const pack{ Pack(196, 78, 18) };
        CHECK(Refused(measured, pack));
        auto const nextCorpse = Route({ P(195, 104), P(191, 103) });
        CHECK(!Refused(nextCorpse, pack));
    }

    // A corpse beside the bot with a pack 40 yd away is accepted.
    {
        auto const beside = Route({ P(195, 104), P(195.5f, 104) });
        std::vector<StandPullIdlePack> const pack{ Pack(195, 64, 18) };
        CHECK(!Refused(beside, pack));
    }

    // Already walking, a pack wanders into the way: the route from where the bot now stands to the corpse is refused.
    {
        auto const underWay = Route({ P(195.5f, 101), P(196, 89) });
        std::vector<StandPullIdlePack> const wandered{ Pack(196, 84, 18) };
        CHECK(Refused(underWay, wandered));
    }

    // The question while a walk is under way is asked at most once per second; a new target is asked at once.
    {
        CHECK(kLootWalkWakeRecheckMs == 1000);
        CHECK(!LootWalkWakeQuestionDue(true, true, 1000, 1999));
        CHECK(LootWalkWakeQuestionDue(true, true, 1000, 2000));
        CHECK(LootWalkWakeQuestionDue(false, true, 1000, 1500));
        CHECK(LootWalkWakeQuestionDue(true, false, 1000, 1500));
    }

    // The guard is for dungeons and raids only and never for an ordered loot; an own walk there is judged.
    {
        CHECK(LootWalkWakeGuardApplies(true, false));
        CHECK(!LootWalkWakeGuardApplies(false, false)); // open world unchanged
        CHECK(!LootWalkWakeGuardApplies(true, true));   // player/commander order or the run's own loot row
    }

    // A guarded own walk sleeps at most 1 s at a time; only the spline it launched is its own.
    {
        CHECK(kWonLootPackHoldSec == 20);
        CHECK(LootWalkWakeSleepMs(3000) == 1000);
        CHECK(LootWalkWakeSleepMs(400) == 400);
        CHECK(LootWalkOwnSpline(true, true, 7, true, 7));
        CHECK(!LootWalkOwnSpline(true, true, 7, true, 9));  // a run's walk replaced it
        CHECK(!LootWalkOwnSpline(true, true, 0, true, 0));
        CHECK(!LootWalkOwnSpline(false, true, 7, true, 7));
    }

    std::cout << "All loot-walk wake tests passed.\n";
    return 0;
}
