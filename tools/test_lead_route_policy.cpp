// Unit tests for ai/playerbot/policy/move/LeadRoutePolicy.h (TortoiseBots.Run.HoldUnreachableLead).
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra -I. tools/test_lead_route_policy.cpp -o /tmp/test_lead_route_policy && /tmp/test_lead_route_policy

#include "ai/playerbot/policy/move/LeadRoutePolicy.h"

#include <cstdio>
#include <vector>

static int g_checks = 0;
static int g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

using Point = ai::LeadRoutePoint;
using Route = std::vector<Point>;

// Blackrock Depths 649: the mage on a gallery, the tank below it 160 yd away, no navmesh link between them. The search went
// north-east round and ended 62 yd under the tank: 1039 yd of walking away from him.
static Point const kMage{ 934.0f, -248.0f, -49.0f };
static Point const kTank{ 902.0f, -405.0f, -48.0f };
static Route const kGallery{ kMage, { 938.0f, -234.0f, -49.0f }, { 959.0f, -216.0f, -49.0f }, { 980.0f, -213.0f, -49.0f },
    { 1023.0f, -212.0f, -49.0f }, { 1057.0f, -192.0f, -55.0f }, { 1074.0f, -177.0f, -60.0f }, { 1269.0f, -256.0f, -80.0f },
    { 917.0f, -389.0f, -110.0f } };

constexpr float kReach = 26.0f;   // AiPlayerbot.SpellDistance

static bool Away(Route const& route, Point const& goal, Point const& lead, Point const& member)
{
    return ai::LeadRouteLeadsAway(route, goal, lead, member, kReach);
}

static void TestGallery()
{
    CHECK(Away(kGallery, kTank, kTank, kMage));
    // The same way round that does reach him is a long but good way: walked.
    Route finished = kGallery;
    finished.push_back(kTank);
    CHECK(!Away(finished, kTank, kTank, kMage));
}

static void TestComesCloser()
{
    // A route that stops short but only ever comes closer is walked (the next search goes on from there).
    Route const closer{ kMage, { 925.0f, -290.0f, -49.0f }, { 912.0f, -340.0f, -48.0f } };
    CHECK(!Away(closer, kTank, kTank, kMage));
    CHECK(!Away(Route{}, kTank, kTank, kMage));
}

static void TestSpiralStair()
{
    // The lead 10 yd off and 20 yd down; the only way first goes 60 yd away round the stair and ends at him: walked.
    Point const top{ 0.0f, 0.0f, 0.0f };
    Point const below{ 10.0f, 0.0f, -20.0f };
    Route const stair{ top, { -30.0f, 0.0f, -4.0f }, { -60.0f, 20.0f, -10.0f }, { -20.0f, 40.0f, -16.0f }, { 8.0f, 1.0f, -20.0f } };
    CHECK(!Away(stair, below, below, top));
}

// A detour that ends where the healer reaches the tank is walked; the same end a floor under him is not.
static void TestEndsInReach()
{
    Route inReach = kGallery;
    inReach.back() = { 917.0f, -405.0f, -48.0f };      // 15 yd from the tank, on his floor
    CHECK(!Away(inReach, kTank, kTank, kMage));
    Route under = kGallery;
    under.back() = { 917.0f, -405.0f, -60.0f };        // 19 yd from him, 12 yd under
    CHECK(Away(under, kTank, kTank, kMage));
    // A goal far from the lead (the lead's own last route end) is no walk to him.
    CHECK(!Away(kGallery, { 902.0f, -300.0f, -48.0f }, kTank, kMage));
}

static void TestRefusalMemory()
{
    ai::LeadRouteRefusal r;
    CHECK(!ai::LeadRouteRefusedAgain(r, 230, kTank, kMage, 1000));
    CHECK(!ai::LeadRouteHoldApplies(r, false, 230, 1000));     // never refused: nothing holds after a fight
    CHECK(ai::LeadRouteHoldApplies(r, true, 230, 1000));
    ai::LeadRouteRefuse(r, 230, kTank, kMage, true, 1000);
    // Not searched again for 2 s while neither has moved.
    CHECK(ai::LeadRouteRefusedAgain(r, 230, kTank, kMage, 2999));
    CHECK(!ai::LeadRouteRefusedAgain(r, 230, kTank, kMage, 3000));
    CHECK(!ai::LeadRouteRefusedAgain(r, 230, { 896.0f, -405.0f, -48.0f }, kMage, 1500));    // the lead moved 6 yd
    CHECK(!ai::LeadRouteRefusedAgain(r, 230, kTank, { 934.0f, -254.0f, -49.0f }, 1500));    // the member did
    CHECK(!ai::LeadRouteRefusedAgain(r, 229, kTank, kMage, 1500));
    // The fight ends: still held for 30 s from the last fight seen, a later judgement does not extend it.
    CHECK(ai::LeadRouteHoldApplies(r, false, 230, 30999));
    ai::LeadRouteRefuse(r, 230, kTank, kMage, false, 20000);
    CHECK(ai::LeadRouteHoldApplies(r, false, 230, 30999));
    CHECK(!ai::LeadRouteHoldApplies(r, false, 230, 31000));
    CHECK(!ai::LeadRouteHoldApplies(r, false, 229, 2000));
}

