// Standalone check of the stall guards ported from Karrz's bots (ai/playerbot/policy/dungeon/*Stall*Policy.h, TankStillPolicy.h) and of
// the run engine's wiring of them (runtime/DungeonRunPolicy.h: WalkTo, StallNoMotionAllowsRun, StallPartialAnswerAllowsRun,
// NoteMovePathType). The key AiPlayerbot.DungeonRunStallGuards is off in every case that is not about the guards themselves: with the key
// at 0 WalkTo keeps its own retry rule and the guard state is never touched.
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_karrz_stall_guards.cpp -o /tmp/test_karrz_stall_guards && /tmp/test_karrz_stall_guards
#include "runtime/DungeonRunPolicy.h"
#include "ai/playerbot/policy/dungeon/TankStillPolicy.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace DR = TortoiseBots::DungeonRun;
namespace st = ai::stall;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static bool StartsWith(std::string const& s, char const* prefix)
{
    return s.compare(0, std::char_traits<char>::length(prefix), prefix) == 0;
}

static bool EndsWith(std::string const& s, char const* suffix)
{
    std::size_t const len = std::char_traits<char>::length(suffix);
    return s.size() >= len && s.compare(s.size() - len, len, suffix) == 0;
}

// ---- NoMotionGuard rules ----
static void TestNoMotionDropsAGoalWithoutMotion()
{
    st::NoMotionGuard g;
    // The window expires on the 8th second after it opened: 9, 17, 25 s are windows 1-3 and the 33rd second (window 4) drops
    // the goal; the 32nd second is still inside the last window.
    CHECK(st::NoMotionAllows(g, 7, 1.0f, 2.0f, 1000));    // the clock starts, no window yet
    CHECK(st::NoMotionAllows(g, 7, 1.0f, 2.0f, 9000));    // 1
    CHECK(st::NoMotionAllows(g, 7, 1.0f, 2.0f, 17000));   // 2
    CHECK(st::NoMotionAllows(g, 7, 1.0f, 2.0f, 25000));   // 3
    CHECK(st::NoMotionAllows(g, 7, 1.0f, 2.0f, 32000));   // 7 s later: no window
    CHECK(!st::NoMotionAllows(g, 7, 1.0f, 2.0f, 33000));  // 4: dropped
}

static void TestNoMotionMovingResetsTheWindow()
{
    st::NoMotionGuard g;
    std::uint32_t t = 1000;
    float y = 0.0f;
    for (int i = 0; i < 60; ++i)
    {
        CHECK(st::NoMotionAllows(g, 7, 0.0f, y, t));  // 4 yd every 8 s: motion, never dropped
        y += 4.0f;
        t += 8000;
    }
    CHECK(g.windows == 0);
}

static void TestNoMotionNewGoalAndSubYardJitter()
{
    st::NoMotionGuard g;
    CHECK(st::NoMotionAllows(g, 7, 0.0f, 0.0f, 1000));
    CHECK(st::NoMotionAllows(g, 7, 0.0f, 0.0f, 9000));
    CHECK(g.windows == 1);
    // a new goal starts over
    CHECK(st::NoMotionAllows(g, 8, 0.0f, 0.0f, 9000));
    CHECK(g.windows == 0);
    // jitter under kNoMotionMinMoveYd is no motion: the window counts, the position does not move
    for (int i = 0; i < 4; ++i)
        st::NoMotionAllows(g, 8, 0.5f, 0.5f, 17000 + std::uint32_t(i) * 8000);
    CHECK(g.windows != 0 || g.sinceMs != 0);
}

static void TestNoMotionMinMoveYdScales()
{
    CHECK(st::NoMotionMinMoveYd(false, 2.1f) == 3.0f);
    CHECK(std::fabs(st::NoMotionMinMoveYd(true, 2.1f) - 1.68f) < 1e-4f);
    CHECK(st::NoMotionMinMoveYd(true, 10.0f) == 3.0f);
    CHECK(st::NoMotionMinMoveYd(true, 0.0f) == 3.0f);
    CHECK(st::NoMotionMinMoveYd(true, -1.0f) == 3.0f);
}

static void TestNoMotionShortMoveCountsAsMotion()
{
    // A 2.0 yd move every 8 s is motion under a 1.68 yd threshold: it never counts a window. The bot paces between
    // 0 and 2.0 yd, so under the default 3 yd threshold 2 yd is still no motion and the 4th window drops the goal.
    st::NoMotionGuard g;
    CHECK(st::NoMotionAllows(g, 7, 0.0f, 0.0f, 1000, 1.68f));
    for (int i = 0; i < 6; ++i)
    {
        float const y = (i % 2 == 0) ? 2.0f : 0.0f;
        CHECK(st::NoMotionAllows(g, 7, 0.0f, y, 9000u + std::uint32_t(i) * 8000u, 1.68f));
    }
    CHECK(g.windows == 0);

    st::NoMotionGuard d;
    CHECK(st::NoMotionAllows(d, 7, 0.0f, 0.0f, 1000));
    for (int i = 0; i < 4; ++i)
    {
        float const y = (i % 2 == 0) ? 2.0f : 0.0f;
        bool const allowed = st::NoMotionAllows(d, 7, 0.0f, y, 9000u + std::uint32_t(i) * 8000u);
        if (i < 3)
            CHECK(allowed);
        else
            CHECK(!allowed);  // 4th window: 2 yd is not the default 3 yd
    }
}

static void TestNoMotionThresholdFixedAtGoalStart()
{
    st::NoMotionGuard g;
    CHECK(st::NoMotionAllows(g, 7, 0.0f, 0.0f, 1000, 1.68f));
    CHECK(std::fabs(g.minMoveYd - 1.68f) < 1e-4f);
    // the same goal called later with the default argument keeps the threshold it started with
    CHECK(st::NoMotionAllows(g, 7, 0.0f, 0.0f, 9000, 3.0f));
    CHECK(std::fabs(g.minMoveYd - 1.68f) < 1e-4f);
    // a new goal takes the new threshold at its start
    CHECK(st::NoMotionAllows(g, 8, 0.0f, 0.0f, 9000, 3.0f));
    CHECK(std::fabs(g.minMoveYd - 3.0f) < 1e-4f);
    // a motion reset keeps the goal's threshold too
    CHECK(st::NoMotionAllows(g, 8, 0.0f, 4.0f, 17000, 1.68f));
    CHECK(std::fabs(g.minMoveYd - 3.0f) < 1e-4f);
}

