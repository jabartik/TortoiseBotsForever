// Standalone check of #836 (forever/src/host/run/TbRunStartPure.h): `.tb run start` must refuse a lead bot far from the step it starts
// at, naming the distance, instead of starting a run whose first order cannot reach that far.
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_run_start_check.cpp -o /tmp/test_run_start_check && /tmp/test_run_start_check
#include "forever/src/host/run/TbRunStartPure.h"

#include <cstdio>
#include <string>

namespace sc = TortoiseBots::run::startcheck;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

// The Armory slip: the party stood at the generic Scarlet Monastery entrance while step 0 of scarlet_armory lies in the Armory wing.
static sc::PointObs ArmorySlip()
{
    sc::PointObs o;
    o.havePoint = true;
    o.leadX = 855.7f;
    o.leadY = 1321.5f;
    o.leadZ = 18.0f;
    o.x = 1627.0f;
    o.y = -331.0f;
    o.z = 18.0f;
    o.maxYd = 150.0f;
    return o;
}

static void TestFarStartIsRefused()
{
    sc::Verdict const v = sc::CheckStartDistance(ArmorySlip(), "Lkwar", "scarlet_armory", 0);
    CHECK(v.refuse);
    CHECK(v.yd > 1820.0f && v.yd < 1830.0f);
    // The acceptance: the refusal names the distance.
    CHECK(v.detail.find(" yd from step 0 of scarlet_armory") != std::string::npos);
    CHECK(v.detail.find("1800.") == std::string::npos && v.detail.find(sc::Yd(v.yd)) != std::string::npos);
}

static void TestNearStartPasses()
{
    sc::PointObs o = ArmorySlip();
    o.leadX = o.x + 5.0f;
    o.leadY = o.y - 5.0f;
    sc::Verdict const v = sc::CheckStartDistance(o, "Lkwar", "scarlet_armory", 0);
    CHECK(!v.refuse);
    CHECK(v.detail.empty());
    CHECK(v.yd > 7.0f && v.yd < 7.2f);      // 5 yd across, 5 yd along, no height
}

static void TestTheLimitIsTheRunMoveReach()
{
    // At the limit the run may still order the move; just past it the first order would be `too-far`.
    sc::PointObs o = ArmorySlip();
    o.x = o.leadX;
    o.y = o.leadY - 149.9f;
    CHECK(!sc::CheckStartDistance(o, "Lkwar", "scarlet_armory", 0).refuse);
    o.y = o.leadY - 150.1f;
    sc::Verdict const v = sc::CheckStartDistance(o, "Lkwar", "scarlet_armory", 0);
    CHECK(v.refuse);
    CHECK(v.detail.find("150.1 yd from step 0") != std::string::npos);
}

static void TestPlacedStartNamesItsStep()
{
    sc::PointObs o = ArmorySlip();
    sc::Verdict const v = sc::CheckStartDistance(o, "Skwar", "razorfen_kraul", 148);
    CHECK(v.refuse);
    CHECK(v.detail.find(" yd from step 148 of razorfen_kraul") != std::string::npos);
}

static void TestAnotherMapIsSaidNotMeasured()
{
    sc::PointObs o = ArmorySlip();
    o.otherMap = true;
    sc::Verdict const v = sc::CheckStartDistance(o, "Lkwar", "scarlet_armory", 0);
    CHECK(v.refuse);
    CHECK(v.detail.find("Lkwar is not inside the dungeon of scarlet_armory") == 0);
    CHECK(v.detail.find(" yd ") == std::string::npos);
}

static void TestNoPointAndNoLimitPass()
{
    sc::PointObs o = ArmorySlip();
    o.havePoint = false;
    sc::Verdict const none = sc::CheckStartDistance(o, "Lkwar", "scarlet_armory", 0);
    CHECK(!none.refuse);
    CHECK(none.detail.empty());
    o = ArmorySlip();
    o.maxYd = 0.0f;                          // the limit was not read: never refuse
    CHECK(!sc::CheckStartDistance(o, "Lkwar", "scarlet_armory", 0).refuse);
}

int main()
{
    TestFarStartIsRefused();
    TestNearStartPasses();
    TestTheLimitIsTheRunMoveReach();
    TestPlacedStartNamesItsStep();
    TestAnotherMapIsSaidNotMeasured();
    TestNoPointAndNoLimitPass();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
