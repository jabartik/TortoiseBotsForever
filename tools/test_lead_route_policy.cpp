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

int main()
{
    TestEndsInReach();
    TestRefusalMemory();
    TestGallery();
    TestComesCloser();
    TestSpiralStair();
    std::printf("%s checks=%d failures=%d\n", g_fail ? "RESULT: FAIL" : "RESULT: PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
