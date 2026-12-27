// Standalone check for ai/playerbot/ReactionMetricsPolicy.h:
//   g++ -std=c++20 -O1 -Wall -Wextra -I. tools/test_reaction_metrics_policy.cpp -o /tmp/test_reaction && /tmp/test_reaction
#include "ai/playerbot/ReactionMetricsPolicy.h"

#include <cstdint>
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

    // #1281 hazard exit, with the Scholomance stays of 2026-12-24 (ghoul cloud 17742), one look every 250 ms.
    // 14 s inside of which 9 s standing; 4 s, ordered out; 2 s, walked out by himself.
    {
        rx::ReactionAggregator agg;
        using Aura = rx::HazardAura<int>;
        std::vector<Aura> const cloud{ Aura{ 17742, 17742, 1, 100.0f, 100.0f } };
        std::vector<Aura> const none;
        auto const alive = [](int) { return true; };
        auto const gone = [](int) { return false; };

        // Stands 9 s at 1 yd from the centre, then walks away for 5 s; ordered at 5 s.
        rx::BotHazardState<int> mag;
        std::vector<rx::HazardStay> out;
        float x = 101.0f;
        for (std::uint32_t t = 0; t < 14000; t += 250)
        {
            if (t == 5000)
                mag.OnOrder(1000 + t, 100.0f, 100.0f);
            if (t > 9000)
                x += 0.75f;
            for (auto& s : mag.OnLook(1000 + t, true, false, x, 100.0f, cloud, alive))
                out.push_back(s);
            mag.OnDamage(17742, t % 2000 == 1000 ? 100 : 0);
        }
        CHECK(out.empty() && mag.AnyOpen());
        mag.OnDamage(999, 5000); // another spell's damage is not this stay's
        x += 0.75f;
        for (auto& s : mag.OnLook(15000, true, false, x, 100.0f, none, alive))
            out.push_back(s);
        CHECK(out.size() == 1 && !mag.AnyOpen());
        if (out.size() == 1)
        {
            CHECK(out[0].spellId == 17742 && out[0].insideMs == 14000 && out[0].reactionMs == 5000);
            CHECK(out[0].stillMs == 9000 && out[0].damage == 700 && out[0].ordered);
            CHECK(out[0].end == rx::StayEnd::Out && !out[0].tankStayed);
            CHECK(rx::FormatHazardStayLine("Vztmag", rx::Role::Dps, out[0]) ==
                "[REACTION] hazard stay bot=Vztmag role=dps spell=17742 reaction=5000 inside=14000 still=9000 damage=700 ordered=1 end=out");
            agg.RecordHazardStay(1, "Vztmag", rx::Role::Dps, out[0]);
        }

        // Ordered 500 ms before the aura landed (the step-out starts on the circle): reaction 0, out after 4 s.
        rx::BotHazardState<int> war;
        war.OnOrder(19500, 100.0f, 100.0f);
        float wx = 101.0f;
        out.clear();
        for (std::uint32_t t = 0; t < 4000; t += 250, wx += 0.6f)
            for (auto& s : war.OnLook(20000 + t, true, false, wx, 100.0f, cloud, alive))
                out.push_back(s);
        for (auto& s : war.OnLook(24000, true, false, wx, 100.0f, none, alive))
            out.push_back(s);
        CHECK(out.size() == 1 && out[0].reactionMs == 0 && out[0].insideMs == 4000 && out[0].ordered);
        if (out.size() == 1)
            agg.RecordHazardStay(2, "Vztwar", rx::Role::Tank, out[0]);

        // Nobody orders him: he starts out after 1 s (farther from the centre by more than a yard) and is out at 2 s.
        rx::BotHazardState<int> rog;
        float rx_ = 102.0f;
        out.clear();
        for (std::uint32_t t = 0; t < 2000; t += 250)
        {
            if (t >= 1000)
                rx_ += 1.5f;
            for (auto& s : rog.OnLook(30000 + t, true, false, rx_, 100.0f, cloud, alive))
                out.push_back(s);
        }
        for (auto& s : rog.OnLook(32000, true, false, rx_ + 1.5f, 100.0f, none, alive))
            out.push_back(s);
        CHECK(out.size() == 1 && out[0].reactionMs == 1000 && out[0].insideMs == 2000 && !out[0].ordered);
        if (out.size() == 1)
            agg.RecordHazardStay(3, "Vztrog", rx::Role::Dps, out[0]);

        // The cloud ends under him: not a good exit, no reaction. He dies in the next one.
        rx::BotHazardState<int> pri;
        out.clear();
        pri.OnLook(40000, true, false, 101.0f, 100.0f, cloud, alive);
        for (auto& s : pri.OnLook(43000, true, false, 101.0f, 100.0f, none, gone))
            out.push_back(s);
        CHECK(out.size() == 1 && out[0].end == rx::StayEnd::EffectEnded && out[0].reactionMs == rx::kHazardNoTime);
        if (out.size() == 1)
        {
            CHECK(rx::FormatHazardStayLine("Vztpri", rx::Role::Healer, out[0]) ==
                "[REACTION] hazard stay bot=Vztpri role=healer spell=17742 reaction=- inside=3000 still=3000 damage=0 ordered=0 end=effect-ended");
            agg.RecordHazardStay(4, "Vztpri", rx::Role::Healer, out[0]);
        }
        out.clear();
        pri.OnLook(50000, true, false, 101.0f, 100.0f, cloud, alive);
        for (auto& s : pri.OnLook(52500, false, false, 101.0f, 100.0f, cloud, alive))
            out.push_back(s);
        CHECK(out.size() == 1 && out[0].end == rx::StayEnd::Dead && out[0].insideMs == 2500 && !pri.AnyOpen());
        CHECK(pri.OnLook(52750, false, false, 101.0f, 100.0f, cloud, alive).empty());

        // A tank told to stay and never sent or moved out counts apart; one who is sent out does not.
        rx::BotHazardState<int> tank;
        out.clear();
        for (std::uint32_t t = 0; t < 20000; t += 250)
            tank.OnLook(60000 + t, true, true, 101.0f, 100.0f, cloud, alive);
        for (auto& s : tank.OnLook(80000, true, false, 101.0f, 100.0f, none, gone))
            out.push_back(s);
        CHECK(out.size() == 1 && out[0].tankStayed && out[0].insideMs == 20000);
        if (out.size() == 1)
        {
            CHECK(rx::FormatHazardStayLine("Vztwar", rx::Role::Tank, out[0]).find(" tank_stayed=1") != std::string::npos);
            agg.RecordHazardStay(2, "Vztwar", rx::Role::Tank, out[0]);
        }

        // Stay lines are handed out once; per role: count, median, worst. The stayed tank is in no statistic.
        CHECK(agg.TakeHazardLines().size() == 5 && agg.TakeHazardLines().empty());
        auto const snap = agg.TakeHazardSnapshot();
        rx::HazardCounts const& dps = snap[std::size_t(rx::Role::Dps)];
        CHECK(dps.stays == 2 && dps.InsideMedianMs() == 8000 && dps.InsideWorstMs() == 14000);
        CHECK(dps.reaction.n == 2 && dps.ReactionMedianMs() == 3000 && dps.reaction.maxMs == 5000 && dps.out == 2);
        rx::HazardCounts const& tankRole = snap[std::size_t(rx::Role::Tank)];
        CHECK(tankRole.stays == 1 && tankRole.tankStayed == 1 && tankRole.InsideWorstMs() == 4000);
        auto const lines = rx::FormatHazardWindowLines(snap);
        CHECK(lines.size() == 3);
        CHECK(lines.size() == 3 && lines[2] ==
            "[REACTION] hazard role=dps n=2 mean=3000.0 median=3000 max=5000 b50=0 b100=0 b150=0 b250=0 b500=0 gt500=2 stays=2 "
            "inside_median=8000 inside_worst=14000 damage=700 out=2 ended=0 dead=0 run_over=0 tank_stayed=0");
        CHECK(rx::FormatHazardWindowLines(agg.TakeHazardSnapshot()).empty());

        // Per fight and per bot: the same numbers under the bot's name.
        rx::HazardCounts fight;
        rx::HazardStay one;
        one.spellId = 17742;
        one.insideMs = 2000;
        one.reactionMs = 250;
        one.damage = 30;
        fight.Add(one);
        CHECK(rx::FormatHazardFightLine("Vztrog", rx::Role::Dps, fight) ==
            "[REACTION] hazard fight bot=Vztrog role=dps n=1 mean=250.0 median=250 max=250 b50=0 b100=0 b150=0 b250=1 b500=0 gt500=0 "
            "stays=1 inside_median=2000 inside_worst=2000 damage=30 out=1 ended=0 dead=0 run_over=0 tank_stayed=0");

        // The run's one line: the longest stay of its own bots, each asked once; a stayed tank never is the longest.
        CHECK(rx::FormatHazardRunLine(agg.TakeHazardLongest({ 2, 3, 77 })) == "longest in a harmful effect: tank 4.0");
        CHECK(rx::FormatHazardRunLine(agg.TakeHazardLongest({ 1, 2 })) == "longest in a harmful effect: dps 14.0");
        CHECK(rx::FormatHazardRunLine(agg.TakeHazardLongest({ 1, 2 })) == "longest in a harmful effect: none");

        // One look per 250 ms; two effects at once are two stays; a second cloud of the same spell is the same stay.
        rx::BotHazardState<int> two;
        CHECK(two.Due(0));
        two.OnLook(0, true, false, 101.0f, 100.0f, { Aura{ 1, 1, 11, 100.0f, 100.0f }, Aura{ 2, 22, 12, 100.0f, 100.0f } }, alive);
        CHECK(!two.Due(249) && two.Due(250));
        two.OnDamage(22, 40); // the effect ticks through its triggered spell
        two.OnLook(250, true, false, 101.0f, 100.0f, { Aura{ 1, 1, 13, 101.0f, 100.0f } }, alive);
        auto const rest = two.OnLook(500, true, false, 101.0f, 100.0f, {}, alive);
        CHECK(rest.size() == 1 && rest[0].spellId == 1 && rest[0].insideMs == 500);
    }

    // #1281 an order belongs to one stay. A second cloud within a second of it is not ordered and has no reaction of 0.
    {
        using Aura = rx::HazardAura<int>;
        auto const alive = [](int) { return true; };
        std::vector<Aura> const first{ Aura{ 17742, 17742, 1, 100.0f, 100.0f } };
        std::vector<Aura> const second{ Aura{ 17742, 17742, 2, 110.0f, 100.0f } };
        for (bool const centred : { true, false })
        {
            rx::BotHazardState<int> bot;
            bot.OnLook(0, true, false, 101.0f, 100.0f, first, alive);
            if (centred)
                bot.OnOrder(400, 100.0f, 100.0f);
            else
                bot.OnOrder(400); // the run's walk out names no cloud
            auto const a = bot.OnLook(500, true, false, 101.0f, 100.0f, {}, alive);
            CHECK(a.size() == 1 && a[0].ordered && a[0].reactionMs == 400);
            bot.OnLook(900, true, false, 109.0f, 100.0f, second, alive);
            auto const b = bot.OnLook(1900, true, false, 109.0f, 100.0f, {}, alive);
            CHECK(b.size() == 1 && !b[0].ordered && b[0].reactionMs == rx::kHazardNoTime);
        }

        // An early order waits for its own cloud: another one landing first does not take it. The run's does not wait at all.
        rx::BotHazardState<int> bot;
        bot.OnOrder(1000, 100.0f, 100.0f);
        bot.OnLook(1100, true, false, 109.0f, 100.0f, second, alive);
        auto const other = bot.OnLook(1350, true, false, 101.0f, 100.0f, first, alive);
        CHECK(other.empty() || !other[0].ordered);
        auto const own = bot.OnLook(1600, true, false, 101.0f, 100.0f, {}, alive);
        CHECK(own.size() == 1 && own[0].ordered && own[0].reactionMs == 0);
        rx::BotHazardState<int> early;
        early.OnOrder(1000);
        early.OnLook(1100, true, false, 101.0f, 100.0f, first, alive);
        auto const none = early.OnLook(1350, true, false, 101.0f, 100.0f, {}, alive);
        CHECK(none.size() == 1 && !none[0].ordered);
    }

    // #1281 a tank counts apart only while the stay order held for the whole stay.
    {
        using Aura = rx::HazardAura<int>;
        auto const alive = [](int) { return true; };
        std::vector<Aura> const cloud{ Aura{ 1, 1, 1, 100.0f, 100.0f } };
        rx::BotHazardState<int> tank;
        tank.OnLook(0, true, true, 101.0f, 100.0f, cloud, alive);
        tank.OnLook(250, true, false, 101.0f, 100.0f, cloud, alive);
        auto const out = tank.OnLook(20000, true, false, 101.0f, 100.0f, {}, alive);
        CHECK(out.size() == 1 && !out[0].tankStayed);
    }

    // #1281 the look as PlayerbotAI::TickReactionHazard drives it: which auras count, the stays into the run's line, the fight
    // line once out of combat, and a stay the run's end finds open.
    {
        CHECK(rx::HazardAuraCounts(false, true, false, false, 6.0f));
        CHECK(!rx::HazardAuraCounts(true, true, false, false, 6.0f));  // positive
        CHECK(!rx::HazardAuraCounts(false, false, false, false, 6.0f)); // its effect is gone
        CHECK(!rx::HazardAuraCounts(false, true, true, false, 6.0f));  // a player's
        CHECK(!rx::HazardAuraCounts(false, true, false, false, 40.0f)); // too wide to step out of

        using Aura = rx::HazardAura<int>;
        auto const alive = [](int) { return true; };
        std::vector<Aura> cloud{ Aura{ 17742, 17742, 1, 100.0f, 100.0f } };
        rx::ReactionAggregator agg;
        rx::BotHazardState<int> state;
        rx::HazardCounts fight;
        auto const role = [] { return rx::Role::Dps; };
        rx::HazardBotLook look{ 0, true, true, false, 101.0f, 100.0f, 9, "Vztmag" };
        rx::HazardLook(state, fight, agg, look, cloud, alive, role);
        look.nowMs = 4000;
        rx::HazardLook(state, fight, agg, look, std::vector<Aura>{}, alive, role);
        CHECK(agg.TakeHazardLines().size() == 1 && fight.stays == 1); // the stay; the fight goes on
        look.nowMs = 5000;
        look.inCombat = false;
        rx::HazardLook(state, fight, agg, look, std::vector<Aura>{}, alive, role);
        auto const lines = agg.TakeHazardLines();
        CHECK(lines.size() == 1 && lines[0].rfind("[REACTION] hazard fight bot=Vztmag role=dps", 0) == 0 && fight.Empty());

        cloud[0].soughtUnknown = true;
        look.nowMs = 10000;
        look.inCombat = true;
        rx::HazardLook(state, fight, agg, look, cloud, alive, role);
        rx::RecordHazardStays(state.CloseAll(70000), 9, "Vztmag", rx::Role::Dps, fight, agg);
        auto const over = agg.TakeHazardLines();
        CHECK(over.size() == 1 && over[0] ==
            "[REACTION] hazard stay bot=Vztmag role=dps spell=17742 reaction=- inside=60000 still=0 damage=0 ordered=0 end=run-over sought=unknown");
        CHECK(fight.runOver == 1 && !state.AnyOpen());
        CHECK(rx::FormatHazardRunLine(agg.TakeHazardLongest({ 9 })) == "longest in a harmful effect: dps 60.0");
        // #1319: he still stands there after the run's end: that standing was counted, no second stay opens.
        look.nowMs = 70250;
        rx::HazardLook(state, fight, agg, look, cloud, alive, role);
        CHECK(!state.AnyOpen());
        rx::RecordHazardStays(state.CloseAll(71000), 9, "Vztmag", rx::Role::Dps, fight, agg);
        look.nowMs = 72000;
        rx::HazardLook(state, fight, agg, look, std::vector<Aura>{}, alive, role);
        for (std::string const& line : agg.TakeHazardLines())
            CHECK(line.find("hazard stay") == std::string::npos);
        look.nowMs = 73000; // out once: the same cloud counts again
        rx::HazardLook(state, fight, agg, look, cloud, alive, role);
        CHECK(state.AnyOpen());
    }

    // #1319: a stay under way when a run starts counts only its time (and damage) inside the run.
    {
        rx::BotHazardState<int> state;
        using Aura = rx::HazardAura<int>;
        std::vector<Aura> const cloud{ Aura{ 17742, 17742, 1, 100.0f, 100.0f, 6.0f } };
        auto const alive = [](int) { return true; };
        state.OnLook(1000, true, false, 101.0f, 100.0f, cloud, alive);
        state.OnLook(2000, true, false, 101.0f, 100.0f, cloud, alive);
        state.OnDamage(17742, 500);
        state.OnRunStart(30000);
        state.OnLook(30100, true, false, 101.0f, 100.0f, cloud, alive);
        state.OnDamage(17742, 7);
        auto const ended = state.CloseAll(31000);
        CHECK(ended.size() == 1 && ended[0].insideMs == 1000 && ended[0].stillMs == 100 && ended[0].damage == 7);
        // The next run starts while he still stands there: that run counts him again, from its own start.
        state.OnRunStart(50000);
        CHECK(!state.AnyOpen());
        state.OnLook(50200, true, false, 101.0f, 100.0f, cloud, alive);
        CHECK(state.AnyOpen());
    }

    // #1281 hazard exit: from the tick the bot is ordered out to the first look outside the effect.
    {
        rx::ReactionAggregator agg;
        using Aura = rx::HazardAura<int>;
        std::vector<Aura> const cloud{ Aura{ 17742, 17742, 1, 100.0f, 100.0f, 6.0f } };
        std::vector<Aura> const none;
        auto const alive = [](int) { return true; };
        auto const gone = [](int) { return false; };

        // Ordered at 1000 ms; outside (distance > 7.5 yd: 6 yd effect plus the 1.5 yd reach) at 1750 ms: one 750 ms sample.
        rx::BotHazardState<int> bot;
        bot.OnLook(0, true, false, 101.0f, 100.0f, cloud, alive);
        bot.OnOrder(1000, 100.0f, 100.0f);
        bot.OnLook(1250, true, false, 102.0f, 100.0f, cloud, alive);
        bot.OnLook(1500, true, false, 104.0f, 100.0f, cloud, alive);
        bot.OnLook(1750, true, false, 108.0f, 100.0f, cloud, alive);
        auto exits = bot.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::Landed && exits[0].ms == 750);
        rx::RecordHazardExits(exits, rx::Role::Dps, agg);
        // A second order in the same stay is not a second sample.
        bot.OnOrder(2000, 100.0f, 100.0f);
        bot.OnLook(2250, true, false, 108.0f, 100.0f, cloud, alive);
        CHECK(bot.TakeExitEvents().empty());
        auto const out = bot.OnLook(4000, true, false, 108.0f, 100.0f, none, alive);
        CHECK(out.size() == 1 && out[0].end == rx::StayEnd::Out);
        CHECK(bot.TakeExitEvents().empty());

        // An early order is the decision tick, even when the aura lands later (including if already outside on first look).
        rx::BotHazardState<int> early;
        early.OnOrder(1000, 100.0f, 100.0f);
        early.OnLook(1250, true, false, 101.0f, 100.0f, cloud, alive);
        early.OnLook(1500, true, false, 103.0f, 100.0f, cloud, alive);
        early.OnLook(2000, true, false, 108.0f, 100.0f, cloud, alive);
        exits = early.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::Landed && exits[0].ms == 1000);

        rx::BotHazardState<int> earlyOut;
        earlyOut.OnOrder(1000, 100.0f, 100.0f);
        earlyOut.OnLook(1250, true, false, 108.0f, 100.0f, cloud, alive);
        exits = earlyOut.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::Landed && exits[0].ms == 250);

        // Repeated orders before the next look keep the first decision tick.
        rx::BotHazardState<int> repeatOrder;
        repeatOrder.OnLook(0, true, false, 101.0f, 100.0f, cloud, alive);
        repeatOrder.OnOrder(400, 100.0f, 100.0f);
        repeatOrder.OnOrder(550, 100.0f, 100.0f);
        repeatOrder.OnLook(750, true, false, 108.0f, 100.0f, cloud, alive);
        exits = repeatOrder.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::Landed && exits[0].ms == 350);

        rx::BotHazardState<int> repeatRunOrder;
        repeatRunOrder.OnLook(0, true, false, 101.0f, 100.0f, cloud, alive);
        repeatRunOrder.OnOrder(400);
        repeatRunOrder.OnOrder(550);
        repeatRunOrder.OnLook(750, true, false, 108.0f, 100.0f, cloud, alive);
        exits = repeatRunOrder.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::Landed && exits[0].ms == 350);

        // Death, effect end and teleport before he is outside: counted apart, not in the mean.
        rx::BotHazardState<int> dead;
        dead.OnLook(0, true, false, 101.0f, 100.0f, cloud, alive);
        dead.OnOrder(500, 100.0f, 100.0f);
        dead.OnLook(1000, false, false, 102.0f, 100.0f, cloud, alive);
        exits = dead.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::Dead);
        rx::RecordHazardExits(exits, rx::Role::Tank, agg);

        rx::BotHazardState<int> ended;
        ended.OnLook(0, true, false, 101.0f, 100.0f, cloud, alive);
        ended.OnOrder(500, 100.0f, 100.0f);
        ended.OnLook(1000, true, false, 102.0f, 100.0f, none, gone);
        exits = ended.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::EffectEnded);
        rx::RecordHazardExits(exits, rx::Role::Healer, agg);

        rx::BotHazardState<int> tp;
        tp.OnLook(0, true, false, 101.0f, 100.0f, cloud, alive);
        tp.OnOrder(500, 100.0f, 100.0f);
        tp.OnLook(750, true, false, 102.0f, 100.0f, cloud, alive);
        exits = tp.OnTeleport();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::Teleport);
        rx::RecordHazardExits(exits, rx::Role::Dps, agg);

        // Teleport before the next look still counts the unclaimed order as Teleport.
        rx::BotHazardState<int> tpImmediate;
        tpImmediate.OnLook(0, true, false, 101.0f, 100.0f, cloud, alive);
        tpImmediate.OnOrder(500, 100.0f, 100.0f);
        exits = tpImmediate.OnTeleport();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::Teleport);

        // A run that ends while he walks out counts apart too; a bot who leaves with no order is not measured.
        rx::BotHazardState<int> run;
        run.OnLook(0, true, false, 101.0f, 100.0f, cloud, alive);
        run.OnOrder(500, 100.0f, 100.0f);
        run.OnLook(750, true, false, 102.0f, 100.0f, cloud, alive);
        auto const closed = run.CloseAll(1000);
        CHECK(closed.size() == 1 && closed[0].end == rx::StayEnd::RunOver);
        exits = run.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::RunOver);
        rx::RecordHazardExits(exits, rx::Role::Dps, agg);

        rx::BotHazardState<int> walker;
        walker.OnLook(0, true, false, 101.0f, 100.0f, cloud, alive);
        walker.OnLook(500, true, false, 108.0f, 100.0f, cloud, alive);
        walker.OnLook(1000, true, false, 108.0f, 100.0f, none, alive);
        CHECK(walker.TakeExitEvents().empty());

        // The core still hits to the effect's radius plus the bot's reach: 6 yd + 1.5 yd = 7.5 yd.
        rx::BotHazardState<int> reach;
        reach.OnLook(40000, true, false, 101.0f, 100.0f, cloud, alive);
        reach.OnOrder(40100, 100.0f, 100.0f);
        reach.OnLook(40250, true, false, 106.8f, 100.0f, cloud, alive);
        CHECK(reach.TakeExitEvents().empty());
        reach.OnLook(40500, true, false, 107.6f, 100.0f, cloud, alive);
        exits = reach.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::Landed && exits[0].ms == 400);

        // Two overlapping clouds of one spell, ordered out of B while A is tracked: outside A but deep in B is not out;
        // outside both is one exit with the full time from the order.
        std::vector<Aura> const overlap{ Aura{ 17742, 17742, 1, 100.0f, 100.0f, 6.0f },
                                         Aura{ 17742, 17742, 2, 108.0f, 100.0f, 6.0f } };
        rx::BotHazardState<int> clouds;
        clouds.OnLook(50000, true, false, 106.5f, 100.0f, overlap, alive);
        clouds.OnOrder(50200, 108.0f, 100.0f);
        clouds.OnLook(50250, true, false, 107.6f, 100.0f, overlap, alive);
        CHECK(clouds.TakeExitEvents().empty());
        clouds.OnLook(50500, true, false, 116.0f, 100.0f, overlap, alive);
        exits = clouds.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::Landed && exits[0].ms == 300);

        // Ordered out of A, then into B: still in a cloud of the spell, so no exit until out of B as well.
        std::vector<Aura> const apart{ Aura{ 17742, 17742, 1, 100.0f, 100.0f, 6.0f },
                                       Aura{ 17742, 17742, 2, 116.0f, 100.0f, 6.0f } };
        rx::BotHazardState<int> intoB;
        intoB.OnLook(60000, true, false, 102.0f, 100.0f, { apart[0] }, alive);
        intoB.OnOrder(60200, 100.0f, 100.0f);
        intoB.OnLook(60250, true, false, 105.0f, 100.0f, { apart[0] }, alive);
        intoB.OnLook(60500, true, false, 109.0f, 100.0f, { apart[1] }, alive);
        CHECK(intoB.TakeExitEvents().empty());
        intoB.OnLook(60750, true, false, 124.0f, 100.0f, { apart[1] }, alive);
        exits = intoB.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::Landed && exits[0].ms == 550);

        // Ordered out of A, into B, and B runs out under him: the effect ended, he did not get out. A is still on the ground.
        rx::BotHazardState<int> underB;
        underB.OnLook(70000, true, false, 102.0f, 100.0f, { apart[0] }, alive);
        underB.OnOrder(70200, 100.0f, 100.0f);
        underB.OnLook(70250, true, false, 105.0f, 100.0f, { apart[0] }, alive);
        underB.OnLook(70500, true, false, 110.0f, 100.0f, { apart[1] }, alive);
        auto stays = underB.OnLook(74000, true, false, 110.0f, 100.0f, none, [](int effect) { return effect == 1; });
        exits = underB.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::EffectEnded);
        CHECK(stays.size() == 1 && stays[0].end == rx::StayEnd::EffectEnded);

        // A runs out, he walks out of the living B: a landed exit, and the stay ended by his own step.
        rx::BotHazardState<int> outOfB;
        outOfB.OnLook(80000, true, false, 102.0f, 100.0f, { apart[0] }, alive);
        outOfB.OnOrder(80200, 100.0f, 100.0f);
        outOfB.OnLook(80250, true, false, 105.0f, 100.0f, { apart[0] }, alive);
        outOfB.OnLook(80500, true, false, 110.0f, 100.0f, { apart[1] }, alive);
        stays = outOfB.OnLook(81000, true, false, 124.0f, 100.0f, none, [](int effect) { return effect == 2; });
        exits = outOfB.TakeExitEvents();
        CHECK(exits.size() == 1 && exits[0].end == rx::HazardExitEnd::Landed && exits[0].ms == 800);
        CHECK(stays.size() == 1 && stays[0].end == rx::StayEnd::Out);

        // The line has the interrupt line's shape over landed exits; apart counts beside it.
        auto const snap = agg.TakeHazardExitSnapshot();
        auto const& dps = snap[std::size_t(rx::Role::Dps)];
        CHECK(dps.landed.n == 1 && dps.landed.MeanMs() == 750.0);
        CHECK(dps.landed.maxMs == 750 && dps.landed.b500 == 0 && dps.landed.gt500 == 1);
        CHECK(dps.dead == 0 && dps.ended == 0 && dps.teleport == 1 && dps.runOver == 1);
        auto const lines = rx::FormatHazardExitWindowLines(snap);
        CHECK(lines.size() == 3);
        CHECK(lines.size() == 3 && lines[2] ==
            "[REACTION] hazard-exit role=dps n=1 mean=750.0 max=750 b50=0 b100=0 b150=0 b250=0 b500=0 gt500=1 dead=0 ended=0 teleport=1 run_over=1");
        CHECK(rx::FormatHazardExitWindowLines(agg.TakeHazardExitSnapshot()).empty());

        // HazardLook drives it from looks: the look outside ends the exit; the stay line still follows.
        rx::BotHazardState<int> state;
        rx::HazardCounts fight;
        auto const role = [] { return rx::Role::Healer; };
        rx::HazardBotLook look{ 0, true, true, false, 101.0f, 100.0f, 21, "Vztheal" };
        rx::HazardLook(state, fight, agg, look, cloud, alive, role);
        state.OnOrder(500, 100.0f, 100.0f);
        look.nowMs = 750; look.x = 102.0f;
        rx::HazardLook(state, fight, agg, look, cloud, alive, role);
        look.nowMs = 1000; look.x = 108.0f; look.inCombat = false;
        rx::HazardLook(state, fight, agg, look, std::vector<Aura>{}, alive, role);
        auto const heal = agg.TakeHazardExitSnapshot();
        CHECK(heal[std::size_t(rx::Role::Healer)].landed.n == 1 && heal[std::size_t(rx::Role::Healer)].landed.sumMs == 500);
    }

    std::printf("%s: %d checks, %d failed\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
