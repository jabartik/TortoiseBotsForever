// Standalone test for the player-floor rule (ai/playerbot/policy/move/LeaderFloorPolicy.h, #1319): in a real player's
// party a follower straight below him is not in his place, and a place off his floor or a long way round does not count.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_leader_floor_policy.cpp -o /tmp/test_leader_floor_policy
//   /tmp/test_leader_floor_policy

#include "../ai/playerbot/policy/move/LeaderFloorPolicy.h"
#include "../ai/playerbot/FormationStationPolicy.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace ai;

static int checks = 0;
#define CHECK(x) do { \
    ++checks; \
    if (!(x)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); \
        std::exit(1); \
    } \
} while (0)

using P = LeaderFloorPoint;

static float Walk(std::vector<P> const& way)
{
    float yd = 0.0f;
    for (std::size_t i = 1; i < way.size(); ++i)
        yd += LeaderFloorStraightYd(way[i - 1], way[i]);
    return yd;
}

// Shadowfang Keep, measured: a follower on the ground floor under the party, and the way up a follower took from there.
static std::vector<P> const kWayUp = { { -236, 2145, 77 }, { -231, 2140, 81 }, { -221, 2115, 78 }, { -204, 2108, 80 },
    { -195, 2142, 86 }, { -208, 2144, 90 }, { -222, 2146, 91 }, { -240, 2160, 90 } };

static void TestLiveGeometry()
{
    P const bot = kWayUp.front();
    P const player = kWayUp.back();
    float const up = Walk(kWayUp);
    CHECK(up > 100.0f && LeaderFloorStraightYd(bot, player) < 21.0f);

    LeaderFloorVerdict memory;
    int asked = 0;
    float const apart = LeaderFloorApartAnswer(memory, bot, player, 1000, [&] { ++asked; return up; });
    CHECK(apart == up);
    // Standing: the kept answer, no second walk read, however long it lasts.
    CHECK(LeaderFloorApartAnswer(memory, bot, player, 60000, [&] { ++asked; return up; }) == up);
    CHECK(asked == 1);

    // A spot beside the player but on the ground floor under him: off his floor, the walk from him to it goes round.
    P const under{ -237, 2163, 77 };
    LeaderFloorVerdict place;
    CHECK(LeaderFloorPlaceRefusedAnswer(place, bot, player, under, 1000,
        [&](P const&, P const&) { return up; }));
    // A spot on his own floor: the walk to it is as long as the walk to him, so it counts.
    P const beside{ -236, 2162, 90 };
    LeaderFloorVerdict other;
    CHECK(!LeaderFloorPlaceRefusedAnswer(other, bot, player, beside, 1000,
        [&](P const&, P const&) { return up; }));
}

static void TestTwoFloorsStraightAbove()
{
    CHECK(LeaderFloorOtherFloor(77.0f, 91.0f, 115.0f, 14.0f));
    CHECK(!LeaderFloorOtherFloor(77.0f, 80.0f, 115.0f, 3.0f)); // within the floor height
    CHECK(!LeaderFloorOtherFloor(91.0f, 91.0f, 115.0f, 0.0f));
}

// A spiral stair, radius 5, one turn up 8 yd: straight above, a turn of walking.
static void TestSpiralStair()
{
    std::vector<P> stair;
    for (int i = 0; i <= 16; ++i)
    {
        float const a = i * 6.2831853f / 16.0f;
        stair.push_back(P{ 5.0f * std::cos(a), 5.0f * std::sin(a), 0.5f * i });
    }
    float const walk = Walk(stair);
    CHECK(walk > 30.0f);
    CHECK(LeaderFloorOtherFloor(stair.front().z, stair.back().z, walk, 8.0f));
    // A quarter turn below him is under the floor height: the ordinary station.
    CHECK(!LeaderFloorOtherFloor(stair[12].z, stair.back().z, Walk(stair) / 4.0f, 7.5f));
}