// ---- PartialRouteStall rules ----
static void TestPartialBudget()
{
    st::PartialRouteStall p;
    CHECK(st::AllowPartialRoute(p, 11, 60.0f));    // the first partial opens the budget, it does not spend it
    for (std::uint32_t i = 0; i < st::kPartialRouteMaxPartials; ++i)
        CHECK(st::AllowPartialRoute(p, 11, 60.0f));
    CHECK(p.stalled == st::kPartialRouteMaxPartials);
    CHECK(!st::AllowPartialRoute(p, 11, 60.0f));   // one past the budget is refused
    // closing in by the gain brings the budget back
    CHECK(st::AllowPartialRoute(p, 12, 60.0f));
    CHECK(p.stalled == 0);
}

static void TestPartialGain()
{
    st::PartialRouteStall p;
    CHECK(st::AllowPartialRoute(p, 11, 100.0f));
    CHECK(st::AllowPartialRoute(p, 11, 99.0f));    // 1 yd: not progress, but still one partial
    CHECK(p.stalled == 1 && std::fabs(p.bestDist - 99.0f) < 0.01f);
    // closing in less than the gain keeps the best distance and still spends a partial
    CHECK(st::AllowPartialRoute(p, 11, 95.0f));    // 4 yd: under kPartialRouteMinGainYd
    CHECK(p.stalled == 2 && std::fabs(p.bestDist - 95.0f) < 0.01f);
    // 5 yd closer refills
    CHECK(st::AllowPartialRoute(p, 11, 89.9f));
    CHECK(p.stalled == 0 && std::fabs(p.bestDist - 89.9f) < 0.01f);
}

static void TestPartialTruncatedRoute()
{
    CHECK(st::PartialIsTruncatedRoute(150.0f, 120.0f));    // far goal: a cut route, walk it
    CHECK(st::PartialIsTruncatedRoute(27.0f, 99.0f));      // ends 72 yd farther than the start: cut by the cap
    CHECK(!st::PartialIsTruncatedRoute(27.0f, 30.0f));     // near and not winding away: off the mesh, refuse
    CHECK(!st::PartialIsTruncatedRoute(20.0f, 20.0f + st::kPartialRouteSlackYd)); // exactly the slack: still refused
}

// ---- TankStill rules ----
static void TestTankStillDue()
{
    st::TankStillWatch w;
    CHECK(st::TankStillDue(w, false, 0, 0.0f, 0.0f, 0.0f, 1000) == 0);   // not watching: no clock
    CHECK(st::TankStillDue(w, true, 33, 1.0f, 2.0f, 3.0f, 1000) == 0);   // first sight: the clock starts
    CHECK(st::TankStillDue(w, true, 33, 1.0f, 2.0f, 3.0f, 30000) == 0);  // 29 s: no line yet
    CHECK(st::TankStillDue(w, true, 33, 1.0f, 2.0f, 3.0f, 31000) == 30000); // 30 s: the line, stood 30 s
    CHECK(st::TankStillDue(w, true, 33, 1.0f, 2.0f, 3.0f, 32000) == 0);  // then once every 30 s
    CHECK(st::TankStillDue(w, true, 33, 1.0f, 2.0f, 3.0f, 61000) == 60000);
    CHECK(st::TankStillDue(w, true, 33, 5.0f, 2.0f, 3.0f, 62000) == 0);   // moved 4 yd: the clock starts over
    CHECK(st::TankStillDue(w, true, 34, 5.0f, 2.0f, 3.0f, 63000) == 0);   // another map: over
    CHECK(st::TankStillDue(w, false, 34, 5.0f, 2.0f, 3.0f, 94000) == 0);  // combat/not watching: over
    CHECK(st::TankStillDue(w, true, 34, 5.0f, 2.0f, 3.0f, 95000) == 0);   // ... and the clock restarts
}

static void TestTankStillReasons()
{
    st::TankStillLimits lim;   // 70 % health, 40/50 yd, 80/60 % mana
    st::TankStillSelf self;
    self.hpPct = 50;
    self.manaPct = 40;

    st::TankStillMember dead;
    dead.name = "Dead";
    dead.alive = false;
    st::TankStillMember ghost;
    ghost.name = "Ghost";
    ghost.alive = false;
    ghost.ghost = true;
    st::TankStillMember away;
    away.name = "Away";
    away.otherMap = true;
    st::TankStillMember healer;
    healer.name = "Heal";
    healer.healer = true;
    healer.yd = 45.0f;
    healer.hpPct = 60;
    healer.manaPct = 50;
    st::TankStillMember dps;
    dps.name = "Dps";
    dps.yd = 55.0f;
    dps.hpPct = 100;
    dps.manaPct = 60;
    st::TankStillMember offline;
    offline.name = "Off";
    offline.online = false;

    std::string const why = st::TankStillReasons(self, {dead, ghost, away, healer, dps, offline}, lim);
    CHECK(why.find("own health 50%") != std::string::npos);
    CHECK(why.find("own mana 40%") != std::string::npos);
    CHECK(why.find("Dead dead") != std::string::npos);
    CHECK(why.find("Ghost dead (running back)") != std::string::npos);
    CHECK(why.find("Away outside the instance") != std::string::npos);
    CHECK(why.find("Heal (healer) far 45 y") != std::string::npos);   // 45 > 40 for a healer
    CHECK(why.find("Heal health 60%") != std::string::npos);
    CHECK(why.find("Heal (healer) mana 50%") != std::string::npos);
    CHECK(why.find("Dps far 55 y") != std::string::npos);              // 55 > 50 for anyone else
    CHECK(why.find("Offline") == std::string::npos);                   // offline is not a wait
    CHECK(why.find("Off") == std::string::npos);

    st::TankStillMember fine;
    fine.name = "Fine";
    fine.healer = true;
    fine.yd = 10.0f;
    fine.hpPct = 100;
    fine.manaPct = 100;
    st::TankStillSelf healthy;
    CHECK(st::TankStillReasons(healthy, {fine}, lim).empty());
}

// ---- the run engine's wiring: the key at 0 changes nothing ----
static DR::Facts StaticLeadFacts(bool guards)
{
    DR::Facts f;
    f.leadX = 0.0f;
    f.leadY = 0.0f;
    f.leadZ = 0.0f;
    f.anyInCombat = false;   // out of combat: no fight ends the walk
    f.stallGuards = guards;
    return f;
}

