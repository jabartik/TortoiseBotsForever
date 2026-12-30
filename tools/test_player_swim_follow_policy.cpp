#include "../ai/playerbot/PlayerSwimFollowPolicy.h"
#include "../ai/playerbot/policy/move/BotSwimPolicy.h"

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

    FollowTrailPoint const reached{5, 0, -5};
    auto const onlyBehind = [](FollowTrailPoint const& point) { return point.x < 5; };
    CHECK(!trail.Waypoint(reached, 1.5f, onlyBehind));
    bool replay = false;
    auto const* next = trail.Waypoint(reached, 1.5f, onlyBehind, &replay);
    CHECK(replay && next && next->x == 10);
    CHECK(!trail.SwimLeg(reached, 1.5f, onlyBehind));

    PlayerSwimTrail pool;
    pool.Record({0, 0, -5});
    CHECK(pool.Waypoint({0, 0, -5}, 0, clear, nullptr, nullptr, kPlayerSwimJoinYd) == pool.Last());
    CHECK(!pool.Waypoint({0, 0, 1}, 0, clear, nullptr, nullptr, kPlayerSwimJoinYd));
    pool.Record({5, 0, -5});
    pool.Record({0, 0, -5});
    std::size_t index = 0;
    CHECK(pool.Waypoint({1, 0, -5}, 1.5f, clear, nullptr, &index, kPlayerSwimJoinYd) == pool.Last() && index == 2);
    auto const beyondRock = [](FollowTrailPoint const& point) { return point.x > 0; };
    CHECK(pool.Waypoint({1, 0, -5}, 1.5f, beyondRock, nullptr, &index, kPlayerSwimJoinYd) && index == 1);

    for (int x = 15; x <= 700; x += 5)
        trail.Record({static_cast<float>(x), 0, -5});
    CHECK(trail.end > kPlayerSwimPoints && trail.end - trail.Begin() == kPlayerSwimPoints && trail.Last()->x == 700);
    CHECK(!trail.FailureReady(1));
    trail.Record({850, 0, -5});
    CHECK(trail.end == 1 && trail.Last()->x == 850 && !trail.failedSince);

    PlayerSwimTrail dive;
    for (FollowTrailPoint const point : {FollowTrailPoint{-447.6f, 260.5f, -55.4f},
        {-444.9f, 267.7f, -57.6f}, {-442.2f, 274.9f, -59.7f}, {-438.0f, 286.4f, -63.2f},
        {-426.6f, 301.6f, -65.0f}, {-412.7f, 318.4f, -66.2f}})
        dive.Record(point);
    FollowTrailPoint const ledge{-452.0f, 272.3f, -54.7f};
    auto const pastRock = [](FollowTrailPoint const& point) { return point.y > 263 && point.y < 276; };
    auto const join = dive.SwimLeg(ledge, 1.0f, pastRock);
    CHECK(join && join->y == 267.7f && join->z == -57.6f);
    CHECK(!dive.SwimLeg(ledge, 1.0f, [](FollowTrailPoint const&) { return false; }));
    CHECK(!dive.SwimLeg(*join, 1.0f, [](FollowTrailPoint const& point) { return point.y > 280; }));
    auto const down = dive.SwimLeg(*join, 1.0f, clear);
    CHECK(down && down->z < join->z);
    auto const longLeg = dive.SwimLeg({-438.0f, 286.4f, -63.2f}, 1.0f, clear);
    CHECK(longLeg && longLeg->z < -63.2f && longLeg->y < 301.6f);
    CHECK(SwimTrailDistanceSq({-438.0f, 286.4f, -63.2f}, *longLeg) <= 144.01f);
    auto const continued = dive.SwimLeg(*longLeg, 1.0f, clear);
    CHECK(continued && continued->y == 301.6f);

    std::uint32_t underwater = 1, surface = 0, retry = 0;
    CHECK(BotSwimPolicy::BreathWatchStep(true, 0, 100, underwater, surface, retry) ==
        BotSwimPolicy::BreathWatch::Surface);
    CHECK(BotSwimPolicy::BreathWatchStep(false, -1, 10000, underwater, surface, retry) ==
        BotSwimPolicy::BreathWatch::End);
    CHECK(dive.SwimLeg(ledge, 1.0f, pastRock));

    CHECK(BotSwimPolicy::PlayerDungeonBreathLow(1000, false));
    CHECK(!BotSwimPolicy::PlayerDungeonBreathLow(0, true));
    CHECK(!BotSwimPolicy::PlayerDungeonBreathLow(-1, false));
    CHECK(!BotSwimPolicy::PlayerDungeonBreathLow(20000, false));

    FollowTrailPoint const poolFloor{14, -244, -207};
    BreathSearchRetry const retrySearch{poolFloor, 1000, 1000};
    CHECK(!retrySearch.Ready(poolFloor, 2999));
    CHECK(retrySearch.Ready(poolFloor, 3000));
    CHECK(!retrySearch.Ready({17, -244, -207}, 1001));
    CHECK(retrySearch.Ready({14, -244, -203.9f}, 1001));

    auto const airAt = [](FollowTrailPoint const& point) -> std::optional<FollowTrailPoint> {
        return FollowTrailPoint{point.x, point.y, -194};
    };
    auto const openWater = [](FollowTrailPoint const&, FollowTrailPoint const&) { return true; };
    auto const noPack = [](BreathRefuge const&) { return false; };
    auto const straightUp = FindBreathRefuge(poolFloor, airAt, openWater, noPack);
    CHECK(straightUp && straightUp->surface.x == poolFloor.x && straightUp->surface.y == poolFloor.y && !straightUp->turn);
    auto const underCeiling = [&](FollowTrailPoint const& from, FollowTrailPoint const& to) {
        return from.z == to.z || (from.x >= 20 && from.x == to.x && from.y == to.y);
    };
    auto const aroundCeiling = FindBreathRefuge(poolFloor, airAt, underCeiling, noPack);
    CHECK(aroundCeiling && aroundCeiling->turn && aroundCeiling->turn->z == poolFloor.z);
    CHECK(aroundCeiling->surface.x == 20 && aroundCeiling->surface.y == poolFloor.y);
    CHECK(!FindBreathRefuge(poolFloor, airAt, [](FollowTrailPoint const& a, FollowTrailPoint const& b) {
        return a.z == b.z;
    }, noPack));
    auto const twoOpenings = [&](FollowTrailPoint const& from, FollowTrailPoint const& to) {
        return underCeiling(from, to) || (from.x <= 5 && from.x == to.x && from.y == to.y);
    };
    auto const wakesPack = [](BreathRefuge const& route) { return route.turn && route.turn->x >= 20; };
    auto const quiet = FindBreathRefuge(poolFloor, airAt, twoOpenings, wakesPack);
    CHECK(quiet && quiet->surface.x == 5 && quiet->surface.y == poolFloor.y);
    auto const onlyWay = FindBreathRefuge(poolFloor, airAt, underCeiling, wakesPack);
    CHECK(onlyWay && onlyWay->surface.x == 20);

    dive.Record({-300.0f, 318.4f, -66.2f});
    CHECK(dive.end == 1 && !dive.SwimLeg(ledge, 1.0f, clear));
}
