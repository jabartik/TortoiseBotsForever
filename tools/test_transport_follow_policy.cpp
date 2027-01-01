// Standalone test for the follow-time transport decision
// (runtime/policy/movement/TransportFollowPolicy.h): at the transport boundary the follow relocates, it never walks. A
// bot within reach of a master on a stopped platform boards by being put on his own deck spot; a passenger stays aboard
// while the master rides and while its own platform is under way; once the platform stops and the master is off every
// platform and his position has settled, the bot is put on his own position. A platform under way is never boarded or
// left, a platform far above or below is never snapped across, and stale transport state is cleared instead of freezing.
// The master's settle watch is pure too. No navmesh or static-height sample is consulted: around a lift station or a
// tram platform those answer the mesa or the pit, never the floor the master stands on.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_transport_follow_policy.cpp -o /tmp/test_transport_follow
//   /tmp/test_transport_follow

#include "../runtime/policy/movement/TransportFollowPolicy.h"
#include "../ai/playerbot/policy/travel/TransportWaitPolicy.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

using ai::TransportFollowPolicy::DecideTransportFollow;
using ai::TransportFollowPolicy::DeckSampleReusable;
using ai::TransportFollowPolicy::MasterSettled;
using ai::TransportFollowPolicy::MasterSettledWatch;
using ai::TransportFollowPolicy::ResetMasterSettled;
using ai::TransportFollowPolicy::TransportFollowInput;
using ai::TransportFollowPolicy::TransportFollowStep;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

static TransportFollowInput Base()
{
    TransportFollowInput in;
    in.sameMap = true;
    in.distance2d = 5.0f;
    in.levelGap = 0.0f;
    // A platform at its stop, and the bot's own platform (if any) stopped too.
    in.platformStopped = true;
    in.botPlatformStopped = true;
    return in;
}

// Both on solid ground, or both on the same platform: following handles it.
static void TestNothingToDo()
{
    CHECK(DecideTransportFollow(Base()) == TransportFollowStep::None);

    TransportFollowInput same = Base();
    same.botAboard = true;
    same.masterAboard = true;
    same.sameTransport = true;
    CHECK(DecideTransportFollow(same) == TransportFollowStep::None);
}

// A master on another map is the host catch-up's job, never a boarding.
static void TestOtherMap()
{
    TransportFollowInput in = Base();
    in.masterAboard = true;
    in.sameTransport = false;
    in.sameMap = false;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::None);
}

// A master on a stopped platform: within 20 yd 2D and 12 yd height the bot is relocated onto his deck spot; farther off
// ordinary following walks it to the pier or station edge (the board itself is never a walk). A platform under way
// holds, and a bot already riding its own platform never boards another.
static void TestBoard()
{
    TransportFollowInput in = Base();
    in.masterAboard = true;
    in.sameTransport = false;
    in.distance2d = 5.0f;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Board);
    in.distance2d = 20.0f;         // the reach, inclusive
    in.levelGap = 12.0f;           // the height band, inclusive
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Board);
    in.distance2d = 20.1f;         // refused: ordinary follow closes the gap
    CHECK(DecideTransportFollow(in) == TransportFollowStep::None);
    in.distance2d = 20.0f;
    in.levelGap = 12.1f;           // another floor: refused
    CHECK(DecideTransportFollow(in) == TransportFollowStep::None);

    in = Base();
    in.masterAboard = true;
    in.sameTransport = false;
    in.platformStopped = false;    // just left its stop, still within reach: board onto his deck offset
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Board);

    in = Base();
    in.masterAboard = true;
    in.sameTransport = false;
    in.platformStopped = false;    // under way and out of reach: hold, never walk toward it
    in.levelGap = 20.0f;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);

    in = Base();
    in.masterAboard = true;
    in.botAboard = true;
    in.sameTransport = false;      // the bot rides its own platform
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);
}

// A master beyond the board reach is refused even when the decision is asked directly: no snap across a shaft.
static void TestBoardOutOfReachIsNotABoard()
{
    TransportFollowInput in = Base();
    in.masterAboard = true;
    in.sameTransport = false;
    in.distance2d = 65.0f;
    CHECK(DecideTransportFollow(in) != TransportFollowStep::Board);
    in.distance2d = 6.0f;
    in.levelGap = 40.0f;           // the mesa above the Great Lift's top stop
    CHECK(DecideTransportFollow(in) != TransportFollowStep::Board);
}

// A passenger stays aboard while the master rides and while its own platform is under way. Only a stopped platform, a
// master off every transport, and a settled master within 30 yd / 15 yd turn into a leave.
static void TestStayAndLeave()
{
    TransportFollowInput in = Base();
    in.botAboard = true;
    in.masterAboard = true;
    in.sameTransport = false;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);

    in.masterAboard = false;
    in.masterSettled = true;
    in.botPlatformStopped = false; // the master left mid-ride: stay until the stop
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);

    in.botPlatformStopped = true;
    in.masterSettled = false;      // still falling, teleporting, or moving
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);

    in.masterSettled = true;
    in.distance2d = 30.0f;         // the reach, inclusive
    in.levelGap = 15.0f;           // the height band, inclusive
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Leave);
    in.distance2d = 30.1f;         // far: keep riding, the catch-up owns the gap
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);
    in.distance2d = 10.0f;
    in.levelGap = 15.1f;           // another floor: keep riding
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);
}