static void TestWalkToKeyOffIsUnchanged()
{
    DR::Run r;
    DR::Facts const f = StaticLeadFacts(false);
    std::string order;
    // 40 s toward a goal 50 yd away, the lead bot never moving: the existing retry rule pauses with the old stuck note.
    for (int i = 0; i < 40; ++i)
    {
        r.runMs += 1000;
        DR::WalkTo(r, f, 50.0f, 0.0f, 0.0f, false, 1000, order);
    }
    CHECK(r.state == DR::State::Paused);
    CHECK(StartsWith(r.note, "the lead bot is stuck"));
    CHECK(!StartsWith(r.note, "stall:"));
    // the guards left no trace: key 0 never starts their clocks
    CHECK(r.noMotion.goalKey == 0 && r.noMotion.windows == 0 && r.noMotion.sinceMs == 0);
    CHECK(r.partialStall.stalled == 0 && r.partialStall.goalKey == 0);
}

static void TestNoMotionWaitsForTheChain()
{
    // Key on, the lead bot never moving: the guard drops the goal after its four windows (about 33 s), but the walk pauses
    // only when the engine's own retries are spent (36 s), with the guard's note. The old wiring paused at the guard's answer.
    DR::Run r;
    DR::Facts const f = StaticLeadFacts(true);
    std::string order;
    for (int i = 0; i < 35; ++i)
    {
        r.runMs += 1000;
        DR::WalkTo(r, f, 50.0f, 0.0f, 0.0f, false, 1000, order);
    }
    CHECK(r.state == DR::State::Running);
    CHECK(r.noMotionDue);
    for (int i = 0; i < 10 && r.state == DR::State::Running; ++i)
    {
        r.runMs += 1000;
        DR::WalkTo(r, f, 50.0f, 0.0f, 0.0f, false, 1000, order);
    }
    CHECK(r.state == DR::State::Paused);
    CHECK(StartsWith(r.note, "stall:no-motion:"));
}

static void TestNoMotionDoesNotPreemptTheStandInSearch()
{
    // The lead bot's own move fails (an off-mesh point): the engine's stand-in search is asked at the first retry. The
    // no-motion guard's clock runs too, but the walk must not pause before that recovery has been asked and has run.
    ai::DungeonPlan plan;
    ai::PlanStep step;
    step.kind = ai::PlanStepKind::Move;
    step.x = 50.0f;
    step.y = 0.0f;
    step.z = 0.0f;
    ai::NormalizePlanStep(step);
    plan.steps = {step};
    DR::Run r = DR::Start(&plan);
    DR::Facts f = StaticLeadFacts(true);
    f.leadMoveFailed = true;
    f.leadMoveFailReason = "empty-path";
    std::string order;
    for (int i = 0; i < 25; ++i)
    {
        r.runMs += 1000;
        DR::WalkTo(r, f, 50.0f, 0.0f, 0.0f, false, 1000, order);
    }
    CHECK(r.stallStandInWanted); // the engine's own recovery step went out first
    CHECK(r.state == DR::State::Running);
    for (int i = 0; i < 30 && r.state == DR::State::Running; ++i)
    {
        r.runMs += 1000;
        DR::WalkTo(r, f, 50.0f, 0.0f, 0.0f, false, 1000, order);
    }
    CHECK(r.state == DR::State::Paused);
    CHECK(StartsWith(r.note, "stall:no-motion:"));
}

static void TestNoMotionMotionClearsTheDrop()
{
    DR::Run r;
    DR::Facts f = StaticLeadFacts(true);
    std::string order;
    for (int i = 0; i < 35; ++i)
    {
        r.runMs += 1000;
        DR::WalkTo(r, f, 50.0f, 0.0f, 0.0f, false, 1000, order);
    }
    CHECK(r.noMotionDue);
    f.leadX = 3.0f; // it moved after the guard dropped the goal: that drop is not a standstill any more
    r.runMs += 1000;
    DR::WalkTo(r, f, 50.0f, 0.0f, 0.0f, false, 1000, order);
    CHECK(!r.noMotionDue);
}

static void TestPartialWalkGetsItsBudget()
{
    // Key on, every accepted move comes back a partial route: the walk is re-sent past its own three tries and pauses with
    // stall:partial only when the guard's budget (nine answers) is spent; the old wiring paused at the third 12 s retry.
    DR::Run r;
    DR::Facts const f = StaticLeadFacts(true);
    std::string order;
    int moves = 0;
    for (int i = 0; i < 140 && r.state == DR::State::Running; ++i)
    {
        r.runMs += 1000;
        order.clear();
        DR::WalkTo(r, f, 50.0f, 0.0f, 0.0f, false, 1000, order);
        if (!order.empty() && order.compare(0, 5, "move ") == 0)
        {
            DR::NoteMovePathType(r, order, 0x04);
            ++moves;
        }
        if (i == 40)
            CHECK(r.state == DR::State::Running); // 36 s: the old pause point, the budget is not spent yet
    }
    CHECK(r.state == DR::State::Paused);
    CHECK(StartsWith(r.note, "stall:partial:"));
    CHECK(moves >= int(st::kPartialRouteMaxPartials) + 1);
}

static void TestPartialRefusedResendDoesNotLoop()
{
    // One partial answer, then the run's re-sent move is never answered: the budget cannot grow, so the walk must still end
    // instead of being re-sent forever on the first answer's allowance.
    DR::Run r;
    DR::Facts const f = StaticLeadFacts(true);
    std::string order;
    bool fed = false;
    for (int i = 0; i < 80 && r.state == DR::State::Running; ++i)
    {
        r.runMs += 1000;
        order.clear();
        DR::WalkTo(r, f, 50.0f, 0.0f, 0.0f, false, 1000, order);
        if (!fed && !order.empty() && order.compare(0, 5, "move ") == 0)
        {
            DR::NoteMovePathType(r, order, 0x04);
            fed = true;
        }
    }
    CHECK(fed);
    CHECK(r.state == DR::State::Paused);
    CHECK(!StartsWith(r.note, "stall:partial:")); // one answer never claims the nine-route budget
}

static void TestPartialResumeGetsAFreshBudget()
{
    // A stall:partial pause is an ordinary pause: the resume must send the walk with a fresh budget, not pause on the
    // first answer because the old budget is still spent.
    ai::DungeonPlan plan;
    ai::PlanStep step;
    step.kind = ai::PlanStepKind::Move;
    step.x = 50.0f;
    step.y = 0.0f;
    step.z = 0.0f;
    ai::NormalizePlanStep(step);
    plan.steps = {step};
    DR::Run r = DR::Start(&plan);
    DR::Facts const f = StaticLeadFacts(true);
    std::string order;
    auto feed = [&](int ticks)
    {
        for (int i = 0; i < ticks && r.state == DR::State::Running; ++i)
        {
            r.runMs += 1000;
            order.clear();
            DR::WalkTo(r, f, 50.0f, 0.0f, 0.0f, false, 1000, order);
            if (!order.empty() && order.compare(0, 5, "move ") == 0)
                DR::NoteMovePathType(r, order, 0x04);
        }
    };
    feed(140);
    CHECK(r.state == DR::State::Paused);
    CHECK(StartsWith(r.note, "stall:partial:"));
    CHECK(DR::Resume(r));
    feed(40);
    CHECK(r.state == DR::State::Running); // the spent budget is gone with the pause
    CHECK(r.partialStall.stalled < st::kPartialRouteMaxPartials);
}

