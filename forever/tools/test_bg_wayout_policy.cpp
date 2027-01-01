// Standalone test of the shared objective layer's wayout policy (ai/playerbot/policy/bg/BgWayOutPolicy.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. -Iforever/src forever/tools/test_bg_wayout_policy.cpp -o /tmp/test_bg_wayout_policy
// Cases: eligibility, ring order, candidate preference (order route over nearer), 10 s and pause timing, three tries then stop,
// crowd control not counting, good route and new spot reset, own-step chain cap.
#include "ai/playerbot/policy/bg/BgWayOutPolicy.h"

#include <cmath>
#include <cstdio>

namespace bg = TortoiseBots::bg;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main()
{
    // ---- eligibility ----
    {
        bg::BgWayOutPreconditions ok;
        ok.inWsg = ok.freeBot = ok.alive = true;
        CHECK(bg::BgWayOutEligible(ok));
        for (int bit = 0; bit < 12; ++bit)
        {
            bg::BgWayOutPreconditions f = ok;
            switch (bit)
            {
                case 0: f.inWsg = false; break;
                case 1: f.freeBot = false; break;
                case 2: f.alive = false; break;
                case 3: f.crowdControlled = true; break;
                case 4: f.inCombat = true; break;
                case 5: f.casting = true; break;
                case 6: f.onTransport = true; break;
                case 7: f.holdOrder = true; break;
                case 8: f.atPoint = true; break;
                case 9: f.carrierAtScoringSpot = true; break;
                case 10: f.carrierHeld = true; break;
                case 11: f.moving = true; break;
            }
            CHECK(!bg::BgWayOutEligible(f));
        }
    }

    // ---- ring: eight points on the small ring, ordered nearest to order ----
    {
        bg::BgWayOutPoint const from = {0, 0, 300};
        bg::BgWayOutPoint const order = {100, 0, 300};
        auto const ring = bg::BgWayOutRing(from, order);
        CHECK(ring.size() == bg::kBgWayOutDirections);
        for (std::size_t i = 0; i < ring.size(); ++i)
        {
            float const d = bg::BgWayOutDistance2d(from, ring[i].point);
            CHECK(d >= bg::kBgWayOutMinYd && d <= bg::kBgWayOutMaxYd);
            if (i > 0)
                CHECK(ring[i - 1].orderDistance <= ring[i].orderDistance);
        }
    }

    // ---- candidate pick: complete order route first, then nearest ----
    {
        std::array<bg::BgWayOutCandidate, bg::kBgWayOutDirections> c{};
        for (std::size_t i = 0; i < c.size(); ++i)
        {
            c[i].ring.orderDistance = float(i) + 1.0f;
            c[i].ring.point = { float(i), 0, 0 };
        }
        c[0].groundOk = c[0].lineOk = c[0].reachable = true; // nearest, no order route
        c[1].groundOk = c[1].lineOk = c[1].reachable = true;
        c[1].orderRoute = true;                              // farther, complete order route
        CHECK(bg::BgWayOutPick(c) == 1);
        c[1].orderRoute = false;
        CHECK(bg::BgWayOutPick(c) == 0);                     // no order route: nearest
        c[1].groundOk = c[1].lineOk = c[1].reachable = true;
        c[1].orderRoute = true;
        c[0].lineOk = false;
        CHECK(bg::BgWayOutPick(c) == 1);
        std::array<bg::BgWayOutCandidate, bg::kBgWayOutDirections> none{};
        CHECK(bg::BgWayOutPick(none) == -1);
    }

    // ---- timing: 10 s, pause, three tries, then stop ----
    {
        bg::BgWayOutMemory m;
        bg::BgWayOutPoint const pos = {0, 0, 300};
        bg::BgWayOutPoint const order = {100, 0, 300};
        uint32_t now = 1000;
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
        now += bg::kBgWayOutAfterMs - 1;
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
        now += 1;
        CHECK(bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
        for (int i = 0; i < bg::kBgWayOutMaxTries; ++i)
        {
            CHECK(bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
            bg::BgWayOutRecordTry(m, now);
            now += bg::kBgWayOutPauseMs - 1;
            CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
            now += 1;
        }
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, false, now)); // three tries: waits
        now += bg::kBgWayOutAfterMs;
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
    }

    // ---- crowd control does not count, good route and a new spot reset ----
    {
        bg::BgWayOutMemory m;
        bg::BgWayOutPoint const pos = {0, 0, 300};
        bg::BgWayOutPoint const order = {100, 0, 300};
        uint32_t now = 1000;
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
        now += 9000;
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, true, now)); // stunned: pauses
        now += 5000;
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, true, now)); // still stunned
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, false, now)); // control ended: clock restarts
        now += bg::kBgWayOutAfterMs - 1;
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
        now += 1;
        CHECK(bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
        bg::BgWayOutRecordTry(m, now);
        now += bg::kBgWayOutAfterMs;
        CHECK(bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
        CHECK(!bg::BgWayOutObserve(m, pos, order, false, true, false, false, now)); // good route resets
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
        now += bg::kBgWayOutAfterMs;
        CHECK(bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
        bg::BgWayOutRecordTry(m, now);
        CHECK(!bg::BgWayOutObserve(m, {0, 0, 300}, order, true, false, false, false, now));
        // A new order point is a new spot.
        bg::BgWayOutPoint const other = {300, 0, 300};
        CHECK(!bg::BgWayOutObserve(m, pos, other, true, false, false, false, now));
        now += bg::kBgWayOutAfterMs;
        CHECK(bg::BgWayOutObserve(m, pos, other, true, false, false, false, now));
    }

    // ---- own step chain: per-spot tries reset on the new spot, chain still caps at three ----
    {
        bg::BgWayOutMemory m;
        bg::BgWayOutPoint pos = {0, 0, 300};
        bg::BgWayOutPoint const order = {100, 0, 300};
        uint32_t now = 1000;
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
        for (int i = 0; i < bg::kBgWayOutMaxTries; ++i)
        {
            now += bg::kBgWayOutAfterMs;
            CHECK(bg::BgWayOutObserve(m, pos, order, true, false, true, false, now));
            bg::BgWayOutRecordTry(m, now);
            pos.x += 12; // our own step moves to a new spot
            now += 1000;
            CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, true, false, now));
        }
        now += bg::kBgWayOutAfterMs;
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, true, false, now)); // chain cap: stop
        // A movement outside our steps is a new spot and clears the chain.
        pos.x += 12;
        now += 1000;
        CHECK(!bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
        now += bg::kBgWayOutAfterMs;
        CHECK(bg::BgWayOutObserve(m, pos, order, true, false, false, false, now));
    }

    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
