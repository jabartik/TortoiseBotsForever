#include "../ai/playerbot/policy/move/OwnerShorePolicy.h"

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
    CHECK(shore.Ready(true, true, 40000));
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
            CHECK(OwnerShoreJoin(track, visible) == track.size());
            CHECK(shore.TrySurface());
            start.z = -33.6f;
        }
        auto const join = OwnerShoreJoin(track, visible);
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

static void StopsAndScope()
{
    OwnerShoreTrail shore;
    shore.Record({0, 0, -5}, true, 0);
    shore.Record({2, 0, 0}, false, 1000);
    CHECK(!shore.Ready(true, true, 1999));
    CHECK(shore.Ready(true, true, 2000));
    CHECK(!shore.Ready(false, true, 2000));
    CHECK(!OwnerShoreEnabled(true, false, true, true));
    CHECK(!OwnerShoreEnabled(true, true, false, true));
    CHECK(!OwnerShoreEnabled(true, true, true, false));
    CHECK(!OwnerShoreEnabled(false, true, true, true));
    CHECK(OwnerShoreEnabled(true, true, true, true));

    auto const door = [](std::size_t count) { return count >= 4; };
    CHECK(OwnerShoreOpenPrefix(7, door) == 3);
    CHECK(OwnerShoreOpenPrefix(2, door) == 2);
    shore.resume = true;
    CHECK(!shore.Ready(false, true, 2000)); // Fight, stun or an order takes movement.
    shore.Cancel();
    CHECK(shore.Ready(true, true, 2001));
    shore.Record({4, 0, -5}, true, 2100);
    CHECK(!shore.Ready(true, true, 4000)); // The player dives again.
    shore.Record({6, 0, 0}, false, 4100);
    CHECK(shore.Ready(true, true, 5100));
    for (int i = 0; i < 3; ++i)
        CHECK(shore.TrySurface());
    CHECK(!shore.TrySurface());
    CHECK(!shore.Ready(true, true, 5100));
    for (int i = 8; i <= 138; i += 2)
        shore.Record({float(i), 0, 0}, false, 5200 + unsigned(i));
    auto const track = shore.ReplayPoints();
    CHECK(Distance(track.front(), track.back()) <= 120);
    shore.Record({200, 0, 0}, false, 6000);
    CHECK(shore.ReplayPoints().size() == 1);
    shore = {};
    CHECK(shore.ReplayPoints().empty());
}

int main()
{
    ReplayRecordedStarts();
    StopsAndScope();
}
