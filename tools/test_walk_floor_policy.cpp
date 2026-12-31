// Standalone test. Compile with g++ -std=c++17 -Wall -Wextra tools/test_walk_floor_policy.cpp.
#include "../forever/src/host/run/TbWalkFloorPolicy.h"

#include <cstdio>
#include <cstdlib>
#include <initializer_list>

using namespace ai;

#define CHECK(expr) do { \
    if (!(expr)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); std::exit(1); } \
} while (0)

template <typename Height>
bool Ledge(std::initializer_list<WalkFloorPoint> path, Height height, int* reads = nullptr)
{
    WalkFloorClimb climb;
    return JudgeWalkFloor(path.size(), [&](std::size_t i) { return path.begin()[i]; },
        [&](WalkFloorPoint p, float ceiling, float& floor)
        {
            if (reads)
                ++*reads;
            floor = height(p.x, ceiling);
            return floor <= ceiling && floor > -100.0f;
        }, climb);
}

int main()
{
    auto const step = [](float x, float ceiling) { return x >= 6.0f && ceiling >= 5.0f ? 5.0f : 0.0f; };
    CHECK(Ledge({{0, 0, 0}, {0.5f, 0, 5}}, step));
    CHECK(Ledge({{0, 0, 0}, {6, 0, 5}}, step));
    CHECK(Ledge({{0, 0, 0}, {2, 0, 1.5f}, {3, 0, 1.5f}, {4, 0, 3}, {6, 0, 5}}, step));
    CHECK(Ledge({{0, 0, 0}, {6, 0, 1}, {7, 0, 0}, {13, 0, 5}}, [](float, float) { return 0.0f; }));
    CHECK(!Ledge({{0, 0, 0}, {6, 0, 2.5f}}, step));
    CHECK(!Ledge({{0, 0, 0}, {6, 0, 5}}, [](float x, float) { return x * (5.0f / 6.0f); }));
    CHECK(!Ledge({{0, 0, 0}, {6, 0, 5}}, [](float x, float) { return std::floor(x * (5.0f / 6.0f)); }));
    CHECK(!Ledge({{0, 0, 5}, {6, 0, 5}}, [](float, float) { return -20.0f; }));
    CHECK(!Ledge({{0, 0, 5}, {6, 0, 9}}, [](float x, float ceiling)
        { float const deck = 5.0f + x * (4.0f / 6.0f); return ceiling >= deck ? deck : -20.0f; }));
    CHECK(!Ledge({{0, 0, 0}, {6, 0, 5}}, [](float, float) { return -100.0f; }));
    CHECK(!Ledge({{0, 0, 0}, {6, 0, 5}}, [](float x, float) { return x > 5.0f ? -100.0f : 0.0f; }));
    CHECK(!Ledge({{0, 0, 0}, {6, 0, 5}}, [](float x, float ceiling)
        { float const ramp = x * (5.0f / 6.0f); return x < 1 && ceiling >= ramp + 1.4f ? ramp + 1.4f : ramp; }));
    int reads = 0;
    CHECK(!Ledge({{0, 0, 0}, {100, 0, 5}}, step, &reads));
    CHECK(reads <= 60);
    reads = 0;
    CHECK(!Ledge({{0, 0, 0}, {10, 0, 1}, {20, 0, 2}, {30, 0, 3}, {40, 0, 4}}, step, &reads));
    CHECK(reads <= 60);

    WalkFloorHold hold;
    WalkFloorGoal const goal{1, 0, {10, 20, 30}};
    CHECK(DecideWalkFloor(2, true, hold, {}, 100) == WalkFloorDecision::Walk);
    CHECK(!WalkFloorEnabled(2, true));
    CHECK(!WalkFloorEnabled(0, false));
    CHECK(WalkFloorEnabled(1, false));
    CHECK(DecideWalkFloor(0, true, hold, goal, 100) == WalkFloorDecision::Walk);
    CHECK(hold.goal.run == 0);
    CHECK(DecideWalkFloor(1, true, hold, goal, 100) == WalkFloorDecision::Log);
    CHECK(hold.goal.run == 0);
    CHECK(DecideWalkFloor(2, true, hold, goal, 100) == WalkFloorDecision::Hold);
    CHECK(WalkFloorWaiting(hold, goal, 6099));
    CHECK(!WalkFloorWaiting(hold, goal, 6100));
    CHECK(DecideWalkFloor(2, true, hold, goal, 6100) == WalkFloorDecision::Release);
    CHECK(DecideWalkFloor(2, true, hold, goal, 6101) == WalkFloorDecision::Hold);
    CHECK(DecideWalkFloor(2, false, hold, goal, 6102) == WalkFloorDecision::Walk);
    CHECK(!WalkFloorWaiting(hold, goal, 6103));
    CHECK(DecideWalkFloor(2, true, hold, goal, 6104) == WalkFloorDecision::Hold);
    CHECK(!WalkFloorWaiting(hold, {2, 0, goal.point}, 6105));
    CHECK(!WalkFloorWaiting(hold, {1, 0, {15, 20, 30}}, 6105));
    CHECK(DecideWalkFloor(2, false, hold, goal, 12104) == WalkFloorDecision::Release);
    return 0;
}
