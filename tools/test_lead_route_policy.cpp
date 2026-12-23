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

static void TestGallery()
{
    CHECK(ai::LeadRouteLeadsAway(kGallery, kTank, kTank, kMage));
    // The same way round that does reach him is a long but good way: walked.
    Route finished = kGallery;
    finished.push_back(kTank);
    CHECK(!ai::LeadRouteLeadsAway(finished, kTank, kTank, kMage));
}

static void TestComesCloser()
{
    // A route that stops short but only ever comes closer is walked (the next search goes on from there).
    Route const closer{ kMage, { 925.0f, -290.0f, -49.0f }, { 912.0f, -340.0f, -48.0f } };
    CHECK(!ai::LeadRouteLeadsAway(closer, kTank, kTank, kMage));
    CHECK(!ai::LeadRouteLeadsAway(Route{}, kTank, kTank, kMage));
}

static void TestSpiralStair()
{
    // The lead 10 yd off and 20 yd down; the only way first goes 60 yd away round the stair and ends at him: walked.
    Point const top{ 0.0f, 0.0f, 0.0f };
    Point const below{ 10.0f, 0.0f, -20.0f };
    Route const stair{ top, { -30.0f, 0.0f, -4.0f }, { -60.0f, 20.0f, -10.0f }, { -20.0f, 40.0f, -16.0f }, { 8.0f, 1.0f, -20.0f } };
    CHECK(!ai::LeadRouteLeadsAway(stair, below, below, top));
}

int main()
{
    TestGallery();
    TestComesCloser();
    TestSpiralStair();
    std::printf("%s checks=%d failures=%d\n", g_fail ? "RESULT: FAIL" : "RESULT: PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