static void TestStoppedRouteLeave()
{
    constexpr float deckX = 1371.0f, deckY = -4626.0f, deckZ = 54.0f;
    TransportFollowInput in = Base();
    in.botAboard = true;
    in.botRouteTransport = true;
    in.sameTransport = false;
    in.masterOnDryGround = true;
    in.distance2d = std::hypot(1407.0f - deckX, -4626.0f - deckY);
    in.levelGap = std::fabs(54.0f - deckZ);
    for (int passenger = 0; passenger < 3; ++passenger)
        CHECK(DecideTransportFollow(in) == TransportFollowStep::Leave);

    in.botPlatformStopped = false;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);
    in.botPlatformStopped = true;
    in.masterAboard = true;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);
    in.masterAboard = false;
    in.sameMap = false;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::None);
    in.sameMap = true;
    in.botRouteTransport = false;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);
    in.botRouteTransport = true;

    in.distance2d = 96.0f;
    in.levelGap = 28.0f;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Leave);
    in.distance2d = 96.1f;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);

    in.distance2d = 5.0f;
    in.levelGap = 0.0f;
    in.masterOnDryGround = false;
    in.masterSettled = true;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);
}

// A bot aboard whose master is out of the leave reach never hands back to ordinary following: it keeps riding.
static void TestNoHandOffAboard()
{
    TransportFollowInput in = Base();
    in.botAboard = true;
    in.sameTransport = false;
    in.masterSettled = true;
    in.botPlatformStopped = false;
    in.distance2d = 120.0f;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::Wait);
}

// The settle watch: the master's position must have held for a second, and any fall or teleport in flight restarts it.
static void TestMasterSettledWatch()
{
    MasterSettledWatch watch;
    CHECK(!MasterSettled(watch, false, false, 1.0f, 2.0f, 3.0f, 1000)); // the first look starts the clock
    CHECK(!MasterSettled(watch, false, false, 1.0f, 2.0f, 3.0f, 1999));
    CHECK(MasterSettled(watch, false, false, 1.0f, 2.0f, 3.0f, 2000));

    // A move of a yard or more restarts it.
    CHECK(!MasterSettled(watch, false, false, 2.0f, 2.0f, 3.0f, 2500));
    CHECK(!MasterSettled(watch, false, false, 2.0f, 2.0f, 3.0f, 3499));
    CHECK(MasterSettled(watch, false, false, 2.0f, 2.0f, 3.0f, 3500));

    // Less than a yard of drift is still the same spot.
    CHECK(MasterSettled(watch, false, false, 2.9f, 2.0f, 3.0f, 3600));

    // Falling or a teleport pending always restarts the clock.
    CHECK(!MasterSettled(watch, true, false, 2.9f, 2.0f, 3.0f, 3700));
    CHECK(!MasterSettled(watch, false, false, 2.9f, 2.0f, 3.0f, 3800));
    CHECK(!MasterSettled(watch, false, true, 2.9f, 2.0f, 3.0f, 4400));
    CHECK(!MasterSettled(watch, false, false, 2.9f, 2.0f, 3.0f, 4500));
    CHECK(MasterSettled(watch, false, false, 2.9f, 2.0f, 3.0f, 5500));

    // The caller can reset it explicitly (the master boarded a platform).
    ResetMasterSettled(watch);
    CHECK(!MasterSettled(watch, false, false, 2.9f, 2.0f, 3.0f, 6000));
    CHECK(!MasterSettled(watch, false, false, 2.9f, 2.0f, 3.0f, 6999));
    CHECK(MasterSettled(watch, false, false, 2.9f, 2.0f, 3.0f, 7000));
}

// Review of 87349867f (low): the ~530-ray deck sample is reused only while nothing moved and it is fresh.
static void TestDeckSampleReuse()
{
    CHECK(DeckSampleReusable(true, 0, 0.0f, 0.0f));
    CHECK(DeckSampleReusable(true, 1999, 0.49f, 0.49f));
    CHECK(!DeckSampleReusable(false, 0, 0.0f, 0.0f));   // another platform
    CHECK(!DeckSampleReusable(true, 2000, 0.0f, 0.0f)); // stale
    CHECK(!DeckSampleReusable(true, 0, 0.5f, 0.0f));    // the bot moved
    CHECK(!DeckSampleReusable(true, 0, 0.0f, 0.5f));    // the platform moved (left its stop)
}

