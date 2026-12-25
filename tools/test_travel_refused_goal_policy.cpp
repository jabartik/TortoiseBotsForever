#include "ai/playerbot/policy/travel/TravelRefusedGoalPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

static TravelSearchMiss Miss(TravelMemoPoint const& start, TravelMemoPoint const& goal, bool nodeRoute = false)
{
    TravelSearchMiss miss;
    miss.set = true;
    miss.start = start;
    miss.goal = goal;
    miss.answer = { nodeRoute, !nodeRoute, 0x08, "startwalk" };
    return miss;
}

int main()
{
    TravelMemoPoint const start{ 1, 101.0f, 201.0f, 11.0f };
    TravelMemoPoint const goal{ 1, 151.0f, 251.0f, 11.0f };

    // Only a search that gave no walk is a miss: a partial route that leads away is a walk as before.
    CHECK(TravelSearchGaveNoWalk(true, 0.0f));
    CHECK(TravelSearchGaveNoWalk(false, 0.0f));
    CHECK(TravelSearchGaveNoWalk(false, 1.0f));
    CHECK(!TravelSearchGaveNoWalk(false, 1.1f));
    CHECK(!TravelSearchGaveNoWalk(false, 9.0f)); // under 10 yd is a walk too

    // Nothing is remembered without a miss, or when the move walked after all.
    RefusedTravelGoals none;
    none.Remember(TravelSearchMiss(), false, 1000);
    CHECK(!none.Find(start, goal, false, 1001));
    none.Remember(Miss(start, goal), true, 1000);
    CHECK(!none.Find(start, goal, false, 1001));

    // Asked again within 60 s from about the same place: the same answer, with all that the failed search left.
    RefusedTravelGoals mine;
    mine.Remember(Miss(start, goal), false, 1000);
    TravelSearchAnswer const* held = mine.Find(start, goal, false, 1001);
    CHECK(held);
    CHECK(held->pathType == 0x08 && held->emptyRoute && !held->nodeRoute && held->routeFail == "startwalk");
    CHECK(mine.Find(start, goal, false, 60999));
    // Standing still is what is spared; a hop of 6 yd (the mesh hop onto the walking map) is searched at once.
    CHECK(mine.Find({ 1, 102.9f, 201.0f, 12.9f }, goal, false, 2000));
    CHECK(!mine.Find({ 1, 107.0f, 201.0f, 11.0f }, goal, false, 2000));

    // After 60 s it is searched again.
    CHECK(!mine.Find(start, goal, false, 61000));

    // From another place, for another goal, or by the other kind of search.
    CHECK(!mine.Find({ 1, 103.5f, 201.0f, 11.0f }, goal, false, 2000));
    CHECK(!mine.Find({ 1, 101.0f, 201.0f, 13.5f }, goal, false, 2000));
    CHECK(!mine.Find({ 0, 101.0f, 201.0f, 11.0f }, goal, false, 2000));
    CHECK(!mine.Find(start, { 1, 153.0f, 251.0f, 11.0f }, false, 2000));
    CHECK(!mine.Find(start, goal, true, 2000));

    // A hop, teleport or rescue forgets: the very spot is searched again.
    RefusedTravelGoals hopped;
    hopped.Remember(Miss(start, goal), false, 1000);
    CHECK(hopped.Find(start, goal, false, 1001));
    hopped.Clear();
    CHECK(!hopped.Find(start, goal, false, 1001));

    // Each bot's own: another bot on the very spot has its own table and searches.
    RefusedTravelGoals other;
    CHECK(!other.Find(start, goal, false, 1001));

    // The millisecond clock wraps.
    RefusedTravelGoals wrapped;
    wrapped.Remember(Miss(start, goal), false, 0xFFFFFF00u);
    CHECK(wrapped.Find(start, goal, false, 100));
    CHECK(!wrapped.Find(start, goal, false, 60000));

    // Table full: the oldest goes.
    RefusedTravelGoals full;
    for (std::uint32_t i = 0; i < kRefusedGoalSlots; ++i)
        full.Remember(Miss(start, { 1, 1000.0f + 10.0f * i, 251.0f, 11.0f }), false, 1000 + i);
    full.Remember(Miss(start, goal), false, 2000);
    CHECK(full.Find(start, goal, false, 2001));
    CHECK(!full.Find(start, { 1, 1000.0f, 251.0f, 11.0f }, false, 2001));
    CHECK(full.Find(start, { 1, 1010.0f, 251.0f, 11.0f }, false, 2001));

    // A goal keeps one entry, the newest start, also when an older entry has run out before it.
    RefusedTravelGoals one;
    one.Remember(Miss(start, { 1, 1000.0f, 251.0f, 11.0f }), false, 1000);
    one.Remember(Miss(start, goal), false, 30000);
    one.Remember(Miss({ 1, 300.0f, 201.0f, 11.0f }, goal), false, 62000);
    CHECK(!one.Find(start, goal, false, 62001));
    CHECK(one.Find({ 1, 300.0f, 201.0f, 11.0f }, goal, false, 62001));

    // A player's order, a player's bot, a dungeon, water and a transport are always searched.
    CHECK(TravelGoalMemoryApplies({}));
    for (int i = 0; i < 5; ++i)
    {
        TravelGoalAsk ask;
        bool* const flags[5] = { &ask.realPlayer, &ask.ordered, &ask.instanced, &ask.inWater, &ask.onTransport };
        *flags[i] = true;
        CHECK(!TravelGoalMemoryApplies(ask));
    }

    std::cout << "RESULT: PASS (test_travel_refused_goal_policy)\n";
    return 0;
}