// Razorfen Kraul 27 December sample (step 175, 22:38:55): tank (2098.75, 1789.89, 74.69), the four members close by and
// their way to him round the loop hundreds of yards long. A near tank with a long way waits; a short way, a fight, the
// tank, a dead or far tank and a player-led group never do. A spiral stair that is the right way walks after 20 s.
static void TestLeadWayWait()
{
    Point const tank{ 2098.75f, 1789.89f, 74.69f };
    Point const members[4] = { { 2093.81f, 1769.92f, 78.87f }, { 2093.02f, 1784.95f, 75.27f },
        { 2096.92f, 1785.81f, 75.31f }, { 2098.03f, 1733.86f, 78.36f } };
    for (Point const& member : members)
    {
        float const straight = ai::LeadRouteYd(member, tank);
        CHECK(straight < ai::kLeadWayNearYd);
        CHECK(ai::LeadWayWaitWanted(true, false, false, true, straight, 300.0f));
        CHECK(!ai::LeadWayWaitWanted(true, false, false, true, straight, 60.0f));
    }
    CHECK(!ai::LeadWayWaitWanted(true, true, false, true, 27.0f, 300.0f));   // a fight begins
    CHECK(!ai::LeadWayWaitWanted(true, false, true, true, 27.0f, 300.0f));    // never the tank
    CHECK(!ai::LeadWayWaitWanted(false, false, false, true, 27.0f, 300.0f));  // player-led: unchanged
    CHECK(!ai::LeadWayWaitWanted(true, false, false, false, 27.0f, 300.0f));  // tank dead
    CHECK(!ai::LeadWayWaitWanted(true, false, false, true, 100.0f, 500.0f));  // straight not under 100 yd
    CHECK(!ai::LeadWayWaitWanted(true, false, false, true, 50.0f, 150.0f));   // not over 3x the straight line
    CHECK(!ai::LeadWayWaitWanted(true, false, false, true, 50.0f, 120.0f));   // not over 120 yd
    CHECK(ai::LeadWayWaitWanted(true, false, false, true, 50.0f, 151.0f));
    // A spiral stair: the only way is right, 160 yd round for 22 yd straight: stands, retries every 2 s, walks at 20 s.
    Point const top{ 0.0f, 0.0f, 0.0f };
    Point const below{ 10.0f, 0.0f, -20.0f };
    float const stairStraight = ai::LeadRouteYd(top, below);
    CHECK(ai::LeadWayWaitWanted(true, false, false, true, stairStraight, 160.0f));
    ai::LeadWayRefusal r;
    ai::LeadWayRefuse(r, 47, below, top, 0);
    CHECK(ai::LeadWayBefore(r, 47, below, top, stairStraight, 1999) == ai::LeadWayStep::Stand);
    CHECK(ai::LeadWayBefore(r, 47, below, top, stairStraight, 2000) == ai::LeadWayStep::Read);
    ai::LeadWayRefuse(r, 47, below, top, 2000);
    CHECK(ai::LeadWayBefore(r, 47, below, top, stairStraight, 19999) == ai::LeadWayStep::Read);
    CHECK(ai::LeadWayBefore(r, 47, below, top, stairStraight, 20000) == ai::LeadWayStep::Walk);
    ai::LeadWayGiveUp(r, 47, below);
    CHECK(ai::LeadWayBefore(r, 47, below, top, stairStraight, 20001) == ai::LeadWayStep::Walk);
    CHECK(ai::LeadWayBefore(r, 47, { 10.0f, 6.0f, -20.0f }, top, stairStraight, 20001) == ai::LeadWayStep::Read);
}

int main()
{
    TestLeadWayWait();
    TestEndsInReach();
    TestRefusalMemory();
    TestGallery();
    TestComesCloser();
    TestSpiralStair();
    std::printf("%s checks=%d failures=%d\n", g_fail ? "RESULT: FAIL" : "RESULT: PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
