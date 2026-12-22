// Standalone check of the full-wipe ghost rescue order (forever/src/host/run/TbRunGhostRescuePure.h, review r1 H2/H5):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_ghost_rescue_order.cpp -o /tmp/test_ghost_rescue_order && /tmp/test_ghost_rescue_order
#include "forever/src/host/run/TbRunGhostRescuePure.h"

#include <cstdio>

namespace gr = TortoiseBots::run::ghostrescue;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static gr::TargetFacts PartyGhost()
{
    gr::TargetFacts t;
    t.resolved = true;
    t.inWorld = true;
    t.owned = true;
    t.ghost = true;
    t.inRunInstance = true;
    return t;
}

int main()
{
    // A party ghost is teleported first, never resurrected on the request.
    {
        gr::TargetFacts t = PartyGhost();
        t.atEntrance = false;
        CHECK(gr::DecideRequest(t, true) == gr::Request::Teleport);
        CHECK(gr::DecideArrival(t) == gr::Arrival::Wait); // not arrived yet: no resurrect
    }
    // Departed / not-owned / alive / not-released ghosts are dropped and never teleported.
    {
        gr::TargetFacts t = PartyGhost();
        t.owned = false;
        CHECK(gr::DecideRequest(t, true) == gr::Request::Drop);
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
        t = PartyGhost();
        t.ghost = false;
        CHECK(gr::DecideRequest(t, true) == gr::Request::Drop);
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
        t = PartyGhost();
        t.alive = true;
        CHECK(gr::DecideRequest(t, true) == gr::Request::Drop);
        CHECK(gr::DecideArrival(t) == gr::Arrival::Drop);
    }
    // Far body (a dead body, lying or released): owned dead body is teleported; ghost flag not required.
    {
        gr::TargetFacts t = PartyGhost();
        t.ghost = false;
        t.atEntrance = true;
        t.entranceClear = true;
        CHECK(gr::DecideRequest(t, false) == gr::Request::Teleport);
    }
    // Arrival in the wrong instance is not arrival: no resurrect.
    {
        gr::TargetFacts t = PartyGhost();
        t.inRunInstance = false;
        t.atEntrance = true;
        t.entranceClear = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Wait);
    }
    // Away from the entrance, still teleporting, or an unread/held entrance: wait, no resurrect.
    {
        gr::TargetFacts t = PartyGhost();
        t.atEntrance = false;
        t.entranceClear = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Wait);
        t.atEntrance = true;
        t.entranceClear = false;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Wait);
        t.entranceClear = true;
        t.teleporting = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Wait);
    }
    // Arrived in the intended instance at the entrance and clear: resurrect now, and report success only when alive.
    {
        gr::TargetFacts t = PartyGhost();
        t.atEntrance = true;
        t.entranceClear = true;
        CHECK(gr::DecideArrival(t) == gr::Arrival::Resurrect);
        CHECK(gr::ReportSuccess(true));
        CHECK(!gr::ReportSuccess(false));
        CHECK(gr::AtEntrance(101.0f, 0.0f, 0.0f, 100.0f, 0.0f, 0.0f));
        CHECK(!gr::AtEntrance(104.0f, 0.0f, 0.0f, 100.0f, 0.0f, 0.0f));
        CHECK(!gr::AtEntrance(std::nanf(""), 0.0f, 0.0f, 100.0f, 0.0f, 0.0f));
    }

    if (g_fail)
    {
        std::printf("test_ghost_rescue_order: RESULT: FAIL (%d of %d checks)\n", g_fail, g_checks);
        return 1;
    }
    std::printf("test_ghost_rescue_order: RESULT: PASS (%d checks)\n", g_checks);
    return 0;
}
