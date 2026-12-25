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

int main()
{
    TravelMemoPoint const start{ 1, 101.0f, 201.0f, 11.0f };
    TravelMemoPoint const goal{ 1, 151.0f, 251.0f, 11.0f };
    std::uint32_t type = 0;

    // A refused goal asked again within 60 s, by the same bot from about the same place.
    RefusedTravelGoals table;
    CHECK(!table.Refused(7, start, goal, 1000, type));
    table.Remember(7, start, goal, 0x04, 1000);
    CHECK(table.Refused(7, start, goal, 1001, type));
    CHECK(type == 0x04);
    CHECK(table.Refused(7, start, goal, 60999, type));
    // 9 yd on, over the cell edge: still the same bot's place.
    CHECK(table.Refused(7, { 1, 110.0f, 201.0f, 11.0f }, goal, 2000, type));

    // After 60 s it is searched again.
    CHECK(!table.Refused(7, start, goal, 61000, type));

    // From another place: more than 10 yd on, or another floor.
    CHECK(!table.Refused(7, { 1, 112.0f, 201.0f, 11.0f }, goal, 2000, type));
    CHECK(!table.Refused(7, { 1, 101.0f, 201.0f, 25.0f }, goal, 2000, type));
    CHECK(!table.Refused(7, { 0, 101.0f, 201.0f, 11.0f }, goal, 2000, type));
    // Another goal is searched.
    CHECK(!table.Refused(7, start, { 1, 160.0f, 251.0f, 11.0f }, 2000, type));

    // Another bot: the same start cell and goal cell count, 9 yd in the next cell does not.
    CHECK(table.Refused(8, { 1, 109.0f, 209.0f, 19.0f }, goal, 2000, type));
    CHECK(!table.Refused(8, { 1, 110.0f, 201.0f, 11.0f }, goal, 2000, type));

    // The millisecond clock wraps.
    RefusedTravelGoals wrapped;
    wrapped.Remember(7, start, goal, 0x08, 0xFFFFFF00u);
    CHECK(wrapped.Refused(7, start, goal, 100, type));
    CHECK(!wrapped.Refused(7, start, goal, 60000, type));

    // Table full: the oldest entry goes, the others and the new one stay.
    RefusedTravelGoals full;
    for (std::uint32_t i = 0; i < kRefusedGoalSlots; ++i)
        full.Remember(100 + i, start, { 1, 1000.0f + 10.0f * i, 251.0f, 11.0f }, 0x04, 1000 + i);
    full.Remember(7, start, goal, 0x04, 2000);
    CHECK(full.Refused(7, start, goal, 2001, type));
    CHECK(!full.Refused(100, start, { 1, 1000.0f, 251.0f, 11.0f }, 2001, type));
    CHECK(full.Refused(101, start, { 1, 1010.0f, 251.0f, 11.0f }, 2001, type));

    // The same bot and goal keep one entry: asking it from many places does not push the others out.
    RefusedTravelGoals one;
    one.Remember(9, start, goal, 0x04, 1000);
    for (std::uint32_t i = 0; i < 2 * kRefusedGoalSlots; ++i)
        one.Remember(7, { 1, 100.0f * i, 0.0f, 0.0f }, goal, 0x04, 1001);
    CHECK(one.Refused(9, start, goal, 1002, type));

    // A player's order, a player's bot, a dungeon, water and a transport are always searched.
    CHECK(TravelGoalMemoryApplies({}));
    TravelGoalAsk ask;
    ask.ordered = true;
    CHECK(!TravelGoalMemoryApplies(ask));
    ask = {};
    ask.realPlayer = true;
    CHECK(!TravelGoalMemoryApplies(ask));
    ask = {};
    ask.instanced = true;
    CHECK(!TravelGoalMemoryApplies(ask));
    ask = {};
    ask.inWater = true;
    CHECK(!TravelGoalMemoryApplies(ask));
    ask = {};
    ask.onTransport = true;
    CHECK(!TravelGoalMemoryApplies(ask));

    // A goal that is reached is not remembered, however slow its search was: the verdict has no time in it.
    CHECK(TravelSearchReached(true, 0.0f));
    CHECK(TravelSearchReached(true, 4.9f));
    CHECK(!TravelSearchReached(true, 5.1f));   // partial or cut off
    CHECK(!TravelSearchReached(false, 0.0f));  // no path

    std::cout << "RESULT: PASS (test_travel_refused_goal_policy)\n";
    return 0;
}