static void TestPartialKeyOffIgnoresAnswers()
{
    DR::Run r;
    DR::Facts const f = StaticLeadFacts(false);
    std::string order;
    for (int i = 0; i < 40; ++i)
    {
        r.runMs += 1000;
        order.clear();
        DR::WalkTo(r, f, 50.0f, 0.0f, 0.0f, false, 1000, order);
        if (!order.empty() && order.compare(0, 5, "move ") == 0)
            DR::NoteMovePathType(r, order, 0x04);
    }
    CHECK(r.state == DR::State::Paused);
    CHECK(StartsWith(r.note, "the lead bot is stuck"));
    CHECK(r.partialStall.stalled == 0 && r.partialStall.goalKey == 0);
}

static void TestPartialAnswerKeyOffAndOn()
{
    DR::Run off;
    DR::Facts const fOff = StaticLeadFacts(false);
    std::string why;
    off.walkPartialAnswerDue = true;
    off.walkPartialX = 50.0f;
    off.walkPartialY = 0.0f;
    off.walkPartialZ = 0.0f;
    CHECK(DR::StallPartialAnswerAllowsRun(off, fOff, why));
    CHECK(!off.walkPartialAnswerDue);
    CHECK(off.partialStall.stalled == 0 && off.partialStall.goalKey == 0);

    // no answer queued: nothing is counted
    DR::Run on;
    DR::Facts const fOn = StaticLeadFacts(true);
    CHECK(DR::StallPartialAnswerAllowsRun(on, fOn, why));
    CHECK(on.partialStall.goalKey == 0);

    // the first answer opens the budget; the ninth spends it; the tenth is refused
    for (std::uint32_t i = 0; i <= st::kPartialRouteMaxPartials; ++i)
    {
        on.walkPartialAnswerDue = true;
        on.walkPartialX = 50.0f;
        on.walkPartialY = 0.0f;
        on.walkPartialZ = 0.0f;
        CHECK(DR::StallPartialAnswerAllowsRun(on, fOn, why));
    }
    on.walkPartialAnswerDue = true;
    on.walkPartialX = 50.0f;
    on.walkPartialY = 0.0f;
    on.walkPartialZ = 0.0f;
    CHECK(!DR::StallPartialAnswerAllowsRun(on, fOn, why));
    CHECK(StartsWith(why, "stall:partial:"));
}

static void TestPartialBudgetAndGoal()
{
    DR::Run r;
    DR::Facts const f = StaticLeadFacts(true);
    std::string why;
    // no answer for this goal yet: no budget to extend
    CHECK(!DR::StallPartialGoalSeen(r, 50.0f, 0.0f, 0.0f));
    CHECK(!DR::StallPartialBudgetLeft(r, 50.0f, 0.0f, 0.0f));
    // the first answer leaves the whole budget
    r.walkPartialAnswerDue = true;
    r.walkPartialX = 50.0f;
    r.walkPartialY = 0.0f;
    r.walkPartialZ = 0.0f;
    CHECK(DR::StallPartialAnswerAllowsRun(r, f, why));
    CHECK(DR::StallPartialGoalSeen(r, 50.0f, 0.0f, 0.0f));
    CHECK(DR::StallPartialBudgetLeft(r, 50.0f, 0.0f, 0.0f));
    // a different goal (a leg, a new point) is not this walk's goal
    CHECK(!DR::StallPartialGoalSeen(r, 51.0f, 0.0f, 0.0f));
}


static void TestNoMotionWiringKeyOffAndOn()
{
    DR::Run off;
    DR::Facts const fOff = StaticLeadFacts(false);
    std::string why;
    for (int i = 0; i < 40; ++i)
    {
        off.runMs += 1000;
        CHECK(DR::StallNoMotionAllowsRun(off, fOff, 50.0f, 0.0f, 0.0f, why));
    }
    CHECK(why.empty() && off.noMotion.goalKey == 0 && off.noMotion.sinceMs == 0);

    DR::Run on;
    DR::Facts const fOn = StaticLeadFacts(true);
    bool dropped = false;
    for (int i = 0; i < 40 && !dropped; ++i)
    {
        on.runMs += 1000;
        dropped = !DR::StallNoMotionAllowsRun(on, fOn, 50.0f, 0.0f, 0.0f, why);
    }
    CHECK(dropped);
    CHECK(StartsWith(why, "stall:no-motion:"));
}

static void TestStallShortStepOffWiring()
{
    DR::RunTuning tuned;
    tuned.stallShortStepOff = true;
    std::string why;

    // key off: the default 3 yd threshold does not see the 2.0 yd lead move, so the 2.1 yd goal is dropped and the
    // pause names 3 yd.
    DR::SetTuning(DR::RunTuning{});
    {
        DR::Run off;
        DR::Facts f = StaticLeadFacts(true);
        bool dropped = false;
        for (int i = 0; i < 40 && !dropped; ++i)
        {
            off.runMs += 1000;
            f.leadY = ((i / 8) % 2 == 0) ? 0.0f : 2.0f;
            dropped = !DR::StallNoMotionAllowsRun(off, f, 0.0f, 2.1f, 0.0f, why);
        }
        CHECK(dropped);
        CHECK(why.find(DR::Num(3.0f) + " yd") != std::string::npos);
    }

    // key on: the same 2.1 yd goal needs only 1.68 yd of motion, so the 2.0 yd lead move counts and it is never dropped.
    DR::SetTuning(tuned);
    {
        DR::Run on;
        DR::Facts f = StaticLeadFacts(true);
        bool dropped = false;
        for (int i = 0; i < 40 && !dropped; ++i)
        {
            on.runMs += 1000;
            f.leadY = ((i / 8) % 2 == 0) ? 0.0f : 2.0f;
            dropped = !DR::StallNoMotionAllowsRun(on, f, 0.0f, 2.1f, 0.0f, why);
        }
        CHECK(!dropped);
        CHECK(std::fabs(on.noMotion.minMoveYd - 1.68f) < 1e-3f);
    }
    DR::SetTuning(DR::RunTuning{});
}

