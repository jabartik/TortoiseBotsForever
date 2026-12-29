#include "../ai/playerbot/policy/dungeon/LedgeStepDownPolicy.h"
#include "../ai/playerbot/policy/move/OwnerTrailPolicy.h"
#include "../ai/playerbot/RouteReplayPolicy.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

static bool ClearsRim(ai::LedgePoint from, ai::LedgePoint landing, float rimZ)
{
    auto const clear = [&](ai::LedgePoint a, ai::LedgePoint b)
    {
        if (ai::LedgeHorizontalDistance(a, b) < 0.01f)
            return true;
        return (a.z + b.z) * 0.5f > rimZ;
    };
    CHECK(!clear(from, landing));
    return ai::FollowIslandRimClear(from, landing, clear);
}

int main()
{
    CHECK(ClearsRim({946.9f, -118.5f, -59.8f}, {948.9f, -118.5f, -62.4f}, -58.4f));
    CHECK(ClearsRim({914.1f, -70.4f, -55.3f}, {912.1f, -70.4f, -59.1f}, -54.3f));
    CHECK(ClearsRim({-192.6f, -470.3f, 56.6f}, {-191.5f, -471.5f, 54.3f}, 56.6f));
    CHECK(!ClearsRim({0, 0, 0}, {2, 0, -3}, 3));
    CHECK(!ClearsRim({0, 0, 0}, {2, 0, -5.1f}, 1));
    CHECK(!ClearsRim({0, 0, 0}, {4.1f, 0, -3}, 1));
    CHECK(!ai::FollowIslandRimClear(ai::LedgePoint{0, 0, 0}, ai::LedgePoint{2, 0, -3},
        [](ai::LedgePoint a, ai::LedgePoint b) { return a.z <= b.z; }));

    ai::LedgePoint const bot{0, 0, 83}, leader{10, 18, 83};
    int floorReads = 0;
    auto const floor = [&](ai::LedgePoint& point)
    {
        ++floorReads;
        point.z = point.y > 2.5f ? 80.0f : 83.0f;
        return true;
    };
    auto const trailDistance = [](ai::LedgePoint const& point)
    {
        return ai::LedgeHorizontalDistance(point, {0, 4, 80});
    };
    auto const safe = [](ai::LedgePoint const& point) { return point.y < 5.0f; };

    int pathReads = 0;
    auto const tryLanding = [&](ai::LedgePoint const& point)
    {
        if (!safe(point))
            return false;
        ++pathReads;
        return point.z == 80.0f;
    };
    CHECK(ai::TryFollowIslandLanding(bot, leader, false, floor, trailDistance, tryLanding));
    CHECK(floorReads == 24 && pathReads == 1);

    auto const wall = [](ai::LedgePoint const& point) { return point.y <= 2.5f; };
    auto const blockedLanding = [&](ai::LedgePoint const& point)
    {
        if (!wall(point))
            return false;
        ++pathReads;
        return point.z == 80.0f;
    };
    pathReads = 0;
    CHECK(!ai::TryFollowIslandLanding(bot, leader, false, floor, trailDistance, blockedLanding));
    CHECK(pathReads > 0 && pathReads < 24);

    pathReads = 0;
    auto const otherIsland = [&](ai::LedgePoint const&) { ++pathReads; return false; };
    CHECK(!ai::TryFollowIslandLanding(bot, leader, false, floor, trailDistance, otherIsland));
    CHECK(pathReads == 24);

    floorReads = pathReads = 0;
    CHECK(!ai::TryFollowIslandLanding(bot, leader, true, floor, trailDistance, tryLanding));
    CHECK(floorReads == 0 && pathReads == 0);

    ai::LedgeStepDownClock stalled;
    pathReads = 0;
    for (uint32_t now = 1000; now <= 6000; now += 250)
    {
        if (stalled.Due(now, bot.x, bot.y, 1))
        {
            stalled.Probed(now, ai::LedgeProbeResult::NotStuck);
            ++pathReads;
            stalled.Probed(now, ai::LedgeProbeResult::NoFloor);
        }
        CHECK(pathReads == (now >= 3000) + (now >= 6000));
    }

    ai::OwnerTrail bridge;
    bridge.steps = {{2048, 1541, 78}, {2051.5f, 1541.3f, 78.1f}, {2054, 1541.5f, 78.1f},
        {2056.5f, 1542.5f, 78.2f}, {2060.3f, 1547, 78.7f}, {2061.8f, 1552.5f, 79}, {2070.4f, 1565.6f, 80}};
    std::vector<float> walked;
    auto const deck = [](ai::TrailStep const&, ai::TrailStep const&, bool) { return true; };
    auto const pitBelowDeck = [](ai::TrailStep const& from, ai::TrailStep const& to, bool recorded)
    {
        float const floor = std::max(from.x, to.x) > 2054 ? 64.0f : to.z;
        return recorded || std::fabs(floor - to.z) <= 1.0f;
    };
    auto const distance = [](auto const& a, auto const& b) { return ai::TrailDist(a.x, a.y, a.z, b.x, b.y, b.z); };
    ai::TrailStep bridgeEnd;
    CHECK(ai::FollowGroundTrailWalk(bridge, bridge.steps.front(), bridge.steps.back(), pitBelowDeck,
        [&](ai::TrailStep const& step, bool) { bridgeEnd = step; }));
    ai::TrailStep const lastMapped{2052.6f, 1541.39f, 78.1f};
    CHECK(std::fabs(distance(bridgeEnd, lastMapped) - 2.4f) < 0.1f);
    CHECK(!pitBelowDeck(bridgeEnd, bridgeEnd, false));
    ai::GroundStopAnchor<ai::TrailStep> staleAnchor;
    staleAnchor.Remember(lastMapped, {lastMapped.z});
    auto const correction = staleAnchor.Correction(bridgeEnd, false);
    CHECK(correction && correction->x == lastMapped.x);

    auto const walkAll = [&](ai::OwnerTrail const& trail, auto clear)
    {
        auto here = trail.steps.front();
        auto const& goal = trail.steps.back();
        int pieces = 0;
        walked.clear();
        while (distance(here, goal) > 0.001f)
        {
            CHECK(++pieces <= 6);
            float length = 0;
            auto const append = [&](ai::TrailStep const& step, bool)
            {
                CHECK(step.x > here.x);
                length += distance(here, step);
                here = step;
                if (std::any_of(trail.steps.begin(), trail.steps.end(),
                    [&](auto const& p) { return distance(p, step) == 0; }))
                    walked.push_back(step.x);
            };
            CHECK(ai::FollowGroundTrailWalk(trail, here, goal, clear, append));
            CHECK(length > 0 && length <= 7.001f);
        }
        return pieces;
    };
    CHECK(walkAll(bridge, pitBelowDeck) == 6);
    CHECK((walked == std::vector<float>{2051.5f, 2054, 2056.5f, 2060.3f, 2061.8f, 2070.4f}));
    auto const hole = [](ai::TrailStep const& from, ai::TrailStep const& to, bool)
    {
        return !(from.y < 1545 && to.y > 1545);
    };
    walked.clear();
    auto const append = [&](ai::TrailStep const& step, bool) { walked.push_back(step.x); };
    CHECK(!ai::FollowGroundTrailWalk(bridge, bridge.steps[2], bridge.steps.back(), hole, append));
    CHECK((walked == std::vector<float>{2056.5f}));
    walked.clear();
    CHECK(!ai::FollowGroundTrailWalk(bridge, {2060, 1543, 78.5f}, bridge.steps.back(), pitBelowDeck, append));
    CHECK(walked.empty());

    for (float startX : {0.0f, 1.0f})
    {
        ai::OwnerTrail turn;
        ai::TrailStep const beforeTurn{8, 0, 80}, afterTurn{8, 3, 80};
        for (float x : {0.0f, 3.0f, 6.0f, beforeTurn.x})
            ai::TrailRecord(turn, x, 0, 80, false, true, 1000);
        CHECK(turn.steps.size() == 3);
        auto follower = ai::TrailStep{startX, 0, 80};
        auto const gapInMap = [](auto const& from, auto const& to, bool recorded)
        {
            return recorded || (from.x <= 6.0f && to.x <= 6.0f);
        };
        bool usesLiveStep = false;
        CHECK(ai::FollowGroundTrailWalk(turn, follower, beforeTurn, gapInMap, [&](auto const& step, bool liveStep)
        {
            follower = step;
            usesLiveStep = liveStep;
        }));
        CHECK(follower.x == startX + 7.0f && usesLiveStep);
        ai::TrailPush(turn, beforeTurn.x, beforeTurn.y, beforeTurn.z, 1000, false, 0);
        ai::TrailRecord(turn, afterTurn.x, afterTurn.y, afterTurn.z, false, true, 2000);
        CHECK(ai::FollowGroundTrailWalk(turn, follower, afterTurn, gapInMap,
            [&](auto const& step, bool) { follower = step; }));
        CHECK(distance(follower, afterTurn) < 0.001f);
    }

    ai::OwnerTrail unmappedStairs;
    unmappedStairs.steps = {{0, 0, 80}, {6, 0, 82}, {12, 0, 84.45f}};
    auto const detourGoal = unmappedStairs.steps.back();
    float const direct = distance(unmappedStairs.steps.front(), detourGoal);
    CHECK(std::fabs(direct - 12.8f) < 0.01f);
    CHECK(ai::IsFollowDetour(direct, 45.0f) && ai::FollowDetourHoldNear(direct, true));
    ai::FollowRefusalRetry retry;
    retry.Probed(1000, detourGoal.x, detourGoal.y, detourGoal.z);
    CHECK(!retry.SupportRefusalDue(5000));
    retry.unsupportedSinceMs = 5000;
    retry.Probed(6000, detourGoal.x, detourGoal.y, detourGoal.z);
    CHECK(!retry.SupportRefusalDue(6999));
    CHECK(retry.SupportRefusalDue(7000) && walkAll(unmappedStairs,
        [](auto const&, auto const&, bool recorded) { return recorded; }) == 2);
    retry = {};
    CHECK(!retry.SupportRefusalDue(7000));

    ai::OwnerTrail withJump;
    withJump.steps = {{0, 0, 80}, {12, 0, 80}, {24, 0, 80}, {33, 0, 80}, {36, 0, 80, 0, true}, {42, 0, 80}};
    auto const takeoffOffMap = [](auto const&, auto const& to, bool recorded)
    {
        return recorded || to.x < 32.0f || to.x >= 36.0f;
    };
    auto here = withJump.steps.front();
    auto const advance = [&](ai::TrailStep const& step, bool) { here = step; };
    for (float x : {7.0f, 14.0f, 21.0f, 28.0f, 33.0f})
    {
        CHECK(ai::FollowGroundTrailWalk(withJump, here, withJump.steps.back(), takeoffOffMap, advance));
        CHECK(here.x == x);
    }
    CHECK(!ai::FollowGroundTrailWalk(withJump, here, withJump.steps.back(), takeoffOffMap, advance));
    CHECK(here.x == 33.0f);
    CHECK(ai::FollowGroundTrailWalk(withJump, withJump.steps[4], withJump.steps.back(), deck, advance));
    CHECK(here.x == 42.0f);

    ai::OwnerTrail switchback;
    switchback.steps = {{0, 0, 80}, {9, 0, 80}, {9, 6, 80}, {5, 6, 80, 0, true}, {0, 6, 80}};
    auto const returnBlocked = [](ai::TrailStep const&, ai::TrailStep const& to, bool)
    {
        return to.y < 6 || to.x >= 8;
    };
    here = switchback.steps.front();
    ai::TrailStep const stops[] = {{7, 0, 80}, {9, 5, 80}, {9, 6, 80}};
    for (auto const& end : stops)
    {
        CHECK(ai::FollowGroundTrailWalk(switchback, here, switchback.steps.back(), returnBlocked, advance));
        CHECK(distance(here, end) < 0.001f);
    }
    CHECK(!ai::FollowGroundTrailWalk(switchback, here, switchback.steps.back(), returnBlocked, advance));

    ai::OwnerTrail passedJump;
    passedJump.steps = {{-5, 0, 80}, {-2, 0, 80}, {3.5f, 0, 80, 0, true}, {14.5f, 0, 80}};
    ai::TrailStep const middle{0, 0, 80};
    here = middle;
    auto const forward = [&](ai::TrailStep const& step, bool)
    {
        CHECK(step.x >= 3.5f && step.x > here.x);
        here = step;
    };
    for (float x : {7.0f, 14.0f, 14.5f})
    {
        CHECK(ai::FollowGroundTrailWalk(passedJump, here, passedJump.steps.back(), deck, forward));
        CHECK(here.x == x);
    }

    auto const behindOnly = [](ai::TrailStep const&, ai::TrailStep const& to, bool) { return to.x <= -2.0f; };
    walked.clear();
    for (int attempt = 0; attempt < 2; ++attempt)
        CHECK(!ai::FollowGroundTrailWalk(passedJump, middle, passedJump.steps.back(), behindOnly, append));
    CHECK(walked.empty());

    ai::OwnerTrail holeUnderJump;
    holeUnderJump.steps = {{-3, 0, 80}, {0, 0, 80}, {6, 0, 80, 0, true}, {12, 0, 80}};
    ai::TrailStep const besideJump{2, 2, 80};
    bool landingClear = true;
    auto const clearAroundHole = [&](ai::TrailStep const&, ai::TrailStep const& to, bool recorded)
    {
        if (!recorded && std::fabs(to.x - 2.0f) <= 0.5f && std::fabs(to.y) <= 0.5f)
            return false;
        return landingClear || to.x < 6.0f;
    };
    here = besideJump;
    walked.clear();
    auto const advancePastHole = [&](ai::TrailStep const& step, bool liveStep)
    {
        append(step, liveStep);
        advance(step, liveStep);
    };
    CHECK(ai::FollowGroundTrailWalk(holeUnderJump, here, holeUnderJump.steps.back(), clearAroundHole, advancePastHole));
    CHECK(walked.size() == 2 && walked.front() == 6.0f && here.x > 6.0f);
    walked.clear();
    landingClear = false;
    CHECK(!ai::FollowGroundTrailWalk(holeUnderJump, besideJump, holeUnderJump.steps.back(), clearAroundHole, append));
    CHECK(walked.empty());

    auto const clearLanding = [](ai::TrailStep const&, ai::TrailStep const& to, bool) { return to.x != 3.5f; };
    for (float landing : {14.5f, 15.5f})
    {
        passedJump.steps.back().x = landing;
        here = middle;
        CHECK(ai::FollowGroundTrailWalk(passedJump, here, passedJump.steps.back(), clearLanding, advance) ==
            (landing <= 15.0f));
        CHECK(here.x == (landing <= 15.0f ? 7.0f : 0.0f));
    }

    // Live on the thorn bridge, 29 December: after a refused walk the bot stood on the line between two steps and was led
    // back to the step behind him, then the same seven yards forward, for ever.
    ai::OwnerTrail onLine;
    onLine.steps = {{2049.0f, 1543, 79.6f}, {2056.0f, 1543, 78.2f}, {2059.0f, 1545, 80.4f}, {2063.0f, 1555, 81.3f}};
    here = {2052.6f, 1543, 78.9f};
    float walkedOnLine = 0;
    for (int piece = 0; piece < 3 && distance(here, onLine.steps.back()) > 0.1f; ++piece)
        CHECK(ai::FollowGroundTrailWalk(onLine, here, onLine.steps.back(),
            [](ai::TrailStep const&, ai::TrailStep const& to, bool recorded) { return recorded || to.x < 2053; }, // thorns ahead
            [&](ai::TrailStep const& step, bool) { CHECK(step.x >= here.x - 0.1f); walkedOnLine += distance(here, step); here = step; },
            true));
    CHECK(distance(here, onLine.steps.back()) <= 0.1f && walkedOnLine < 22.0f);

    ai::OwnerTrail progress;
    progress.steps = {{2034.9f, 1533.3f, 80.9f, 11865}, {2039.2f, 1538.2f, 78.6f, 12874},
        {2042.9f, 1541.1f, 78.6f, 13300}};
    progress.ground.reached = 12874;
    ai::GroundTrailPiece piece;
    walked.clear();
    CHECK(ai::FollowGroundTrailWalk(progress, {2036.8f, 1535.4f, 80.3f}, progress.steps.back(), deck, append, true, &piece));
    CHECK(!walked.empty() && walked.front() == progress.steps[1].x && piece.reached == 12874);

    ai::OwnerTrail dip;
    dip.steps = {{0, 0, 80}, {8, 0, 72}, {14, 0, 72}, {24, 0, 76}, {35, 0, 80}};
    auto const blockedAhead = [](ai::TrailStep const& from, ai::TrailStep const& to, bool)
    {
        return !(from.x < 9 && to.x >= 9);
    };
    CHECK(ai::FollowGroundTrailWalk(dip, dip.steps.front(), dip.steps.back(), blockedAhead, advance));
    CHECK(ai::FollowFallbackTooLow(dip.steps.front().z, dip.steps.back().z, here.z, true));
    CHECK(!ai::FollowGroundTrailWalk(dip, here, dip.steps.back(), blockedAhead, append));

    CHECK(ai::FollowFallbackTooLow(80, 80, 66, false));
    CHECK(ai::FollowFallbackTooLow(80, 88, 66, true));
    CHECK(!ai::FollowFallbackTooLow(80, 88, 66, false));
    CHECK(!ai::FollowFallbackTooLow(80, 80, 76, true));

    ai::OwnerTrail stairs;
    stairs.steps = {{0, 0, 80}, {4, 0, 76}, {8, 0, 72}, {12, 0, 68}};
    CHECK(walkAll(stairs, deck) == 3);
    CHECK((walked == std::vector<float>{4, 8, 12}));
    CHECK(!ai::FollowFallbackTooLow(80, 68, 66, true));

    ai::OwnerTrail drop;
    drop.steps = {{0, 0, 80}, {8, 0, 73, 0, true}, {13, 0, 78}};
    ai::LedgePoint const takeoff{0, 0, 80}, uphill{13, 0, 78};
    auto const ledgeFloor = [](float x, float y, float, float& z)
    {
        z = x > 2.0f ? 73.0f : 80.0f;
        return std::fabs(y) < 0.2f;
    };
    auto const selectDrop = [&](bool onwardRoute)
    {
        return ai::SelectLedgeStepDownPoint(takeoff, uphill, ledgeFloor, [&](ai::LedgePoint const& p)
        {
            return !ai::FollowLedgeLandingTooLow(&drop, drop.steps.front(), uphill.z, {p.x, p.y, p.z});
        }, [](auto const&, auto const&) { return true; }, [&](auto const& p)
        {
            return ai::LedgePathProbe{onwardRoute, true, p};
        });
    };
    auto const landing = selectDrop(true);
    CHECK(landing.valid && landing.point.x == 8.0f && landing.point.z == 73.0f);
    CHECK(!selectDrop(false).valid);
    drop.steps[1].y = 7.0f;
    CHECK(!selectDrop(true).valid);

    std::cout << "Follow island policy tests: OK\n";
}