// A steep slope outdoors: the walk is the straight line, so nothing changes.
static void TestSlopeOutdoors()
{
    P const player{ 0, 0, 20 };
    P const bot{ 12, 0, 14 };
    P const spot{ 8, 0, 14 };
    float const straight = LeaderFloorStraightYd(bot, player);
    LeaderFloorVerdict memory;
    CHECK(LeaderFloorApartAnswer(memory, bot, player, 1000, [&] { return straight * 1.05f; }) == 0.0f);
    LeaderFloorVerdict place;
    CHECK(!LeaderFloorPlaceRefusedAnswer(place, bot, player, spot, 1000,
        [](P const& from, P const& to) { return LeaderFloorStraightYd(from, to) * 1.05f; }));
}

// Flat ground: one walk is read, not two, and every ordinary slot counts, also a wide one from right beside him.
static void TestFlatGround()
{
    P const player{ 0, 0, 0 };
    P const bot{ 1, 0, 0 };
    P const spot{ -18, 0, 0 };
    LeaderFloorVerdict place;
    int asked = 0;
    CHECK(!LeaderFloorPlaceRefusedAnswer(place, bot, player, spot, 1000, [&](P const& from, P const& to) {
        ++asked;
        return LeaderFloorStraightYd(from, to);
    }));
    CHECK(asked == 1);
    // A spot behind a wall on the same floor: far longer than the walk to him.
    LeaderFloorVerdict wall;
    P const behind{ -6, 0, 0 };
    CHECK(LeaderFloorPlaceRefusedAnswer(wall, bot, player, behind, 1000, [&](P const& from, P const& to) {
        return to.x == behind.x && from.x == bot.x ? 60.0f : LeaderFloorStraightYd(from, to);
    }));
}

// The player on a bridge, the bot under it.
static void TestBridge()
{
    P const player{ 0, 0, 12 };
    P const bot{ 0, 0, 0 };
    LeaderFloorVerdict memory;
    CHECK(LeaderFloorApartAnswer(memory, bot, player, 1000, [] { return 90.0f; }) == 90.0f);
    P const underIt{ 3, 0, 0 };
    LeaderFloorVerdict place;
    CHECK(LeaderFloorPlaceRefusedAnswer(place, bot, player, underIt, 1000, [](P const& from, P const& to) {
        return from.z == 0.0f && to.z == 0.0f ? 3.0f : 90.0f; // short from the bot, the long way from the player
    }));
}

// A kept answer is read again once an end moved.
static void TestVerdictStands()
{
    LeaderFloorVerdict memory;
    P const at{ 0, 0, 0 };
    CHECK(!memory.Stands(at, at, at, 0));
    memory.Keep(1.0f, at, at, at, 1000);
    CHECK(memory.Stands(P{ 1.5f, 0, 0 }, at, at, 90000));
    CHECK(memory.Stands(P{ 4, 0, 0 }, at, at, 1400));
    CHECK(!memory.Stands(P{ 4, 0, 0 }, at, at, 1600));
    CHECK(!memory.Stands(P{ 7, 0, 0 }, at, at, 1001));
}

// The station: from above the bot stands on its slot. On another floor it is not there, and walks.
static void TestStationBelowIsNotArrived()
{
    auto const clear = [](float&, float&, float&, bool) { return FormationSlotRead::Clear; };
    FormationStationMemory flat;
    FormationStationTick(flat, 1, 10.0f, 10.0f, 10.0f, 12.0f, 0.0f, 10.0f, 10.0f, 91.0f, 0, false, 1000, false, clear);
    CHECK(flat.settled && !flat.wantWalk);

    FormationStationMemory below;
    FormationStationTick(below, 1, 10.0f, 10.0f, 10.0f, 12.0f, 0.0f, 10.0f, 10.0f, 91.0f, 0, false, 1000, false, clear,
        115.0f);
    CHECK(!below.settled && below.wantWalk);

    // Settled on the floor, then on another one without a step of either seen from above: it walks again.
    FormationStationTick(flat, 1, 10.0f, 10.0f, 10.0f, 12.0f, 0.0f, 10.0f, 10.0f, 91.0f, 0, false, 1500, false, clear,
        115.0f);
    CHECK(flat.wantWalk);
}

int main()
{
    TestLiveGeometry();
    TestTwoFloorsStraightAbove();
    TestSpiralStair();
    TestSlopeOutdoors();
    TestFlatGround();
    TestBridge();
    TestVerdictStands();
    TestStationBelowIsNotArrived();
    std::printf("test_leader_floor_policy: %d checks OK\n", checks);
    return 0;
}