static void TestStallShortStepOffFarGoalUnchanged()
{
    DR::RunTuning tuned;
    tuned.stallShortStepOff = true;
    DR::SetTuning(tuned);
    DR::Run r;
    DR::Facts const f = StaticLeadFacts(true);
    std::string why;
    bool dropped = false;
    for (int i = 0; i < 40 && !dropped; ++i)
    {
        r.runMs += 1000;
        dropped = !DR::StallNoMotionAllowsRun(r, f, 50.0f, 0.0f, 0.0f, why);
    }
    CHECK(dropped);
    CHECK(std::fabs(r.noMotion.minMoveYd - st::kNoMotionMinMoveYd) < 1e-4f);
    CHECK(why.find(DR::Num(3.0f) + " yd") != std::string::npos);
    DR::SetTuning(DR::RunTuning{});
}

static void TestWalkToShortStepOffScaledProgress()
{
    // A short step-off that moves more than 80% of its distance but less than the walk's fixed 2 yd progress keeps the
    // walk alive while the key is on.
    DR::RunTuning tuned;
    tuned.stallShortStepOff = true;
    DR::SetTuning(tuned);
    DR::Run r;
    DR::Facts f = StaticLeadFacts(true);
    std::string order;
    for (int i = 0; i < 40 && r.state == DR::State::Running; ++i)
    {
        r.runMs += 1000;
        f.leadX = ((i / 8) % 2 == 0) ? 0.0f : 1.8f;
        DR::WalkTo(r, f, 0.0f, 2.1f, 0.0f, false, 1000, order, 1.0f, false);
    }
    CHECK(r.state == DR::State::Running);
    CHECK(std::fabs(r.noMotion.minMoveYd - 1.68f) < 1e-3f);
    DR::SetTuning(DR::RunTuning{});
}

static void TestStallShortStepOffPlannedAtWalkIssue()
{
    DR::RunTuning tuned;
    tuned.stallShortStepOff = true;
    DR::SetTuning(tuned);
    DR::Run r;
    DR::Facts f = StaticLeadFacts(true);
    std::string order;
    r.runMs += 1000;
    DR::WalkTo(r, f, 0.0f, 7.0f, 0.0f, false, 1000, order);
    f.leadY = 3.5f; // half of the walk done before the guard's first evaluation
    r.runMs += 1000;
    DR::WalkTo(r, f, 0.0f, 7.0f, 0.0f, false, 1000, order);
    CHECK(std::fabs(r.noMotion.minMoveYd - st::kNoMotionMinMoveYd) < 1e-4f);
    DR::SetTuning(DR::RunTuning{});
}

static void TestStallShortStepOffLiveToggle()
{
    DR::RunTuning tuned;
    tuned.stallShortStepOff = true;
    DR::Run r;
    DR::Facts const f = StaticLeadFacts(true);
    std::string why;
    DR::SetTuning(DR::RunTuning{});
    CHECK(DR::StallNoMotionAllowsRun(r, f, 0.0f, 2.1f, 0.0f, why));
    CHECK(std::fabs(r.noMotion.minMoveYd - st::kNoMotionMinMoveYd) < 1e-4f);
    DR::SetTuning(tuned);
    CHECK(DR::StallNoMotionAllowsRun(r, f, 0.0f, 2.1f, 0.0f, why));
    CHECK(std::fabs(r.noMotion.minMoveYd - 1.68f) < 1e-4f);
    DR::SetTuning(DR::RunTuning{});
    CHECK(DR::StallNoMotionAllowsRun(r, f, 0.0f, 2.1f, 0.0f, why));
    CHECK(std::fabs(r.noMotion.minMoveYd - st::kNoMotionMinMoveYd) < 1e-4f);
    DR::SetTuning(DR::RunTuning{});
}

static void TestStallShortStepOffPlannedHorizontal()
{
    DR::RunTuning tuned;
    tuned.stallShortStepOff = true;
    DR::SetTuning(tuned);
    DR::Run r;
    DR::Facts const f = StaticLeadFacts(true);
    std::string why;
    CHECK(DR::StallNoMotionAllowsRun(r, f, 0.0f, 2.1f, 3.0f, why));
    CHECK(std::fabs(r.noMotion.minMoveYd - 1.68f) < 1e-4f);
    DR::SetTuning(DR::RunTuning{});
}

static void TestGoalKey()
{
    CHECK(DR::StallGoalKey(1.0f, 2.0f, 3.0f) == DR::StallGoalKey(1.0f, 2.0f, 3.0f));
    CHECK(DR::StallGoalKey(1.0f, 2.0f, 3.0f) != DR::StallGoalKey(1.0f, 2.0f, 3.5f));
    // the path type read marks only a partial as partial
    DR::Run r;
    DR::NoteMovePathType(r, "move 1.0 2.0 3.0", 0x04);
    CHECK(r.walkPathPartial);
    DR::NoteMovePathType(r, "move 1.0 2.0 3.0", 0x00);
    CHECK(!r.walkPathPartial);
    DR::NoteMovePathType(r, "move 1.0 2.0 3.0 direct", 0x04);
    CHECK(!r.walkPathPartial);
}

static DR::Facts SkipAllowingFacts(bool guards)
{
    DR::Facts f = StaticLeadFacts(guards);
    f.pointFloorZ = [](float, float, float z) { return z; };
    return f;
}

static ai::DungeonPlan SingleStepPlan(ai::PlanStepKind kind, float x, float y, float z)
{
    ai::DungeonPlan plan;
    ai::PlanStep step;
    step.kind = kind;
    step.x = x;
    step.y = y;
    step.z = z;
    if (kind == ai::PlanStepKind::Pull)
        step.entries = {1};
    ai::NormalizePlanStep(step);
    plan.steps = {step};
    return plan;
}

static DR::Facts InSightTickFacts(float lx = 0.0f, float ly = 0.0f, float lz = 0.0f)
{
    DR::Facts f = SkipAllowingFacts(true);
    f.total = 1;
    f.alive = 1;
    f.carrier = "Tanky";
    f.seen = true;
    f.leadX = lx;
    f.leadY = ly;
    f.leadZ = lz;
    return f;
}

static void DrivePartialWalk(DR::Run& r, DR::Facts const& f, float x, float y, float z, int ticks = 140)
{
    std::string order;
    for (int i = 0; i < ticks && r.state == DR::State::Running && !r.strandDue; ++i)
    {
        r.runMs += 1000;
        order.clear();
        DR::WalkTo(r, f, x, y, z, false, 1000, order);
        if (!order.empty() && order.compare(0, 5, "move ") == 0)
            DR::NoteMovePathType(r, order, 0x04);
    }
}

