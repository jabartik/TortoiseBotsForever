#include "../ai/playerbot/PlayerSwimFollowPolicy.h"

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
    using Move = PlayerSwimMove;
    struct Case
    {
        bool wet, combat, stay, botLed, noPath, direct, trail, canRescue;
        unsigned elapsed;
        Move want;
    };
    Case const cases[] = {
        {true, false, false, false, true, true, true, true, 20000, Move::Direct},
        {true, false, false, false, true, false, true, true, 20000, Move::Trail},
        {true, false, false, false, true, false, false, true, 19999, Move::Wait},
        {true, false, false, false, true, false, false, true, 20000, Move::Rescue},
        {true, false, false, false, true, false, false, false, 20000, Move::Wait},
        {false, false, false, false, true, true, true, true, 20000, Move::Usual},
        {true, true, false, false, true, true, true, true, 20000, Move::Usual},
        {true, false, true, false, true, true, true, true, 20000, Move::Usual},
        {true, false, false, true, true, true, true, true, 20000, Move::Usual},
        {true, false, false, false, false, true, true, true, 20000, Move::Usual},
    };
    for (auto const& c : cases)
    {
        PlayerSwimTrail trail;
        trail.blockedSince = 1;
        bool triedTrail = false;
        auto const move = trail.Choose(c.wet, c.combat, c.stay, c.botLed, c.noPath, c.canRescue, 1 + c.elapsed,
            [&] { return c.direct; }, [&] { triedTrail = true; return c.trail; });
        CHECK(move == c.want);
        CHECK(triedTrail == (move != Move::Direct && move != Move::Usual));
    }

    PlayerSwimTrail trail;
    trail.Record({0, 0, 0});
    trail.Record({0, 0, -4});
    CHECK(trail.end == 1);
    trail.Record({0, 0, -5});
    trail.Record({5, 0, -5});
    trail.Record({10, 0, -5});
    auto const clear = [](FollowTrailPoint const&) { return true; };
    auto const* first = trail.Waypoint({0, 0, -6}, 1.5f, clear);
    CHECK(first && first->x == 5);
    auto const rock = [](FollowTrailPoint const& point) { return point.x != 5; };
    CHECK(!trail.Waypoint({0, 0, -6}, 1.5f, rock));
    auto const* second = trail.Waypoint({5, 0, -5}, 1.5f, clear);
    CHECK(second && second->x == 10);

    for (int x = 15; x <= 250; x += 5)
        trail.Record({static_cast<float>(x), 0, -5});
    CHECK(trail.end - trail.Begin() == 40 && trail.Last()->x == 250);
    trail.Record({400, 0, -5});
    CHECK(trail.end == 1 && trail.Last()->x == 400 && !trail.next && !trail.sharedWater);
}
