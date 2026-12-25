// Standalone test for the player-floor rule (ai/playerbot/policy/move/LeaderFloorPolicy.h, #1319): in a real player's
// party a follower above or below him is not in his place, and the station's give-up measures with the height too.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_leader_floor_policy.cpp -o /tmp/test_leader_floor_policy
//   /tmp/test_leader_floor_policy

#include "../ai/playerbot/policy/move/LeaderFloorPolicy.h"
#include "../ai/playerbot/FormationStationPolicy.h"
#include "../runtime/RunTraceRecords.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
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

// A walk that gets to him.
static LeaderFloorRoute To(float yd, P const& player) { return LeaderFloorRoute{ yd, player }; }

static auto const kClear = [](float&, float&, float&, bool) { return FormationSlotRead::Clear; };

static void TestLiveGeometry()
{
    P const bot = kWayUp.front();
    P const player = kWayUp.back();
    float const up = Walk(kWayUp);
    CHECK(up > 100.0f && LeaderFloorStraightYd(bot, player) < 21.0f);

    LeaderFloorVerdict memory;
    int asked = 0;
    CHECK(LeaderFloorApartAnswer(memory, bot, player, 1000, [&] { ++asked; return To(up, player); }) == up);
    // Standing: the kept answer, no second walk read, however long it lasts.
    CHECK(LeaderFloorApartAnswer(memory, bot, player, 60000, [&] { ++asked; return To(up, player); }) == up);
    CHECK(asked == 1);
}

static void TestOtherFloor()
{
    P const under{ 0, 0, 77 };
    CHECK(LeaderFloorOtherFloor(under, P{ 3, 0, 91 }, 115.0f));
    CHECK(!LeaderFloorOtherFloor(under, P{ 3, 0, 80 }, 115.0f)); // within the floor height
    CHECK(!LeaderFloorOtherFloor(P{ 0, 0, 91 }, P{ 0, 0, 91 }, 115.0f));
    CHECK(LeaderFloorOtherFloor(under, P{ 20, 0, 85 }, 90.0f)); // a balcony: beside him, the walk goes round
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
    CHECK(LeaderFloorOtherFloor(stair.front(), stair.back(), walk));
    // A quarter turn below him is under the floor height: the ordinary station.
    CHECK(!LeaderFloorOtherFloor(stair[12], stair.back(), walk / 4.0f));
}

// A steep slope outdoors: the walk is the straight line, so nothing changes. Flat ground asks no walk at all.
static void TestSlopeAndFlatUnchanged()
{
    P const player{ 0, 0, 20 };
    P const bot{ 12, 0, 14 };
    float const straight = LeaderFloorStraightYd(bot, player);
    LeaderFloorVerdict memory;
    CHECK(LeaderFloorApartAnswer(memory, bot, player, 1000, [&] { return To(straight * 1.05f, player); }) == 0.0f);
    LeaderFloorVerdict flat;
    int asked = 0;
    CHECK(LeaderFloorApartAnswer(flat, P{ 1, 0, 20 }, player, 1000, [&] { ++asked; return To(500.0f, player); }) == 0.0f);
    CHECK(asked == 0);

    // The station on flat ground, as before: arrived inside a yard, no walk, and the aim is measured from above.
    FormationStationMemory station;
    FormationStationTick(station, 1, 0.5f, 0.0f, 0.0f, 3.0f, 0.0f, 0.0f, 0.0f, 20.0f, 0, false, 1000, false, kClear);
    CHECK(station.settled && !station.wantWalk);
    station.slotX = 9.0f;
    station.slotY = 0.0f;
    FormationStationAimed(station, 0.0f, 0.0f, 1000, true);
    CHECK(station.aimDistanceYd == 9.0f);
    CHECK(!FormationStationWalksToLeader(station, 1, 0.0f, false, 5000));
}

// The player on a bridge, the bot under it.
static void TestBridge()
{
    LeaderFloorVerdict memory;
    CHECK(LeaderFloorApartAnswer(memory, P{ 0, 0, 0 }, P{ 0, 0, 12 }, 1000, [] { return To(90.0f, P{ 0, 0, 12 }); }) == 90.0f);
}

// A kept answer is read again once an end moved.
static void TestVerdictStands()
{
    LeaderFloorVerdict memory;
    P const at{ 0, 0, 0 };
    CHECK(!memory.Stands(at, at, 0));
    LeaderFloorApartAnswer(memory, at, P{ 0, 0, 10 }, 1000, [] { return To(90.0f, P{ 0, 0, 10 }); });
    P const leader{ 0, 0, 10 };
    CHECK(memory.Stands(P{ 1.5f, 0, 0 }, leader, 90000));
    CHECK(memory.Stands(P{ 4, 0, 0 }, leader, 1400));
    CHECK(!memory.Stands(P{ 4, 0, 0 }, leader, 1600));
    CHECK(!memory.Stands(P{ 7, 0, 0 }, leader, 1001));
}

// The station: from above the bot stands on its slot. On another floor it is not there, and walks.
static void TestStationBelowIsNotArrived()
{
    FormationStationMemory flat;
    FormationStationTick(flat, 1, 10.0f, 10.0f, 10.0f, 12.0f, 0.0f, 10.0f, 10.0f, 91.0f, 0, false, 1000, false, kClear);
    CHECK(flat.settled && !flat.wantWalk);
    // Settled on the floor, then on another one without a step of either seen from above: it walks again.
    FormationStationTick(flat, 1, 10.0f, 10.0f, 10.0f, 12.0f, 0.0f, 10.0f, 10.0f, 91.0f, 0, false, 1500, false, kClear,
        115.0f);
    CHECK(flat.wantWalk);
}

