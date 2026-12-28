#include "../ai/playerbot/policy/move/RunFollowTrailPolicy.h"
#include "../ai/playerbot/DungeonFollowStallPolicy.h"

#include <array>
#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Check failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

namespace
{
// Half-second lead positions from the entrance descent.
constexpr std::array<ai::ApproachPoint, 20> slope{{
    {-5914.0f, -977.2f, 63.4f}, {-5913.4f, -978.1f, 61.8f}, {-5912.4f, -979.7f, 58.9f},
    {-5911.3f, -981.3f, 56.0f}, {-5910.2f, -982.9f, 53.1f}, {-5909.1f, -984.5f, 50.2f},
    {-5908.0f, -986.1f, 47.2f}, {-5907.0f, -987.7f, 44.4f}, {-5905.9f, -989.4f, 41.4f},
    {-5904.8f, -991.0f, 38.5f}, {-5903.8f, -992.6f, 35.6f}, {-5902.7f, -994.2f, 32.7f},
    {-5901.6f, -995.8f, 29.8f}, {-5900.5f, -997.4f, 26.9f}, {-5899.4f, -999.0f, 23.9f},
    {-5898.4f, -1000.6f, 21.0f}, {-5897.3f, -1002.2f, 18.1f}, {-5896.2f, -1003.9f, 15.2f},
    {-5895.1f, -1005.5f, 12.3f}, {-5894.6f, -1006.3f, 10.8f}
}};
constexpr std::array<ai::ApproachPoint, 4> stalled{{
    {-5904.0f, -989.0f, 43.1f}, {-5908.0f, -989.0f, 46.1f},
    {-5905.0f, -988.0f, 45.1f}, {-5909.0f, -990.0f, 44.7f}
}};
constexpr auto safe = [](ai::ApproachPoint const&) { return true; };
constexpr auto clear = [](ai::ApproachPoint const& from, ai::ApproachPoint const& to)
{
    return std::fabs(from.z - to.z) <= 2.5f;
};
constexpr auto noFloor = [](ai::ApproachPoint const&) { return false; };
constexpr std::uint32_t now = 15500;

ai::RunFollowTrail EntranceTrail()
{
    ai::RunFollowTrail trail;
    for (std::size_t i = 0; i < slope.size(); ++i)
        trail.NoteFoot(static_cast<std::uint32_t>(i * 500), slope[i]);
    return trail;
}

void TestEntranceDescent()
{
    auto const trail = EntranceTrail();
    for (auto const& start : stalled)
    {
        ai::DungeonFollowStallWatch watch;
        float const distance = ai::RunFollowDistance(start, slope.back());
        CHECK(!watch.Observe(now - 2000, start.x, start.y, distance, 4.0f, false));
        CHECK(!watch.Observe(now - 1000, start.x, start.y, distance, 4.0f, false));
        CHECK(watch.Observe(now, start.x, start.y, distance, 4.0f, false) && watch.WalkDue(now));

        auto const route = ai::RunFollowGroundRoute(trail, now, start, slope.back(), safe, clear, noFloor);
        CHECK(route.size() > 2);
        CHECK(ai::RunFollowDistance(route.front(), start) == 0.0f);
        CHECK(ai::RunFollowDistance(route.back(), slope.back()) == 0.0f);
        float yards = 0.0f;
        for (std::size_t i = 1; i < route.size(); ++i)
            yards += ai::RunFollowDistance(route[i - 1], route[i]);
        CHECK(ai::kDungeonFollowStallMs / 1000.0f + yards / 2.5f <= 20.0f);
    }
}

void TestUnsafeTrackRefused()
{
    auto trail = EntranceTrail();
    auto const& start = stalled.front();
    ai::ApproachPoint const beside{start.x + 10.0f, start.y, start.z};
    CHECK(ai::RunFollowGroundRoute(trail, now, beside, slope.back(), safe, clear, noFloor).empty());
    CHECK(ai::RunFollowGroundRoute(trail, now + ai::kRunFollowTrailMs, start, slope.back(), safe, clear, noFloor).empty());

    auto const cloud = [](ai::ApproachPoint const& p) { return p.z < 26.0f || p.z > 30.0f; };
    CHECK(ai::RunFollowGroundRoute(trail, now, start, slope.back(), cloud, clear, noFloor).empty());
    auto const wall = [](ai::ApproachPoint const&, ai::ApproachPoint const&) { return false; };
    CHECK(ai::RunFollowGroundRoute(trail, now, start, slope.back(), safe, wall, noFloor).empty());

    trail.samples[13].linked = false;
    CHECK(ai::RunFollowGroundRoute(trail, now, start, slope.back(), safe, clear, noFloor).empty());
    trail.samples[13].linked = true;
    trail.samples[13].point.z -= 20.0f;
    CHECK(ai::RunFollowGroundRoute(trail, now, start, slope.back(), safe, clear, noFloor).empty());
    trail.samples[13].point = slope[13];
    trail.samples[13].atMs = trail.samples[12].atMs + 1; // same positions, too quick to walk
    CHECK(ai::RunFollowGroundRoute(trail, now, start, slope.back(), safe, clear, noFloor).empty());
    trail.samples[13].atMs = trail.samples[12].atMs + 1200;
    CHECK(ai::RunFollowGroundRoute(trail, now, start, slope.back(), safe, clear, noFloor).empty());
}

void TestJoinsAndLandings()
{
    ai::RunFollowTrail trail;
    for (std::uint32_t i = 0; i <= 4; ++i)
        trail.Note(i * 1000, ai::ApproachPoint{7.0f * i, 0.0f, 0.0f});

    ai::ApproachPoint const start{3.5f, 3.9f, 0.0f}, above{3.5f, 0.0f, 4.1f}, lead{28.0f, 0.0f, 0.0f};
    auto const join = ai::FindRunFollowJoin(trail, 5000, start);
    CHECK(join && join->next == 1 && join->point.x == start.x);
    CHECK(!ai::FindRunFollowJoin(trail, 5000, above));
    auto const floor = [](ai::ApproachPoint const&) { return true; };
    auto const route = ai::RunFollowGroundRoute(trail, 5000, start, lead, safe, clear, floor);
    CHECK(route.size() == 4);
    CHECK(route.back().x == 14.0f); // 3.5 yd to the first sample and 10.5 yd to the second
}

void TestTrailContinuity()
{
    ai::RunFollowTrail trail;
    trail.Note(7600, slope[0]);
    trail.Note(8500, slope[1]);
    trail.Note(9400, slope[2]);
    CHECK(trail.samples.size() == 3 && trail.samples.back().linked);
    trail.Note(9450, std::nullopt);
    trail.Note(9500, slope[3]);
    CHECK(trail.samples.size() == 4 && !trail.samples.back().linked);
    trail.Note(9550, slope[3]);
    CHECK(trail.samples.size() == 4);
    trail.Note(127600, std::nullopt);
    CHECK(trail.samples.size() == 4);
    trail.Note(127601, std::nullopt);
    CHECK(trail.samples.size() == 3);
    CHECK(trail.samples.front().point.z == slope[1].z);

    ai::RunFollowTrail foot;
    foot.NoteFoot(0, ai::ApproachPoint{0.0f, 0.0f, 0.0f});
    foot.NoteFoot(800, ai::ApproachPoint{0.0f, 0.0f, 0.0f});
    foot.NoteFoot(850, ai::ApproachPoint{5.0f, 0.0f, 0.0f});
    CHECK(foot.samples.size() == 2 && !foot.samples.back().linked);
}
}

int main()
{
    TestEntranceDescent();
    TestUnsafeTrackRefused();
    TestJoinsAndLandings();
    TestTrailContinuity();
    std::cout << "Run slope follow policy passed\n";
}
