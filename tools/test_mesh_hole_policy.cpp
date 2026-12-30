#include "../runtime/MeshHolePolicy.h"

#include <cassert>

using namespace TortoiseBots::MeshHole;

int main()
{
    Point const goal{-183.5f, 2222.0f, 80.1f};
    Hole const* const hole = FindHole(33, goal);
    assert(hole && hole->id == 5);
    assert(FindHole(33, {-186.8f, 2223.6f, 79.8f}) == hole);
    assert(!FindHole(33, {-194.0f, 2218.0f, 79.8f}));
    assert(!FindHole(33, {goal.x, goal.y, 77.0f}));
    assert(!FindHole(34, goal));
    // The ledge at the ramp's foot has bad cells beside it: box 10 covers it.
    assert(FindHole(33, {-164.3f, 2231.2f, 79.8f})->id == 10);
    for (Hole const& each : kShadowfangKeepHoles)
        for (std::size_t i = 0; i < each.exitCount; ++i)
            assert(!FindHole(33, each.exits[i])); // an exit is never inside another box
    assert(FindHole(33, {-198.0f, 2228.0f, 80.0f})->id == 1);
    assert(FindHole(33, {-183.0f, 2210.7f, 79.8f})->id == 4);

    Point const west{-195.0f, 2222.0f, 79.8f}, east{-170.0f, 2222.0f, 79.8f};
    assert(ExitForGoal(*hole, west, goal).x == -188.0f);
    assert(ExitForGoal(*hole, east, goal).x == -176.0f);
    assert(ExitForGoal(*hole, goal, goal).x == -186.0f);
    auto const clear = [](Point const&) { return true; };
    assert(ExitForBot(*hole, goal, east, clear)->x == -176.0f);
    assert(ExitForBot(*hole, goal, east, [](Point const& p) { return p.x != -176.0f; })->x == -186.0f);
    assert(!ExitForBot(*hole, goal, east, [](Point const&) { return false; }));

    Point const saved{-186.8f, 2223.6f, 79.8f};
    Point const& westExit = hole->exits[1];
    Point const& eastExit = hole->exits[2];
    assert(std::abs(saved.Distance(eastExit) - 11.24f) < 0.005f);
    assert(std::abs(saved.Distance(westExit) - 3.32f) < 0.005f);
    assert(ExitForBot(*hole, saved, saved, clear) == &westExit);
    assert(ExitForBot(*hole, saved, saved, [&](Point const& p) { return &p == &eastExit; }) == &eastExit);
    assert(!ExitForBot(*hole, saved, saved, [](Point const&) { return false; }));
    assert(&ExitForGoal(*hole, east, saved) == &eastExit);

    for (Hole const& each : kShadowfangKeepHoles)
        for (float x = std::ceil(each.low.x); x <= each.high.x; ++x)
            for (float y = std::ceil(each.low.y); y <= each.high.y; ++y)
                for (float z = std::ceil(each.low.z); z <= each.high.z; ++z)
                    for (unsigned free = 0; free < (1u << each.exitCount); ++free)
                    {
                        Point const from{x, y, z};
                        Point const* expected = nullptr;
                        float bestLength = std::numeric_limits<float>::infinity();
                        for (std::size_t i = 0; i < each.exitCount; ++i)
                        {
                            Point const& exit = each.exits[i];
                            float const length = from.Distance(exit) + exit.Distance(east);
                            if ((free & (1u << i)) && length < bestLength)
                            {
                                expected = &exit;
                                bestLength = length;
                            }
                        }
                        assert(ExitForBot(each, from, east, [&](Point const& exit) {
                            return (free & (1u << (&exit - each.exits))) != 0;
                        }) == expected);
                    }
}
