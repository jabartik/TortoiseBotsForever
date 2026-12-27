#include "../ai/playerbot/policy/move/OwnerShorePolicy.h"
#include "../ai/playerbot/DungeonFollowHoldPolicy.h"

#include <array>
#include <cstdlib>
#include <iostream>
#include <iterator>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

// The distinct player positions in all three shore captures. Interpolate the sparse
// capture for the sampler. The visibility results are fixtures, since the capture has no map geometry.
static FollowTrailPoint const route[] = {
    {-771.7f, -101, -38.6f}, {-775.4f, -101, -37.1f}, {-779.1f, -101, -35.6f}, {-782.8f, -101, -34},
    {-806, -109, -34}, {-816, -120.5f, -31.1f}, {-813, -120, -28.3f}, {-813, -114, -28.2f},
    {-813, -108, -28.2f}, {-813, -102, -28.2f}, {-812, -96, -28.1f}, {-810, -90, -29.8f},
    {-810, -84, -29.8f}, {-814, -78, -29.7f}, {-815, -83.5f, -26.9f}, {-815, -89.5f, -25.9f},
    {-814.5f, -95.5f, -25.7f}, {-817.5f, -101.5f, -25.8f}, {-818, -102, -25.8f},
};

static FollowTrailPoint Between(FollowTrailPoint a, FollowTrailPoint b, float t)
{
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

static float Distance(FollowTrailPoint a, FollowTrailPoint b)
{
    return TrailDist(a.x, a.y, a.z, b.x, b.y, b.z);
}

static void ReplayRecordedStarts()
{
    OwnerShoreTrail shore;
    shore.Record(route[0], true, 0);
    for (std::size_t i = 1; i < std::size(route); ++i)
    {
        int const steps = static_cast<int>(std::ceil(Distance(route[i - 1], route[i]) / 0.25f));
        for (int j = 1; j <= steps; ++j)
            shore.Record(Between(route[i - 1], route[i], float(j) / steps), i < 7, unsigned(i * 2000 + j));
    }
    CHECK(shore.Ready(true, 40000, {}));
    std::array<FollowTrailPoint, 3> const starts{{
        {-816.8f, -118.8f, -37.1f}, {-786.6f, -102.5f, -36.9f}, {-815, -116.5f, -33.6f},
    }};
    auto const track = shore.ReplayPoints();
    for (std::size_t i = 0; i < starts.size(); ++i)
    {
        FollowTrailPoint start = starts[i];
        auto const visible = [&](FollowTrailPoint p) {
            return start.z > -37 && p.z <= (i == 1 ? -33.9f : -30.0f) && Distance(start, p) < (i == 1 ? 12 : 8);
        };
        if (i == 0)
        {
            CHECK(OwnerShoreJoin(track, start, false, visible) == track.size());
            CHECK(shore.TrySurface());
            start.z = -33.6f;
        }
        auto const join = OwnerShoreJoin(track, start, false, visible);
        CHECK(join < track.size() - 1 && visible(track[join]));
        for (std::size_t j = join + 1; j < track.size(); ++j)
        {
            CHECK(!visible(track[j]));
            for (int step = 0; step <= 10; ++step)
            {
                auto const p = Between(track[j - 1], track[j], float(step) / 10);
                CHECK(p.x <= -770);
                bool onTrack = false;
                for (std::size_t k = 1; k < std::size(route); ++k)
                    for (int n = 0; n <= 100; ++n)
                        onTrack |= Distance(p, Between(route[k - 1], route[k], float(n) / 100)) <= 2;
                CHECK(onTrack);
            }
        }
        CHECK(Distance(track.back(), {-818, -102, -25.8f}) < 0.01f);
    }
}

static void ReplayTryThreeFromStart()
{
    // Initial positions from the four sections of the half-second timeline.
    std::array<FollowTrailPoint, 4> const starts{{
        {-787.4f, -96.3f, -34}, {-777.4f, -104.6f, -33}, {-786.5f, -96.5f, -33.5f}, {-784.6f, -103, -36.8f},
    }};
    for (auto const start : starts)
    {
        OwnerShoreTrail shore;
        FollowTrailPoint bot = start;
        uint32_t now = 0;
        // The approach before the timer starts gives the sampler its first points.
        for (std::size_t i = 0; i <= 3; ++i)
            shore.Record(route[i], true, now++);
        for (std::size_t i = 4; i < std::size(route); ++i)
        {
            int const samples = static_cast<int>(std::ceil(Distance(route[i - 1], route[i]) / 1.5f));
            for (int j = 1; j <= samples; ++j)
            {
                now += 1000;
                bool const wet = i < 7;
                shore.Record(Between(route[i - 1], route[i], float(j) / samples), wet, now);
                if (!shore.Ready(true, now, bot))
                {
                    CHECK(!wet);
                    continue;
                }
                auto const track = shore.ReplayPoints();
                auto const join = OwnerShoreJoin(track, bot, wet, [&](FollowTrailPoint p) { return Distance(p, bot) < 18; });
                auto const end = wet ? OwnerShoreWetGoal(track, join, false) : std::optional{track.size() - 1};
                if (end && join <= *end)
                    for (auto k = join; k <= *end; ++k)
                    {
                        CHECK(track[k].x <= start.x + 3);
                        bot = track[k];
                    }
            }
        }
        CHECK(Distance(bot, route[std::size(route) - 1]) < 0.1f);
    }
}

static void TurnsAndBreath()
{
    OwnerShoreTrail shore;
    for (int x = 0; x <= 24; x += 2)
        shore.Record({float(x), 0, -5}, true, unsigned(x) * 100);
    auto track = shore.ReplayPoints();
    CHECK(!shore.Ready(false, 2400, {20, 0, -4}));
    CHECK(shore.Ready(false, 2400, {12, 0, -4}));
    CHECK(OwnerShoreWetGoal(track, 0, false) == 9);
    for (int x = 22; x >= 8; x -= 2)
        shore.Record({float(x), 0, -5}, true, unsigned(48 - x) * 100);
    track = shore.ReplayPoints();
    auto const join = OwnerShoreJoin(track, {18, 0, -5}, true, [](FollowTrailPoint) { return true; });
    auto const end = OwnerShoreWetGoal(track, join, false);
    CHECK(end && join < *end && track[join].x == 18 && track[*end].x == 14);
    for (auto i = join; i <= *end; ++i)
        CHECK(track[i].z == -5);
    shore.lastProbe = 6000;
    CHECK(!shore.ProbeDue(6999));
    CHECK(shore.ProbeDue(7000));
}

static void IdleTrackReturnsToFollow()
{
    FollowTrailPoint const trailing{0, 0, -5}, inRange{6, 0, -5};
    for (bool const wet : {false, true})
    {
        OwnerShoreTrail shore;
        shore.Record(trailing, true, 0);
        shore.Record(inRange, true, 100);
        shore.Record({14, 0, -5}, wet, 200);
        if (wet)
        {
            auto const track = shore.ReplayPoints();
            auto const join = OwnerShoreJoin(track, trailing, true, [](FollowTrailPoint p) { return p.x == 14; });
            CHECK(join < track.size() && !OwnerShoreWetGoal(track, join, false));
        }
        shore.ready = shore.Ready(true, 1200, trailing);
        CHECK(shore.ready);
        shore.UpdateStall(1200, trailing);
        if (!wet)
        {
            for (int i = 0; i < 3; ++i)
                CHECK(shore.TrySurface());
            CHECK(!shore.TrySurface());
        }
        shore.UpdateStall(6199, trailing);
        CHECK(shore.ready);
        shore.UpdateStall(6200, trailing);
        CHECK(!shore.ready && !shore.Ready(true, 16199, trailing));
        shore.ready = shore.Ready(true, 16200, trailing);
        CHECK(shore.ready && shore.TrySurface());

        shore.UpdateStall(16200, trailing);
        shore.UpdateStall(18200, inRange);
        shore.UpdateStall(28200, inRange);
        CHECK(shore.ready && !shore.stallTick);
        shore.UpdateStall(28200, trailing);
        shore.UpdateStall(31199, trailing);
        CHECK(shore.ready);
        shore.UpdateStall(31200, trailing);
        CHECK(!shore.ready);

        shore.ready = shore.Ready(true, 41200, trailing);
        CHECK(shore.ready);
        shore.UpdateStall(41200, trailing);
        shore.UpdateStall(46199, trailing);
        CHECK(shore.ready);
        shore.ResetStall();
        shore.spline = 12;
        shore.UpdateStall(46200, trailing);
        shore.UpdateStall(51200, trailing);
        CHECK(shore.ready && !shore.stallTick);
        shore.spline.reset();
        shore.UpdateStall(51200, trailing);
        shore.UpdateStall(56199, trailing);
        CHECK(shore.ready);
        shore.UpdateStall(56200, trailing);
        CHECK(!shore.ready);
    }
}

static void WetTrackWithoutAGoal()
{
    std::vector<FollowTrailPoint> const shortTrack{{0, 0, -5}, {4, 0, -5}};
    CHECK(!OwnerShoreWetGoal(shortTrack, 0, false));

    std::vector<FollowTrailPoint> const track{{0, 0, -5}, {6, 0, -5}, {12, 0, -5}};
    CHECK(!OwnerShoreWetGoal(track, 2, false));
    CHECK(OwnerShoreWetGoal(track, 2, true) == 2);

    // The submerged follower can rejoin from above after refilling its breath.
    auto const clear = [](FollowTrailPoint) { return true; };
    auto const join = OwnerShoreJoin(track, {6, 0, 0}, true, clear);
    CHECK(OwnerShoreWetGoal(track, join, false) == 1);

    // The ledge has no line to any recorded point.
    auto const hidden = OwnerShoreJoin(track, {0, 0, 0}, true, [](FollowTrailPoint) { return false; });
    CHECK(!OwnerShoreWetGoal(track, hidden, true));
}

static void StopsAndScope()
{
    OwnerShoreTrail shore;
    shore.Record({0, 0, -5}, true, 0);
    shore.Record({2, 0, 0}, false, 1000);
    CHECK(!shore.Ready(true, 1999, {}));
    CHECK(shore.Ready(true, 2000, {}));
    CHECK(!OwnerShoreEnabled(true, false, true, true));
    CHECK(!OwnerShoreEnabled(true, true, false, true));
    CHECK(!OwnerShoreEnabled(true, true, true, false));
    CHECK(!OwnerShoreEnabled(false, true, true, true));
    CHECK(OwnerShoreEnabled(true, true, true, true));

    auto const door = [](std::size_t count) { return count >= 4; };
    CHECK(OwnerShoreOpenPrefix(7, door) == 3);
    CHECK(OwnerShoreOpenPrefix(2, door) == 2);
    FollowHoldPoint const climb[]{{0, 0, -9}, {4, 0, -5}, {8, 0, 0}, {12, 0, 0}};
    FollowHoldPack const onBank{12, 0, 0, 4, 3};
    auto const hold = FindFollowHoldPoint(climb, std::size(climb), &onBank, 1, 1);
    CHECK(hold.hold && hold.segment == 1);
    auto const hidden = [](std::size_t, FollowHoldPoint const&, FollowHoldPoint const&, float, float) { return false; };
    CHECK(!FindFollowHoldPoint(climb, std::size(climb), &onBank, 1, 1, hidden).hold);
    auto const seenFromBank = [](std::size_t, FollowHoldPoint const& a, FollowHoldPoint const& b, float enter, float exit)
    {
        return a.z + (b.z - a.z) * enter <= -1.0f && a.z + (b.z - a.z) * exit >= -1.0f;
    };
    CHECK(FindFollowHoldPoint(climb, std::size(climb), &onBank, 1, 1, seenFromBank).segment == 1);
    for (int reason = 0; reason < 3; ++reason)
    {
        shore.ready = true;
        shore.spline = 12;
        bool stopped = false;
        shore.Interrupt(reason != 0, reason == 1, reason == 2, true, [&] { stopped = true; });
        CHECK(stopped && !shore.ready && !shore.spline);
        CHECK(shore.nearest == (reason == 1));
        CHECK(shore.Ready(true, 2000, {}));
    }
    shore.spline = 12;
    shore.Record({4, 0, -5}, true, 2100);
    bool stopped = false;
    shore.Interrupt(true, false, false, true, [&] { stopped = true; });
    CHECK(stopped && !shore.spline); // A dive stops the dry replay before rejoining the wet route.
    CHECK(shore.Ready(true, 4000, {}));
    shore.Exhaust();
    CHECK(!shore.Ready(true, 4000, {}));
    shore.Record({4, 0, 0}, false, 4001);
    shore.Record({4, 0, -5}, true, 4002);
    CHECK(shore.Ready(true, 4002, {}));
    shore.swimming = true;
    shore.spline = 13;
    stopped = false;
    shore.Interrupt(true, false, false, true, [&] { stopped = true; });
    CHECK(!stopped && shore.spline == 13); // Another member's fight leaves the bot's swim running.
    shore.spline.reset();
    shore.Record({6, 0, 0}, false, 4100);
    CHECK(shore.Ready(true, 5100, {}));
    for (int i = 8; i <= 138; i += 2)
        shore.Record({float(i), 0, 0}, false, 5200 + unsigned(i));
    auto const track = shore.ReplayPoints();
    CHECK(Distance(track.front(), track.back()) <= 120);
    CHECK(!shore.pointsThroughLastWet);
    shore.Record({200, 0, 0}, false, 6000);
    CHECK(shore.ReplayPoints().size() == 1);
    shore.Record({204, 0, 0}, false, 6100);
    CHECK(!shore.Ready(true, 7200, {})); // A wet bot alone cannot arm a dry route.
    shore = {};
    CHECK(shore.ReplayPoints().empty());
}

int main()
{
    ReplayRecordedStarts();
    ReplayTryThreeFromStart();
    TurnsAndBreath();
    IdleTrackReturnsToFollow();
    WetTrackWithoutAGoal();
    StopsAndScope();
}