static void DrivePartialTicks(DR::Run& r, DR::Facts const& f, int ticks = 160)
{
    for (int i = 0; i < ticks && r.state == DR::State::Running && !r.strandDue; ++i)
    {
        std::string const order = DR::Tick(r, f, 1000);
        if (!order.empty() && order.compare(0, 5, "move ") == 0)
            DR::NoteMovePathType(r, order, 0x04);
    }
}

static void TestPartialStallMoveSkipArmsTeleport()
{
    ai::DungeonPlan plan = SingleStepPlan(ai::PlanStepKind::Move, 50.0f, 0.0f, 0.0f);
    ai::PlanStep next;
    next.kind = ai::PlanStepKind::Move;
    next.x = 80.0f;
    next.y = 0.0f;
    next.z = 0.0f;
    ai::NormalizePlanStep(next);
    plan.steps.push_back(next);

    DR::Run r = DR::Start(&plan);
    DR::Facts f = InSightTickFacts();
    DrivePartialTicks(r, f);
    CHECK(r.state == DR::State::Running);
    CHECK(r.strandDue);
    CHECK(r.strandApproach);
    CHECK(r.strandPartial);
    CHECK(r.strandIdx == r.step);
    CHECK(EndsWith(r.note, "skipped by a teleport to its point"));
    CHECK(r.partialStall.stalled >= st::kPartialRouteMaxPartials);

    // Next tick with f.seen = true and the host landing read: must not cancel on visibility, and must dispatch the skip.
    f.rescueRead = true;
    f.rescueReadX = 50.0f;
    f.rescueReadY = 0.0f;
    f.rescueReadZ = 0.0f;
    std::string const rescueOrder = DR::Tick(r, f, 1000);
    CHECK(rescueOrder == "rescue from 0.0 0.0 0.0 to 50.0 0.0 0.0 skip");
    CHECK(r.approachSkips == 1);
    CHECK(r.strandOn);
    CHECK(!r.strandDue);

    // Settle on the landing: clears strandPartial and partialStall, ends the walk back, and advances to step 1.
    f.leadX = 50.0f;
    for (int i = 0; i < 6 && r.step == 0; ++i)
        (void)DR::Tick(r, f, 1000);
    CHECK(r.state == DR::State::Running);
    CHECK(r.strandStep == 0);
    CHECK(!r.strandPartial);
    CHECK(r.partialStall.stalled == 0 && r.partialStall.goalKey == 0);
    CHECK(!r.walkBack);
    CHECK(r.step == 1);

    // Also cover the StallPartialAnswerAllowsRun pause site directly (a partial answer arriving past the budget).
    DR::Run r2 = DR::Start(&plan);
    DR::Facts const f2 = SkipAllowingFacts(true);
    std::string order;
    for (int i = 0; i < 140 && r2.partialStall.stalled < st::kPartialRouteMaxPartials; ++i)
    {
        r2.runMs += 1000;
        order.clear();
        DR::WalkTo(r2, f2, 50.0f, 0.0f, 0.0f, false, 1000, order);
        if (!order.empty() && order.compare(0, 5, "move ") == 0)
            DR::NoteMovePathType(r2, order, 0x04);
    }
    CHECK(r2.partialStall.stalled == st::kPartialRouteMaxPartials);
    DR::NoteMovePathType(r2, "move 50.0 0.0 0.0", 0x04);
    r2.runMs += 1000;
    DR::WalkTo(r2, f2, 50.0f, 0.0f, 0.0f, false, 1000, order);
    CHECK(r2.state == DR::State::Running);
    CHECK(r2.strandDue);
    CHECK(r2.strandApproach);
    CHECK(r2.strandPartial);
    CHECK(r2.strandIdx == r2.step);
    CHECK(EndsWith(r2.note, "skipped by a teleport to its point"));
}

static void TestPartialStallMoveSkipInSightBoundedFailure()
{
    ai::DungeonPlan const plan = SingleStepPlan(ai::PlanStepKind::Move, 50.0f, 0.0f, 0.0f);

    // 1) Settle never reaches the point: counts each retry against approachSkips and pauses once spent.
    {
        DR::Run r = DR::Start(&plan);
        DR::Facts f = InSightTickFacts();
        DrivePartialTicks(r, f);
        CHECK(r.strandDue && r.strandPartial);
        f.rescueRead = true;
        f.rescueReadX = 50.0f;
        f.rescueReadY = 0.0f;
        f.rescueReadZ = 0.0f;
        int teleports = 0;
        for (int i = 0; i < 40 && r.state == DR::State::Running; ++i)
        {
            std::string const o = DR::Tick(r, f, 1000);
            if (o.compare(0, 12, "rescue from ") == 0)
                ++teleports;
        }
        CHECK(r.state == DR::State::Paused);
        CHECK(teleports == int(DR::kMaxApproachSkips));
        CHECK(r.approachSkips == DR::kMaxApproachSkips);
        CHECK(!r.strandDue);
        CHECK(!r.strandPartial);
    }

    // 2) Executor refuses every dispatch: bounded by kStrandTries, and a resume cannot arm another skip on the step.
    {
        DR::Run r = DR::Start(&plan);
        DR::Facts f = InSightTickFacts();
        DrivePartialTicks(r, f);
        CHECK(r.strandDue && r.strandPartial);
        f.rescueRead = true;
        f.rescueReadX = 50.0f;
        f.rescueReadY = 0.0f;
        f.rescueReadZ = 0.0f;
        int refusals = 0;
        for (int i = 0; i < 20 && r.state == DR::State::Running; ++i)
        {
            std::string const o = DR::Tick(r, f, 1000);
            if (o.compare(0, 12, "rescue from ") == 0)
            {
                DR::OrderRefused(r, o, "unreachable");
                ++refusals;
            }
        }
        CHECK(r.state == DR::State::Paused);
        CHECK(refusals == int(DR::kStrandTries));
        CHECK(r.strandTries == DR::kStrandTries);
        CHECK(!r.strandPartial);
        CHECK(DR::Resume(r));
        DrivePartialTicks(r, f);
        CHECK(r.state == DR::State::Paused);
        CHECK(!r.strandDue);
        CHECK(StartsWith(r.note, "stall:partial:"));
        CHECK(r.note.find("the step's teleport tries are spent") != std::string::npos);
    }

    // 3) Landing held by live hostiles: pauses without dispatching a teleport.
    {
        DR::Run r = DR::Start(&plan);
        DR::Facts f = InSightTickFacts();
        DrivePartialTicks(r, f);
        CHECK(r.strandDue && r.strandPartial);
        f.rescueRead = true;
        f.rescueReadX = 50.0f;
        f.rescueReadY = 0.0f;
        f.rescueReadZ = 0.0f;
        DR::StandPackReach hostile;
        hostile.entry = 1001;
        hostile.guid = 9001;
        hostile.x = 50.0f;
        hostile.y = 0.0f;
        hostile.z = 0.0f;
        hostile.reachYd = 10.0f;
        f.rescueReach = {hostile};
        std::string const o = DR::Tick(r, f, 1000);
        CHECK(o.empty());
        CHECK(r.state == DR::State::Paused);
        CHECK(!r.strandDue);
        CHECK(!r.strandPartial);
        CHECK(r.approachSkips == 0);
        CHECK(!r.skipRefusals.empty());
    }
}