// Stale transport state with no transport behind it is cleared, never turned
// into a teleport, whether or not the master is aboard.
static void TestStaleTransport()
{
    TransportFollowInput in = Base();
    in.botStaleTransport = true;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::DetachStale);

    in.masterAboard = true;
    in.sameTransport = false;
    CHECK(DecideTransportFollow(in) == TransportFollowStep::DetachStale);
}

// #577: the ride's own walk before a boarding step ends on the first floor at the deck's level on the line from
// the deck point toward the bot, never on the polygon below a deck over its trench or shaft. A fake map: the deck point
// (0, 0) at z 6.9 stands over a trench (floor -11.5) until x 6, where the station floor at 6.9 begins. The follow no
// longer samples a point; the ride does.
static void TestDeckEdgePoint()
{
    using ai::FindDeckEdgePoint;
    ai::DeckPoint edge;
    auto const trenchFloor = [](float x, float, float& floorZ)
    {
        floorZ = x < 6.0f ? -11.5f : 6.9f;
        return true;
    };
    CHECK(FindDeckEdgePoint(0.0f, 0.0f, 6.9f, 30.0f, 0.0f, 2.5f, trenchFloor, edge) &&
        std::fabs(edge.x - 6.0f) < 1.5f && std::fabs(edge.z - 6.9f) < 0.01f);
    // The bot already on the station floor at the deck edge: its own spot is the edge.
    CHECK(FindDeckEdgePoint(0.0f, 0.0f, 6.9f, 6.0f, 0.0f, 2.5f, trenchFloor, edge) && std::fabs(edge.x - 6.0f) < 0.01f);
    // A deck over open water with no pier in the line: no edge, the ride holds.
    auto const waterOnly = [](float, float, float& floorZ)
    {
        floorZ = -40.0f;
        return true;
    };
    CHECK(!FindDeckEdgePoint(0.0f, 0.0f, 5.4f, 30.0f, 0.0f, 2.5f, waterOnly, edge));
    // A floor 2 yd low is still the deck's level (the live bottom exit landed 2 yd low and passed).
    auto const lowFloor = [](float, float, float& floorZ)
    {
        floorZ = 4.4f;
        return true;
    };
    CHECK(FindDeckEdgePoint(0.0f, 0.0f, 5.4f, 20.0f, 0.0f, 2.5f, lowFloor, edge));
    // A ray miss is not the edge: the search skips it and takes the floor behind it.
    auto const holes = [](float x, float, float& floorZ)
    {
        if (x < 10.0f)
            return false;
        floorZ = 6.9f;
        return true;
    };
    CHECK(FindDeckEdgePoint(0.0f, 0.0f, 6.9f, 20.0f, 0.0f, 2.5f, holes, edge) && std::fabs(edge.x - 10.0f) < 1.5f);
}

// #577: a passenger at local z +4.4 / -3.39 on a deck whose own local z is 0.595 is off the deck; a
// passenger within the band, or on a hull whose deck is not at local z 0, is not.
static void TestPassengerOffDeck()
{
    using ai::TransportFollowPolicy::PassengerOffDeck;
    CHECK(!PassengerOffDeck(0.595f, 0.595f));
    CHECK(!PassengerOffDeck(2.9f, 0.595f));             // within the 2.5 yd band
    CHECK(PassengerOffDeck(4.995f, 0.595f));            // live +4.4 above the deck
    CHECK(PassengerOffDeck(-2.795f, 0.595f));           // live -3.39 below the deck
    CHECK(!PassengerOffDeck(-3.39f, -3.39f));           // a deck that is not at local z 0
    CHECK(PassengerOffDeck(0.0f, 4.0f));                // ... and the same offset measured from it
}

// #577 item 4: 30 yd on the same map is not "beside" when the bot is yards below the master (a lift landing under the
// deck): the placement must happen again.
static void TestBesideHirer()
{
    using ai::TransportFollowPolicy::BesideHirer;
    CHECK(BesideHirer(true, 5.0f, 0.0f));
    CHECK(BesideHirer(true, 30.0f, -3.0f));
    CHECK(!BesideHirer(true, 30.1f, 0.0f));             // out of the radius
    CHECK(!BesideHirer(true, 5.0f, 5.0f));              // 5 yd below: not beside
    CHECK(!BesideHirer(true, 5.0f, -3.01f));
    CHECK(!BesideHirer(false, 0.0f, 0.0f));             // another map
}

int main()
{
    TestNothingToDo();
    TestOtherMap();
    TestBoard();
    TestBoardOutOfReachIsNotABoard();
    TestStayAndLeave();
    TestStoppedRouteLeave();
    TestNoHandOffAboard();
    TestMasterSettledWatch();
    TestDeckSampleReuse();
    TestStaleTransport();
    TestDeckEdgePoint();
    TestPassengerOffDeck();
    TestBesideHirer();
    std::printf("transport_follow_policy: %d checks passed\n", checks);
    return 0;
}
