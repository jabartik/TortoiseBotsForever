#include "../ai/playerbot/policy/move/RunFollowTrailPolicy.h"
#include "../runtime/RemoteCommanderPolicy.h"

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
constexpr std::array<ai::ApproachPoint, 5> slope{{
    {-5911.9f, -980.3f, 57.8f},
    {-5910.0f, -983.2f, 52.6f},
    {-5908.1f, -986.1f, 47.3f},
    {-5905.2f, -990.5f, 39.4f},
    {-5904.7f, -991.1f, 38.2f}
}};
constexpr float safeDrop = TortoiseBots::RemoteCommander::kDirectMaxDropYd;

void TestEntranceDescent()
{
    ai::ApproachPoint const stalled{-5909.2f, -981.9f, 57.6f};
    auto const supported = [](ai::ApproachPoint const&) { return true; };
    CHECK(ai::RunFollowSegmentAllowed(stalled, slope[0], false, safeDrop, supported));
    CHECK(ai::RunFollowDistance(slope[2], slope[3]) > 9.49f);
    for (std::size_t i = 1; i < slope.size(); ++i)
        CHECK(ai::RunFollowSegmentAllowed(slope[i - 1], slope[i], true, safeDrop, supported));

    // A steeper recorded chord still needs floor between the ends.
    ai::ApproachPoint const steepEnd{-5908.1f, -986.8f, 42.0f};
    CHECK(ai::RunFollowSegmentAllowed(slope[2], steepEnd, true, safeDrop, supported));
    CHECK(!ai::RunFollowSegmentAllowed(slope[2], steepEnd, false, safeDrop, supported));
    auto const gap = [&](ai::ApproachPoint const& p) { return p.z <= steepEnd.z + 0.1f; };
    CHECK(!ai::RunFollowSegmentAllowed(slope[2], steepEnd, true, safeDrop, gap));
}

void TestShaftRefused()
{
    auto const supported = [](ai::ApproachPoint const&) { return true; };
    ai::ApproachPoint const top{-276.5f, 2292.9f, 76.2f}, bottom{-276.5f, 2294.9f, 5.5f};
    CHECK(!ai::RunFollowSegmentAllowed(top, bottom, true, safeDrop, supported));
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
}
}

int main()
{
    TestEntranceDescent();
    TestShaftRefused();
    TestTrailContinuity();
    std::cout << "Run slope follow policy passed\n";
}