// Eight yards straight below his place, a stair close by (a short way up): he has not arrived.
static void TestEightStraightBelow()
{
    P const player{ 0, 0, 20 };
    P const bot{ 0.3f, 0, 12 };
    LeaderFloorVerdict memory;
    float const apart = LeaderFloorApartAnswer(memory, bot, player, 1000, [&] { return To(20.0f, player); });
    FormationStationMemory station;
    FormationStationTick(station, 1, bot.x, bot.y, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 20.0f, 0, false, 1000, false, kClear,
        apart);
    CHECK(!station.settled && station.wantWalk);
}

// Three failed looks from below: the slot is given up, and the walk to the player's own point takes over.
static void TestThreeFailedLooksThenTheWalkToThePlayer()
{
    FormationStationMemory station;
    std::uint32_t now = 1000;
    for (int i = 0; i < 8 && !station.gaveUp; ++i, now += kFormationStationReaimMs)
    {
        FormationStationTick(station, 1, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 20.0f, 0, false, now, false, kClear,
            20.0f);
        if (station.wantWalk) // accepted, and the bot never moves
            FormationStationAimed(station, 0.3f, 0.0f, now, true);
    }
    CHECK(station.gaveUp);
    CHECK(station.aimDistanceYd == 20.0f); // the give-up measured with the height too
    CHECK(FormationStationWalksToLeader(station, 1, 20.0f, false, now));
    CHECK(!FormationStationWalksToLeader(station, 1, 20.0f, false, now + 500));   // not every tick
    CHECK(FormationStationWalksToLeader(station, 1, 20.0f, false, now + 2500));   // again while it stands
    CHECK(!FormationStationWalksToLeader(station, 1, 20.0f, true, now + 9000));   // it walks
    CHECK(!FormationStationWalksToLeader(station, 1, 0.0f, false, now + 9000));   // back on his floor
    CHECK(!FormationStationWalksToLeader(station, 2, 20.0f, false, now + 9000));  // another formation
}

// A walk up that shortens the way counts as headway, though it looks no nearer from above.
static void TestHeadwayOnTheWayUp()
{
    FormationStationMemory station;
    station.formation = 1;
    station.apartYd = 110.0f;
    FormationStationAimed(station, 0.0f, 0.0f, 1000, false);
    CHECK(station.aims == 1);
    station.apartYd = 80.0f;
    FormationStationAimed(station, 0.0f, 0.0f, 1500, true);
    CHECK(station.aims == 0);
}

// The trace record that tells the next recording where the bot was wanted.
static void TestFollowPlaceRecord()
{
    TortoiseBots::RunTrace::Event const e =
        TortoiseBots::RunTrace::FollowPlaceEvent(7, "station-other-floor", -236, 2145.04f, 77, -240, 2160, 90.5f);
    CHECK(e.ev == "follow_place" && e.a == 7 && e.s == "station-other-floor");
    CHECK(e.s2 == "to -236.0 2145.0 77.0 player -240.0 2160.0 90.5");
    FormationStationMemory station;
    CHECK(std::string(FormationStationPlaceWhy(station)) == "station");
    station.apartYd = 20.0f;
    CHECK(std::string(FormationStationPlaceWhy(station)) == "station-other-floor");
}

// The player on a rock 6 yd up with no way to it, the bot eating right below: the route stops short, so the flat rule counts:
// arrived, and left in peace for 15 s or until the player moves 5 yd.
static void TestUnreachableRock()
{
    P const player{ 0, 0, 26 };
    P const bot{ 0.5f, 0, 20 };
    P const foot{ 0, 0, 20 };
    LeaderFloorVerdict memory;
    int asked = 0;
    auto const stops = [&] { ++asked; return LeaderFloorRoute{ 0.5f, foot }; };
    float const apart = LeaderFloorApartAnswer(memory, bot, player, 1000, stops);
    CHECK(apart == 0.0f);

    FormationStationMemory station;
    FormationStationTick(station, 1, bot.x, bot.y, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 26.0f, 0, false, 1000, false, kClear,
        apart);
    CHECK(station.settled && !station.wantWalk);
    CHECK(!FormationStationWalksToLeader(station, 1, apart, false, 60000));

    // Wherever the bot sits meanwhile, and the player shifts a little: no new search, no walk.
    CHECK(LeaderFloorApartAnswer(memory, P{ 9, 0, 20 }, P{ 4, 0, 26 }, 15900, stops) == 0.0f);
    CHECK(asked == 1);
    // After 15 s it is read again, and so it is once he moved more than 5 yd.
    LeaderFloorApartAnswer(memory, bot, player, 16000, stops);
    CHECK(asked == 2);
    LeaderFloorApartAnswer(memory, bot, P{ 6, 0, 26 }, 16100, stops);
    CHECK(asked == 3);
}

// Where a route ends decides: by him, or short of him in height or beside him.
static void TestRouteReaches()
{
    P const player{ 0, 0, 26 };
    CHECK(LeaderFloorRouteReaches(P{ 1, 1, 25 }, player));
    CHECK(!LeaderFloorRouteReaches(P{ 0, 0, 20 }, player));
    CHECK(!LeaderFloorRouteReaches(P{ 5, 0, 26 }, player));
}

int main()
{
    TestLiveGeometry();
    TestOtherFloor();
    TestSpiralStair();
    TestSlopeAndFlatUnchanged();
    TestBridge();
    TestVerdictStands();
    TestStationBelowIsNotArrived();
    TestEightStraightBelow();
    TestThreeFailedLooksThenTheWalkToThePlayer();
    TestHeadwayOnTheWayUp();
    TestFollowPlaceRecord();
    TestUnreachableRock();
    TestRouteReaches();
    std::printf("test_leader_floor_policy: %d checks OK\n", checks);
    return 0;
}
