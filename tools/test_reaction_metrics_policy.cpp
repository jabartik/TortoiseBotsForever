// Standalone check for ai/playerbot/ReactionMetricsPolicy.h:
//   g++ -std=c++20 -O1 -Wall -Wextra -I. tools/test_reaction_metrics_policy.cpp -o /tmp/test_reaction && /tmp/test_reaction
#include "ai/playerbot/ReactionMetricsPolicy.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace rx = ai::reaction;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main()
{
    // EffectiveBusyMs: off-GCD is 0, instant scales with cast speed clamped 1000..1500, long cast wins over GCD.
    CHECK(rx::EffectiveBusyMs(0, 1500, 1.0f, 0) == 0);
    CHECK(rx::EffectiveBusyMs(133, 0, 1.0f, 0) == 0);
    CHECK(rx::EffectiveBusyMs(133, 1500, 1.0f, 0) == 1500);
    CHECK(rx::EffectiveBusyMs(133, 1000, 1.0f, 0) == 1000);
    CHECK(rx::EffectiveBusyMs(133, 1500, 0.5f, 0) == 1000); // clamped at 1000 ms floor
    CHECK(rx::EffectiveBusyMs(133, 1500, 1.5f, 0) == 1500); // clamped at 1500 ms cap
    CHECK(rx::EffectiveBusyMs(133, 1500, 1.0f, 2500) == 2500); // 2.5s cast bar outlasts 1.5s GCD
    CHECK(rx::EffectiveBusyMs(133, 1500, 1.0f, 3000) == 3000); // 3.0s channel

    // Normal GCD-to-GCD reaction tracking + buckets.
    {
        rx::ReactionAggregator agg;
        rx::BotGcdState state;

        // First combat instant cast arms readyAtMs = 1000 + 1500 = 2500.
        state.OnCastAccepted(1000, true, 1500, rx::Role::Dps, agg);
        state.OnTurnEnd(1000, true, true, false, rx::Role::Dps, agg);
        CHECK(state.Armed() && state.ReadyAtMs() == 2500);

        // AI ticks while still on GCD at 2000: does not cast, does not disarm.
        state.OnTurnEnd(2000, true, true, false, rx::Role::Dps, agg);
        CHECK(state.Armed());

        // Off-GCD cast at 2200 does not consume GCD or record a gap.
        state.OnCastAccepted(2200, true, 0, rx::Role::Dps, agg);
        CHECK(state.Armed() && state.ReadyAtMs() == 2500);

        // Next on-GCD cast at 2540 -> 40ms gap (<=50 bucket), 2.5s cast -> readyAtMs = 5040.
        state.OnCastAccepted(2540, true, 2500, rx::Role::Dps, agg);
        state.OnTurnEnd(2540, true, true, true, rx::Role::Dps, agg);
        CHECK(state.ReadyAtMs() == 5040);

        // Next cast at 5160 -> 120ms gap (<=150 bucket).
        state.OnCastAccepted(5160, true, 1500, rx::Role::Dps, agg);
        state.OnTurnEnd(5160, true, true, false, rx::Role::Dps, agg);

        auto snap = agg.TakeSnapshot();
        auto const& dps = snap[std::size_t(rx::Role::Dps)];
        CHECK(dps.n == 2);
        CHECK(dps.sumMs == 160);
        CHECK(dps.maxMs == 120);
        CHECK(dps.b50 == 1 && dps.b100 == 0 && dps.b150 == 1);
        CHECK(dps.b250 == 0 && dps.b500 == 0 && dps.gt500 == 0);
        CHECK(dps.excludedNoCast == 0 && dps.excludedOoc == 0 && dps.excludedLong == 0);

        // TakeSnapshot resets the aggregator.
        auto emptySnap = agg.TakeSnapshot();
        CHECK(emptySnap[std::size_t(rx::Role::Dps)].n == 0);
    }

    // Exclusions: out of combat, nothing castable on AI turn, stale long gap, pushback, interrupt.
    {
        rx::ReactionAggregator agg;
        rx::BotGcdState state;

        // Nothing castable on turn after GCD ended -> excludedNoCast, disarms so next cast does not count stale delay.
        state.OnCastAccepted(1000, true, 1500, rx::Role::Tank, agg);
        state.OnTurnEnd(1000, true, true, false, rx::Role::Tank, agg);
        state.OnTurnEnd(2600, true, true, false, rx::Role::Tank, agg);
        CHECK(!state.Armed());
        state.OnCastAccepted(9000, true, 1500, rx::Role::Tank, agg);
        state.OnTurnEnd(9000, true, true, false, rx::Role::Tank, agg);

        // Leaving combat -> excludedOoc.
        state.OnTurnEnd(9500, false, true, false, rx::Role::Tank, agg);
        CHECK(!state.Armed());

        // Long gap without intermediate turn -> excludedLong.
        state.OnCastAccepted(10000, true, 1500, rx::Role::Tank, agg);
        state.OnTurnEnd(10000, true, true, false, rx::Role::Tank, agg);
        state.OnCastAccepted(18000, true, 1500, rx::Role::Tank, agg);

        // Pushback shifts readyAtMs; interrupt resets.
        state.OnCastDelayed(250);
        CHECK(state.ReadyAtMs() == 19750);
        state.Reset();
        CHECK(!state.Armed());

        auto snap = agg.TakeSnapshot();
        auto const& tank = snap[std::size_t(rx::Role::Tank)];
        CHECK(tank.n == 0);
        CHECK(tank.excludedNoCast == 1);
        CHECK(tank.excludedOoc == 1);
        CHECK(tank.excludedLong == 1);
    }

    // 32-bit timestamp wrap-around and all bucket boundaries.
    {
        rx::ReactionAggregator agg;
        rx::BotGcdState state;
        state.OnCastAccepted(0xFFFFFC00u, true, 1000u, rx::Role::Healer, agg); // readyAtMs = 0xFFFFFFE8
        state.OnTurnEnd(0xFFFFFC00u, true, true, false, rx::Role::Healer, agg);
        state.OnCastAccepted(0x0000001Au, true, 1500u, rx::Role::Healer, agg); // diff = 50ms
        CHECK(agg.TakeSnapshot()[std::size_t(rx::Role::Healer)].b50 == 1);

        // Direct bucket boundary checks: 50, 100, 150, 250, 500, 501.
        for (std::uint32_t g : { 50u, 100u, 150u, 250u, 500u, 501u })
            agg.RecordSample(rx::Role::Healer, g);
        auto snap = agg.TakeSnapshot();
        auto const& h = snap[std::size_t(rx::Role::Healer)];
        CHECK(h.n == 6 && h.maxMs == 501);
        CHECK(h.b50 == 1 && h.b100 == 1 && h.b150 == 1 && h.b250 == 1 && h.b500 == 1 && h.gt500 == 1);

        std::vector<std::string> const lines = rx::FormatWindowLines(snap);
        CHECK(lines.size() == 1);
        CHECK(lines[0].rfind("[REACTION] gcd role=healer n=6 ", 0) == 0);
        CHECK(lines[0].find(" max=501 b50=1 b100=1 b150=1 b250=1 b500=1 gt500=1 ") != std::string::npos);
    }

    // Interrupt latency: the same cast picked twice keeps its first time; the kick that ends it is the sample.
    {
        rx::ReactionAggregator agg;
        rx::BotKickState<int> kick;
        kick.OnPick(1300, 7, 100, 1000, rx::Role::Dps, agg);
        kick.OnPick(1500, 7, 100, 1400, rx::Role::Dps, agg); // start jitter or pushback: still the same cast id
        CHECK(kick.Pending() == 1);
        kick.OnKick(1700, 7, 100, true, rx::Role::Dps, agg);
        CHECK(kick.Pending() == 0);
        auto const snap = agg.TakeKickSnapshot();
        rx::KickCounts const& c = snap[std::size_t(rx::Role::Dps)];
        CHECK(c.landed.n == 1 && c.landed.sumMs == 400 && c.landed.b500 == 1);
        CHECK(c.missed == 0 && c.seenN == 1 && c.seenSumMs == 300);
        CHECK(rx::FormatKickLine(rx::Role::Dps, c) == "[REACTION] interrupt role=dps n=1 mean=400.0 max=400 b50=0 b100=0 "
            "b150=0 b250=0 b500=1 gt500=0 missed=0 seen=300.0");
    }

    // A cast that ends without this bot's kick is a miss, never a long sample; the next cast starts afresh.
    {
        rx::ReactionAggregator agg;
        rx::BotKickState<int> kick;
        kick.OnPick(1100, 7, 100, 1000, rx::Role::Tank, agg);
        kick.OnTurnEnd(true, true, rx::Role::Tank, agg, [](int, int& cast) { cast = 100; return true; });
        CHECK(kick.Pending() == 1); // still on the bar
        kick.OnTurnEnd(true, true, rx::Role::Tank, agg, [](int, int& cast) { cast = 101; return true; });
        CHECK(kick.Pending() == 0);
        kick.OnPick(9100, 7, 101, 9000, rx::Role::Tank, agg);
        kick.OnTurnEnd(true, true, rx::Role::Tank, agg, [](int, int&) { return false; });
        kick.OnKick(12001, 7, 101, true, rx::Role::Tank, agg); // nothing pending: nothing counted
        auto const snap = agg.TakeKickSnapshot();
        rx::KickCounts const& c = snap[std::size_t(rx::Role::Tank)];
        CHECK(c.landed.n == 0 && c.missed == 2);
        CHECK(rx::FormatKickWindowLines(snap).size() == 1);
        CHECK(rx::FormatKickWindowLines(agg.TakeKickSnapshot()).empty());
    }

    // An unconfirmed kick is neither; death or leaving combat drops what is pending; the clock may wrap.
    {
        rx::ReactionAggregator agg;
        rx::BotKickState<int> kick;
        auto const gone = [](int, int&) { return false; };
        kick.OnPick(1000, 7, 100, 900, rx::Role::Healer, agg);
        kick.OnKick(1100, 7, 100, false, rx::Role::Healer, agg);
        kick.OnTurnEnd(true, true, rx::Role::Healer, agg, gone);
        kick.OnPick(3000, 8, 200, 2900, rx::Role::Healer, agg);
        kick.OnTurnEnd(false, true, rx::Role::Healer, agg, gone);
        kick.OnPick(4000, 8, 201, 3900, rx::Role::Healer, agg);
        kick.OnTurnEnd(true, false, rx::Role::Healer, agg, gone);
        CHECK(kick.Pending() == 0);
        kick.OnPick(0xFFFFFF00u, 9, 300, 0xFFFFFE00u, rx::Role::Healer, agg);
        kick.OnKick(100, 9, 300, true, rx::Role::Healer, agg);
        auto const snap = agg.TakeKickSnapshot();
        rx::KickCounts const& c = snap[std::size_t(rx::Role::Healer)];
        CHECK(c.missed == 0 && c.landed.n == 1 && c.landed.sumMs == 356);
        CHECK(c.seenN == 4 && c.seenSumMs == 100 + 100 + 100 + 256);
    }

    std::printf("%s: %d checks, %d failed\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
