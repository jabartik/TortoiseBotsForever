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
    struct TimingCase
    {
        unsigned first, now;
        bool ready;
    };
    TimingCase const cases[] = {
        {0, 0, false}, {100, 5099, false}, {100, 5100, true}, {100, 20100, true},
        {UINT32_MAX - 999, 3999, false}, {UINT32_MAX - 999, 4000, true},
    };
    for (auto const& c : cases)
    {
        PlayerSwimTrail trail;
        CHECK(!trail.FailureReady(c.first));
        CHECK(trail.FailureReady(c.now) == c.ready);
        trail.ResetProgress();
        CHECK(!trail.FailureReady(c.now));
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
    auto const* aroundRock = trail.Waypoint({0, 0, -6}, 1.5f, rock);
    CHECK(aroundRock && aroundRock->x == 10);
    CHECK(!trail.Waypoint({0, 0, -6}, 1.5f, [](FollowTrailPoint const&) { return false; }));
    auto const* second = trail.Waypoint({6, 0, -5}, 1.5f, clear);
    CHECK(second && second->x == 10);

    for (int x = 15; x <= 250; x += 5)
        trail.Record({static_cast<float>(x), 0, -5});
    CHECK(trail.end - trail.Begin() == 40 && trail.Last()->x == 250);
    CHECK(!trail.FailureReady(1));
    trail.Record({400, 0, -5});
    CHECK(trail.end == 1 && trail.Last()->x == 400 && !trail.failedSince);
}