static void TestPartialStallApproachHopVsOwnWalk()
{
    ai::DungeonPlan const plan = SingleStepPlan(ai::PlanStepKind::Move, 50.0f, 0.0f, 0.0f);

    // Out-of-sight approach hop sets hopWalk; coming into sight switches MoveStep to the step's own walk and clears it.
    {
        DR::Run r = DR::Start(&plan);
        DR::Facts f = InSightTickFacts(-30.0f, 0.0f, 0.0f);
        f.seen = false;
        f.approachRead = true;
        f.approachKnown = true;
        f.approachX = 20.0f;
        f.approachY = 0.0f;
        f.approachZ = 0.0f;
        std::string const hopOrder = DR::Tick(r, f, 1000);
        CHECK(hopOrder == "move 20.0 0.0 0.0");
        CHECK(r.hopWalk);

        f.seen = true;
        f.leadX = 15.0f;
        DrivePartialTicks(r, f);
        CHECK(r.state == DR::State::Running);
        CHECK(!r.hopWalk);
        CHECK(r.strandDue && r.strandApproach && r.strandPartial);

        f.rescueRead = true;
        f.rescueReadX = 50.0f;
        f.rescueReadY = 0.0f;
        f.rescueReadZ = 0.0f;
        CHECK(DR::Tick(r, f, 1000) == "rescue from 15.0 0.0 0.0 to 50.0 0.0 0.0 skip");
    }

    // Even if hopWalk stayed set from an earlier hop, WalkTo toward the step's own point does not match hopX/Y/Z.
    {
        DR::Run r = DR::Start(&plan);
        DR::Facts const f = SkipAllowingFacts(true);
        r.hopWalk = true;
        r.hopX = 20.0f;
        r.hopY = 0.0f;
        r.hopZ = 0.0f;
        DrivePartialWalk(r, f, 50.0f, 0.0f, 0.0f);
        CHECK(r.state == DR::State::Running);
        CHECK(r.strandDue && r.strandPartial);
    }

    // An actual active hop walk (walk matches hopX/Y/Z) must not take the move skip.
    {
        DR::Run r = DR::Start(&plan);
        DR::Facts const f = SkipAllowingFacts(true);
        r.hopWalk = true;
        r.hopX = 50.0f;
        r.hopY = 0.0f;
        r.hopZ = 0.0f;
        DrivePartialWalk(r, f, 50.0f, 0.0f, 0.0f);
        CHECK(r.state == DR::State::Paused);
        CHECK(!r.strandDue);
        CHECK(StartsWith(r.note, "stall:partial:"));
    }
}

static void TestPartialStallMatchesFullWalkGoal()
{
    // A detour on the same XY with a different Z must pause rather than teleporting to the step point.
    {
        ai::DungeonPlan const plan = SingleStepPlan(ai::PlanStepKind::Move, 50.0f, 0.0f, 0.0f);
        DR::Run r = DR::Start(&plan);
        r.detour = true;
        r.detourX = 50.0f;
        r.detourY = 0.0f;
        r.detourZ = 10.0f;
        DR::Facts const f = InSightTickFacts();
        DrivePartialTicks(r, f);
        CHECK(r.state == DR::State::Paused);
        CHECK(!r.strandDue);
        CHECK(StartsWith(r.note, "stall:partial:"));
    }

    // Any walk on the same XY whose Z differs from the step's goal must not arm the skip.
    {
        ai::DungeonPlan const plan = SingleStepPlan(ai::PlanStepKind::Move, 50.0f, 0.0f, 0.0f);
        DR::Run r = DR::Start(&plan);
        DR::Facts const f = SkipAllowingFacts(true);
        DrivePartialWalk(r, f, 50.0f, 0.0f, 10.0f);
        CHECK(r.state == DR::State::Paused);
        CHECK(!r.strandDue);
        CHECK(StartsWith(r.note, "stall:partial:"));
    }

    // Order-rounded coordinates (one decimal) still match the step's full XYZ goal.
    {
        ai::DungeonPlan const plan = SingleStepPlan(ai::PlanStepKind::Move, 50.04f, -12.36f, 3.14f);
        DR::Run r = DR::Start(&plan);
        DR::Facts const f = InSightTickFacts();
        DrivePartialTicks(r, f);
        CHECK(r.state == DR::State::Running);
        CHECK(r.strandDue && r.strandApproach && r.strandPartial);
    }

    // Swim-adjusted height (WalkGoalZ) still matches the step's full walk goal.
    {
        ai::DungeonPlan const plan = SingleStepPlan(ai::PlanStepKind::Move, 50.0f, 0.0f, 0.0f);
        DR::Run r = DR::Start(&plan);
        DR::Facts f = InSightTickFacts();
        f.swim = true;
        f.walkSwim = true;
        f.walkSwimX = 50.0f;
        f.walkSwimY = 0.0f;
        f.walkSwimPointZ = 0.0f;
        f.walkSwimZ = 6.24f;
        f.pointLiquid = [](float, float, float) { return true; };
        f.pointSwimWater = [](float, float, float) { return true; };
        DrivePartialTicks(r, f);
        CHECK(r.state == DR::State::Running);
        CHECK(r.strandDue && r.strandApproach && r.strandPartial);
    }
}

static void TestPartialStallMoveSkipSkipsUsedUp()
{
    ai::DungeonPlan const plan = SingleStepPlan(ai::PlanStepKind::Move, 50.0f, 0.0f, 0.0f);
    DR::Run r = DR::Start(&plan);
    r.approachSkips = DR::kMaxApproachSkips;
    DR::Facts const f = SkipAllowingFacts(true);
    DrivePartialWalk(r, f, 50.0f, 0.0f, 0.0f);
    CHECK(r.state == DR::State::Paused);
    CHECK(!r.strandDue);
    CHECK(StartsWith(r.note, "stall:partial:"));
    CHECK(r.note.find("approach skips used up") != std::string::npos);
    CHECK(!r.skipRefusals.empty());
}

static void TestPartialStallMoveSkipRefusedByPlayer()
{
    ai::DungeonPlan const plan = SingleStepPlan(ai::PlanStepKind::Move, 50.0f, 0.0f, 0.0f);
    DR::Run r = DR::Start(&plan);
    DR::Facts f = SkipAllowingFacts(true);
    DR::PlayerFact player;
    player.name = "Human";
    f.players.push_back(player);
    DrivePartialWalk(r, f, 50.0f, 0.0f, 0.0f);
    CHECK(r.state == DR::State::Paused);
    CHECK(!r.strandDue);
    CHECK(StartsWith(r.note, "stall:partial:"));
    CHECK(r.note.find("the skip is not taken: a real player") != std::string::npos);
    CHECK(!r.skipRefusals.empty());
}

static void TestPartialStallPullStepStillPauses()
{
    ai::DungeonPlan const plan = SingleStepPlan(ai::PlanStepKind::Pull, 50.0f, 0.0f, 0.0f);
    DR::Run r = DR::Start(&plan);
    DR::Facts const f = SkipAllowingFacts(true);
    DrivePartialWalk(r, f, 50.0f, 0.0f, 0.0f);
    CHECK(r.state == DR::State::Paused);
    CHECK(!r.strandDue);
    CHECK(StartsWith(r.note, "stall:partial:"));
    CHECK(r.skipRefusals.empty());
}

static void TestPartialStallExactPointNoMoveSkip()
{
    ai::DungeonPlan plan = SingleStepPlan(ai::PlanStepKind::Move, 50.0f, 0.0f, 0.0f);
    plan.steps[0].flags |= ai::kPlanFlagExact;
    DR::Run r = DR::Start(&plan);
    DR::Facts const f = InSightTickFacts();
    DrivePartialTicks(r, f);
    CHECK(r.state == DR::State::Paused);
    CHECK(!r.strandDue);
    CHECK(!r.strandPartial);
    CHECK(StartsWith(r.note, "stall:partial:"));
}

static void TestPartialStallReachedGoalCancelsSkip()
{
    ai::DungeonPlan plan = SingleStepPlan(ai::PlanStepKind::Move, 50.0f, 0.0f, 0.0f);
    ai::PlanStep next;
    next.kind = ai::PlanStepKind::Move;
    next.x = 80.0f;
    next.y = 0.0f;
    next.z = 0.0f;
    ai::NormalizePlanStep(next);
    plan.steps.push_back(next);

    // Clear landing read: the pending skip would dispatch and spend a skip unless the arrival cancels it.
    {
        DR::Run r = DR::Start(&plan);
        DR::Facts f = InSightTickFacts();
        DrivePartialTicks(r, f);
        CHECK(r.strandDue && r.strandPartial);
        f.leadX = 50.0f;
        f.rescueRead = true;
        f.rescueReadX = 50.0f;
        f.rescueReadY = 0.0f;
        f.rescueReadZ = 0.0f;
        std::string const order = DR::Tick(r, f, 1000);
        CHECK(order.empty());
        CHECK(r.state == DR::State::Running);
        CHECK(!r.strandDue && !r.strandPartial && !r.walkBack);
        CHECK(!r.strandOn);
        CHECK(r.approachSkips == 0);
        for (int i = 0; i < 4 && r.step == 0; ++i)
            (void)DR::Tick(r, f, 1000);
        CHECK(r.step == 1);
        CHECK(r.approachSkips == 0);
    }

    // Held landing read: the run must not pause on it after the lead bot reached the point.
    {
        DR::Run r = DR::Start(&plan);
        DR::Facts f = InSightTickFacts();
        DrivePartialTicks(r, f);
        CHECK(r.strandDue && r.strandPartial);
        f.leadX = 50.0f;
        f.rescueRead = true;
        f.rescueReadX = 50.0f;
        f.rescueReadY = 0.0f;
        f.rescueReadZ = 0.0f;
        DR::StandPackReach hostile;
        hostile.entry = 1001;
        hostile.guid = 9001;
        hostile.x = 50.0f;
        hostile.y = 0.0f;
        hostile.z = 0.0f;
        hostile.reachYd = 10.0f;
        f.rescueReach = {hostile};
        std::string const order = DR::Tick(r, f, 1000);
        CHECK(order.empty());
        CHECK(r.state == DR::State::Running);
        CHECK(!r.strandDue && !r.strandPartial);
        CHECK(r.approachSkips == 0);
        for (int i = 0; i < 4 && r.step == 0; ++i)
            (void)DR::Tick(r, f, 1000);
        CHECK(r.state == DR::State::Running);
        CHECK(r.step == 1);
    }
}

int main()
{
    TestNoMotionDropsAGoalWithoutMotion();
    TestNoMotionMovingResetsTheWindow();
    TestNoMotionNewGoalAndSubYardJitter();
    TestNoMotionMinMoveYdScales();
    TestNoMotionShortMoveCountsAsMotion();
    TestNoMotionThresholdFixedAtGoalStart();
    TestPartialBudget();
    TestPartialGain();
    TestPartialTruncatedRoute();
    TestTankStillDue();
    TestTankStillReasons();
    TestWalkToKeyOffIsUnchanged();
    TestNoMotionWaitsForTheChain();
    TestNoMotionDoesNotPreemptTheStandInSearch();
    TestNoMotionMotionClearsTheDrop();
    TestPartialWalkGetsItsBudget();
    TestPartialRefusedResendDoesNotLoop();
    TestPartialResumeGetsAFreshBudget();
    TestPartialKeyOffIgnoresAnswers();
    TestPartialAnswerKeyOffAndOn();
    TestPartialBudgetAndGoal();
    TestNoMotionWiringKeyOffAndOn();
    TestStallShortStepOffWiring();
    TestStallShortStepOffFarGoalUnchanged();
    TestWalkToShortStepOffScaledProgress();
    TestStallShortStepOffPlannedAtWalkIssue();
    TestStallShortStepOffLiveToggle();
    TestStallShortStepOffPlannedHorizontal();
    TestGoalKey();
    TestPartialStallMoveSkipArmsTeleport();
    TestPartialStallMoveSkipInSightBoundedFailure();
    TestPartialStallApproachHopVsOwnWalk();
    TestPartialStallMatchesFullWalkGoal();
    TestPartialStallMoveSkipSkipsUsedUp();
    TestPartialStallMoveSkipRefusedByPlayer();
    TestPartialStallPullStepStillPauses();
    TestPartialStallExactPointNoMoveSkip();
    TestPartialStallReachedGoalCancelsSkip();
    std::printf("test_karrz_stall_guards: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
