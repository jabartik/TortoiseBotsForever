#include "../ai/playerbot/AvoidAoePolicy.h"
#include "../ai/playerbot/policy/loot/CreatureAuraKeepoutPolicy.h"
#include "../ai/playerbot/policy/combat/LedgeHoldPolicy.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::AoeEscapeStep;
using ai::AoeWalkCrosses;
using ai::AoeLineExit;
using ai::AoeLineExitPick;
using ai::AoeFloorCircle;
using ai::AoeAuraClock;
using ai::AoeTankSpotPick;
using ai::AoeTrailWalks;
using ai::AoeEndNearSleeper;
using ai::AoeSleeper;
using ai::kAoeRangedAnchorYd;
using ai::kAoeTankAnchorYd;
using ai::AoeQueryBudget;
using ai::InsideAoeHazard;
using ai::AoeFallbackHeadings;
using ai::AoeHazardCircle;
using ai::AoeLanding;
using ai::AoePoint;
using ai::DamagingAreaTriggerEffect;
using ai::ChooseClearAoeLanding;
using ai::DynObjIsHostileHazard;
using ai::HazardsHoldMove;
using ai::IsAvoidableAoeRadius;
using ai::kAoeAtSourceTargetA;
using ai::kAoeAtSourceTargetB;
using ai::kAoeFallbackHeadings;
using ai::kAoeFallbackStepYd;
using ai::kAoeFallbackWideStepYd;
using ai::kMaxAoeAvoidRadiusYd;
using ai::kTrapHazardMarginYd;
using ai::kTrapScanRangeYd;
using ai::kMaxTankDragStepYd;
using ai::LandingInsideHazard;
using ai::ReachEndpoint;
using ai::MeleeAoeCandidates;
using ai::MeleeAoeLandingInRange;
using ai::RangedAoeCandidates;
using ai::RangedAoeLandingInRange;
using ai::TrapHazardRadius;
using ai::HarmlessTrapForMelee;
using ai::TriggerSpellMarksSpinHazard;
using ai::TriggerSpellMarksGroundHazard;
using ai::TankDragFitsCap;
using ai::TankDragStep;
using ai::TankLandingDragsTargetOut;

static void TestCloudWalk()
{
    std::vector<AoeHazardCircle> const clouds{{0, 0, 0, 8}};
    using Walk = ai::CloudWalk;
    AoePoint const outside{10, 0, 0}, inside{6, 0, 0};
    struct Row
    {
        AoePoint from, to;
        Walk expected;
        bool tank = false;
        AoePoint target{};
        float reach = 0.0f;
        bool rule = true;
    };
    Row const rows[] = {
        {outside, inside, Walk::Refuse},
        {outside, outside, Walk::Allow},
        {inside, {}, Walk::Allow},
        {outside, inside, Walk::Allow, true},
        {outside, inside, Walk::Allow, false, {}, 5},
        {outside, inside, Walk::FindMeleePoint, false, inside, 5},
        {outside, inside, Walk::Allow, false, {}, 0, false},
    };
    for (Row const& row : rows)
        for (bool healer : {false, true})
        {
            bool const enters = ai::CloudWalkEnters(row.rule && ai::CloudWalkAppliesTo(healer), clouds, row.from, row.to);
            auto const verdict = ai::CloudWalkFor(enters, row.tank, clouds, row.target, row.reach);
            CHECK(verdict == (healer ? Walk::Allow : row.expected));
        }

    auto friendly = clouds;
    friendly.front().friendlyCaster = true;
    CHECK(!ai::CloudWalkEnters(true, friendly, outside, inside));
    auto padded = clouds;
    padded.front().landOutYd = 1.5f;
    CHECK(ai::CloudWalkEnters(true, padded, {8.5f, 0, 0}, inside));
    ai::AoeAuraClock clock;
    ai::AoeFloorCircle(padded.front(), clock, true, 8.5f, 0.0f, 1000);
    CHECK(ai::CloudWalkEnters(true, padded, {8.5f, 0, 0}, inside));

    AoeHazardCircle corpse{20, 0, 0, 8};
    corpse.corpseCloud = true;
    corpse.landOutYd = 1.5f;
    std::vector<AoeHazardCircle> const adjacent{clouds.front(), corpse};
    CHECK(ai::CorpseCloudWalkEnters(adjacent, inside, {11, 0, 0}));
    CHECK(!ai::CorpseCloudWalkEnters(adjacent, {20, 0, 0}, {21, 0, 0}));
    CHECK(!ai::CorpseCloudWalkEnters(adjacent, {20, 0, 0}, outside));
    CHECK(!ai::CorpseCloudWalkEnters(adjacent, outside, inside));

    int reads = 0;
    AoePoint landing;
    CHECK(ai::FindCloudMeleePoint(clouds, inside, inside, 5, [&](AoePoint const& point)
    {
        ++reads;
        landing = point;
        return true;
    }));
    CHECK(reads == 1 && !LandingInsideHazard(clouds, landing.x, landing.y, landing.z));
    CHECK(std::hypot(landing.x - inside.x, landing.y - inside.y) < 5.0f);
    reads = 0;
    CHECK(!ai::FindCloudMeleePoint(clouds, {15, 0, 0}, inside, 5, [&](AoePoint const&) { ++reads; return false; }));
    CHECK(reads == 4);
}

static void TestCloudFollow()
{
    std::vector<AoeHazardCircle> clouds{{0, 0, 0, 8}};
    clouds.front().landOutYd = 1.5f;
    AoePoint const slot{4, 0, 0}, leader{2, 0, 0};
    struct Row
    {
        AoePoint from, to;
        float reach, sightLimit;
        std::optional<float> stopX;
        bool twoClouds = false;
    };
    Row const rows[] = {
        {{42, 0, 0}, slot, 5, 42, 9.5f},
        {{42, 0, 0}, {20, 0, 0}, 5, 42, std::nullopt},
        {{20, 0, 0}, slot, 5, 42, 9.5f},
        {{9.5f, 0, 0}, slot, 5, 42, 9.5f},
        {{40, 0, 0}, slot, 30, 0, 9.5f},
        {{40, 0, 0}, slot, 30, 40, 32.0f},
        {{25, 0, 0}, slot, 30, 12, 12.0f},
        {{40, 0, 0}, slot, 30, 18, 24.0f, true},
    };
    for (Row const& row : rows)
        for (bool healer : {false, true})
        {
            auto circles = clouds;
            if (row.twoClouds)
                circles.push_back({20, 0, 0, 4});
            std::optional<AoePoint> stop;
            if (ai::CloudWalkEnters(ai::CloudWalkAppliesTo(healer), circles, row.from, row.to))
                stop = ai::CloudFollowStopOnSegment(circles, row.from, row.to, [&](AoePoint point)
                {
                    return ai::CloudFollowInReachAndSight(point, leader, row.reach,
                        [&](AoePoint inSight) { return inSight.x <= row.sightLimit; });
                });
            if (healer || !row.stopX)
                CHECK(!stop);
            else
                CHECK(stop && std::fabs(stop->x - *row.stopX) < 0.01f);
        }
    CHECK(!ai::CloudFollowStopOnSegment(clouds, {42, 0, 0}, {20, 0, 0}, [](AoePoint) { return false; }));
}

// #1265: the ledge hold over the step out of a ground effect or a mine. The line runs along y = 115, the near side is north of it.
static ai::LedgeHold LedgeLine()
{
    ai::LedgeHold line;
    CHECK(ai::LedgeHoldFromText("190 115 215 115", line));
    return line;
}

static bool StepCrosses(ai::LedgeHold const& line, float fx, float fy, float tx, float ty)
{
    ai::LedgeHoldXY const from{fx, fy};
    return ai::LedgeHoldStepOutCrosses(line, from, std::vector<ai::LedgeHoldXY>{ai::LedgeHoldXY{tx, ty}});
}

// The widened search as the host runs it: the ring at three step lengths, the landings over the line left out before the pick.
static int SearchStepOut(ai::LedgeHold const& line, float bx, float by, AoeHazardCircle const& cloud,
    std::vector<AoeLanding> const& offered, AoeLanding& out)
{
    std::vector<AoeLanding> landings;
    for (AoeLanding const& l : offered)
        if (!StepCrosses(line, bx, by, l.x, l.y))
            landings.push_back(l);
    int const pick = ChooseClearAoeLanding(std::vector<AoeHazardCircle>(), cloud, landings.data(), int(landings.size()));
    if (pick >= 0)
        out = landings[pick];
    return pick;
}

static void TestLedgeStepOutStrictLine()
{
    ai::LedgeHold const line = LedgeLine();
    CHECK(StepCrosses(line, 200.0f, 120.8f, 196.4f, 112.0f));      // the first step out of the cloud, 3 yd over the line
    CHECK(StepCrosses(line, 196.4f, 112.0f, 196.9f, 101.4f));      // the second one: farther out from past the line
    CHECK(!StepCrosses(line, 200.0f, 129.3f, 211.9f, 129.3f));     // along the line
    CHECK(!StepCrosses(line, 196.4f, 112.0f, 200.0f, 121.0f));     // already over the line: the way back
    CHECK(!StepCrosses(line, 196.4f, 112.0f, 206.0f, 112.0f));     // already over the line: not farther out
    CHECK(StepCrosses(line, 196.4f, 112.0f, 196.4f, 111.4f));      // already over the line: 0.6 yd farther out
    CHECK(!StepCrosses(line, 200.0f, 121.0f, 200.0f, 114.6f));     // 0.4 yd over
    CHECK(StepCrosses(line, 200.0f, 121.0f, 200.0f, 114.4f));      // 0.6 yd over: strict, not the 3 yd route margin
    // A route that dips over the line and comes back.
    CHECK(ai::LedgeHoldStepOutCrosses(line, ai::LedgeHoldXY{200.0f, 121.0f},
        std::vector<ai::LedgeHoldXY>{ai::LedgeHoldXY{200.0f, 113.0f}, ai::LedgeHoldXY{205.0f, 121.0f}}));
    // Key off or a row without a line: nothing is refused.
    CHECK(!StepCrosses(ai::LedgeHold(), 200.0f, 120.8f, 196.4f, 112.0f));
}

static void TestLedgeStepOutSearch()
{
    ai::LedgeHold const line = LedgeLine();
    AoeHazardCircle const cloud{200.0f, 121.0f, 0.0f, 8.0f};
    // South landing first, north one clear: north is picked. Only south ones: none, he stays.
    AoeLanding out;
    CHECK(SearchStepOut(line, 200.0f, 121.0f, cloud, {{200.0f, 111.0f, 0.0f}, {200.0f, 131.0f, 0.0f}}, out) >= 0);
    CHECK(out.y == 131.0f);
    CHECK(SearchStepOut(line, 200.0f, 121.0f, cloud, {{200.0f, 111.0f, 0.0f}, {203.0f, 110.0f, 0.0f}}, out) == -1);
    // The whole ring from 6 yd north of the line: every pick there is stays north of it.
    float headings[kAoeFallbackHeadings] = {};
    AoeFallbackHeadings(headings);
    std::vector<AoeLanding> ring;
    for (int i = 0; i < kAoeFallbackHeadings; ++i)
    {
        int const h = (i + 3 * kAoeFallbackHeadings / 4) % kAoeFallbackHeadings;       // south first
        ring.push_back({200.0f + kAoeFallbackStepYd * std::cos(headings[h]), 121.0f + kAoeFallbackStepYd * std::sin(headings[h]), 0.0f});
    }
    CHECK(kAoeFallbackStepYd > 8.0f);
    CHECK(SearchStepOut(line, 200.0f, 121.0f, cloud, ring, out) >= 0);
    CHECK(out.y >= 114.5f);
}

// The widened search from 1 yd inside the line, 7 yd from the centre of an 8 yd cloud: walls stop every step of 8 yd and more that
// does not cross the line, so the only way out is a short step away from the line.
static void TestLedgeStepOutShortRing()
{
    ai::LedgeHold const line = LedgeLine();
    AoeHazardCircle const cloud{200.0f, 109.0f, 0.0f, 8.0f};
    float const steps[3] = {8.0f, kAoeFallbackStepYd, kAoeFallbackWideStepYd};
    float headings[kAoeFallbackHeadings] = {};
    AoeFallbackHeadings(headings);
    bool leftOut = false;
    bool armed = true;
    std::vector<float> searched;
    AoeLanding walked;
    auto collect = [&](float stepYd, std::vector<AoeLanding>& out)
    {
        searched.push_back(stepYd);
        for (int i = 0; i < kAoeFallbackHeadings; ++i)
        {
            float const x = 200.0f + stepYd * std::cos(headings[i]), y = 116.0f + stepYd * std::sin(headings[i]);
            if (armed && StepCrosses(line, 200.0f, 116.0f, x, y))
                leftOut = true;
            else if (stepYd < 8.0f)                     // the walls
                out.push_back({x, y, 0.0f});
        }
    };
    auto dispatch = [&](AoeLanding const& l) { walked = l; return ai::AoeDispatch::Moved; };
    std::vector<AoeHazardCircle> const none;
    CHECK(ai::AoeRingSearch(none, cloud, steps, leftOut, collect, dispatch));
    CHECK(walked.y >= 115.0f && walked.y > 117.0f);
    CHECK(searched.size() == 5 && searched[3] == 3.0f && searched[4] == 6.0f);
    // Without a line nothing is left out and the search is the three steps, as before.
    searched.clear();
    leftOut = false;
    armed = false;
    CHECK(!ai::AoeRingSearch(none, cloud, steps, leftOut, collect, dispatch));
    CHECK(searched.size() == 3);
}

// A mine's ring too: the member at (200,116), the line at y = 115, the mine north-west of him, walls on the safe side. The exit
// east along the line is 3.4 yd out of the ring, under every usual step.
static void TestLedgeStepOutShortRingForAMine()
{
    ai::LedgeHold const line = LedgeLine();
    AoeHazardCircle const mine{195.0f, 127.8f, 0.0f, 14.5f};
    float const steps[3] = {8.0f, kAoeFallbackStepYd, kAoeFallbackWideStepYd};
    float headings[kAoeFallbackHeadings] = {};
    AoeFallbackHeadings(headings);
    bool leftOut = false;
    AoeLanding walked;
    std::vector<float> searched;
    auto collect = [&](float stepYd, std::vector<AoeLanding>& out)
    {
        searched.push_back(stepYd);
        for (int i = 0; i < kAoeFallbackHeadings; ++i)
        {
            float const x = 200.0f + stepYd * std::cos(headings[i]), y = 116.0f + stepYd * std::sin(headings[i]);
            if (StepCrosses(line, 200.0f, 116.0f, x, y))
                leftOut = true;
            else if (stepYd < 8.0f && std::fabs(y - 116.0f) < 0.5f)   // the walls: only straight along the line, only short
                out.push_back({x, y, 0.0f});
        }
    };
    auto dispatch = [&](AoeLanding const& l) { walked = l; return ai::AoeDispatch::Moved; };
    CHECK(ai::AoeRingSearch(std::vector<AoeHazardCircle>(), mine, steps, leftOut, collect, dispatch));
    CHECK(searched.size() == 5 && walked.x > 203.4f && walked.y >= 115.0f);
}

// A step out on a row with a line may be refused at its launch: it breaks a cast only once it has launched.
static void TestLedgeStepOutDefersCastCut()
{
    CHECK(ai::LedgeHoldDefersCastCut(ai::LedgeHoldGate::StepOut, true));
    CHECK(!ai::LedgeHoldDefersCastCut(ai::LedgeHoldGate::StepOut, false));   // key off, no line, an exempt member: as before
    CHECK(!ai::LedgeHoldDefersCastCut(ai::LedgeHoldGate::Route, true));
    CHECK(!ai::LedgeHoldDefersCastCut(ai::LedgeHoldGate::None, true));       // out of magma, Blink, a player's order
}

// A picked landing whose dispatch is refused over the line (the path was rewritten): the next one, at most three.
static void TestLedgeStepOutNextPick()
{
    AoeHazardCircle const cloud{0.0f, 0.0f, 0.0f, 5.0f};
    float const steps[3] = {8.0f, kAoeFallbackStepYd, kAoeFallbackWideStepYd};
    std::vector<AoeHazardCircle> const none;
    std::vector<float> dispatched;
    bool leftOut = false;
    auto collect = [&](float stepYd, std::vector<AoeLanding>& out) { out.push_back({stepYd, 0.0f, 0.0f}); };
    auto third = [&](AoeLanding const& l)
    {
        dispatched.push_back(l.x);
        return dispatched.size() < 3 ? ai::AoeDispatch::OverLine : ai::AoeDispatch::Moved;
    };
    CHECK(ai::AoeRingSearch(none, cloud, steps, leftOut, collect, third));
    CHECK(leftOut && dispatched.size() == 3 && dispatched[0] == 8.0f && dispatched[2] == kAoeFallbackWideStepYd);
    // Never more than three in one ring (the refusals left landings out, so the short ring follows with three of its own).
    dispatched.clear();
    leftOut = false;
    auto many = [&](float stepYd, std::vector<AoeLanding>& out)
    {
        for (int i = 0; i < 5; ++i)
            out.push_back({stepYd + float(i), 0.0f, 0.0f});
    };
    auto never = [&](AoeLanding const& l) { dispatched.push_back(l.x); return ai::AoeDispatch::OverLine; };
    CHECK(!ai::AoeRingSearch(none, cloud, steps, leftOut, many, never));
    CHECK(dispatched.size() == 6);
    // Any other refusal ends the search at once, as before.
    dispatched.clear();
    leftOut = false;
    auto refused = [&](AoeLanding const& l) { dispatched.push_back(l.x); return ai::AoeDispatch::Refused; };
    CHECK(!ai::AoeRingSearch(none, cloud, steps, leftOut, many, refused));
    CHECK(dispatched.size() == 1 && !leftOut);
}

// h-test9-q step 203 (#1265): a member 3.5 yd from a ghoul's cloud on a row with a ledge line. The move refused the first landing
// for a reason that was not the line, the search ended there, and he stood in the cloud until he died.
static void TestLedgeStepOutNextSide()
{
    ai::LedgeHold const line = LedgeLine();
    AoeHazardCircle const cloud{200.0f, 121.5f, 0.0f, 5.0f};
    float const steps[3] = {6.0f, kAoeFallbackStepYd, kAoeFallbackWideStepYd};
    float headings[kAoeFallbackHeadings] = {};
    AoeFallbackHeadings(headings);
    std::vector<AoeHazardCircle> const none;
    bool leftOut = false;
    auto collect = [&](float stepYd, std::vector<AoeLanding>& out)
    {
        for (int i = 0; i < kAoeFallbackHeadings; ++i)
        {
            float const x = 200.0f + stepYd * std::cos(headings[i]), y = 125.0f + stepYd * std::sin(headings[i]);
            if (StepCrosses(line, 200.0f, 125.0f, x, y))
                leftOut = true;
            else
                out.push_back({x, y, 0.0f});
        }
    };
    std::vector<AoeLanding> dispatched;
    auto eastRefused = [&](AoeLanding const& l)
    {
        dispatched.push_back(l);
        return l.x > 200.5f ? ai::AoeDispatch::Refused : ai::AoeDispatch::Moved;
    };
    CHECK(ai::AoeRingSearch(none, cloud, steps, leftOut, collect, eastRefused));
    CHECK(leftOut && dispatched.size() == 3 && dispatched[0].x > 205.0f && dispatched.back().x < 200.0f);
    // Each refused landing takes its neighbours with it, and the search gives up after kAoeLineRefusedTries.
    dispatched.clear();
    leftOut = false;
    auto never = [&](AoeLanding const& l) { dispatched.push_back(l); return ai::AoeDispatch::Refused; };
    CHECK(!ai::AoeRingSearch(none, cloud, steps, leftOut, collect, never));
    CHECK(int(dispatched.size()) == ai::kAoeLineRefusedTries);
    for (std::size_t i = 1; i < dispatched.size(); ++i)
        CHECK(std::hypot(dispatched[i].x - dispatched[i - 1].x, dispatched[i].y - dispatched[i - 1].y) > ai::kAoeLineRefusedApartYd);
}

// The extra sides take a landing by an idle pack last; the first pick is chosen as before.
static void TestLedgeStepOutIdlePackLast()
{
    AoeHazardCircle const cloud{0.0f, 0.0f, 0.0f, 5.0f};
    float const steps[3] = {8.0f, kAoeFallbackStepYd, kAoeFallbackWideStepYd};
    std::vector<AoeHazardCircle> const none;
    auto collect = [&](float stepYd, std::vector<AoeLanding>& out)
    {
        if (stepYd != 8.0f)
            return;
        out.push_back({8.0f, 0.0f, 0.0f, 0, 0.0f, true});   // the first pick, by a pack as before
        out.push_back({0.0f, 8.0f, 0.0f, 0, 0.0f, true});
        out.push_back({-8.0f, 0.0f, 0.0f, 0, 0.0f, false});
    };
    std::vector<float> dispatched;
    bool leftOut = true;
    auto first = [&](AoeLanding const& l)
    {
        dispatched.push_back(l.x);
        return dispatched.size() < 2 ? ai::AoeDispatch::Refused : ai::AoeDispatch::Moved;
    };
    CHECK(ai::AoeRingSearch(none, cloud, steps, leftOut, collect, first));
    CHECK(dispatched.size() == 2 && dispatched[0] == 8.0f && dispatched[1] == -8.0f);
    // With nothing else clear the landing by the pack is still taken.
    AoeLanding const only[1] = {{0.0f, 8.0f, 0.0f, 0, 0.0f, true}};
    CHECK(ChooseClearAoeLanding(none, cloud, only, 1, true) == 0);
}

// The walk under way is stopped at the pick as before, except on a row with a ledge line.
static void TestLedgeStepOutLeavesTheWalk()
{
    CHECK(ai::AoeStepStopsAtPick(false));
    CHECK(!ai::AoeStepStopsAtPick(true));
}

// A step that found no way: again after a second for the first three tries, then every three seconds.
static void TestLedgeStepOutRetryClock()
{
    ai::AoeStayClock clock;
    CHECK(!ai::AoeStayBackedOff(clock, 500));
    std::uint32_t now = 1000;
    for (int i = 1; i <= 3; ++i, now += 1000)
    {
        ai::AoeStayNote(clock, false, now);
        CHECK(ai::AoeStayBackedOff(clock, now + 999) && !ai::AoeStayBackedOff(clock, now + 1000));
    }
    for (int i = 4; i <= 6; ++i, now += 3000)
    {
        ai::AoeStayNote(clock, false, now);
        CHECK(ai::AoeStayBackedOff(clock, now + 2999) && !ai::AoeStayBackedOff(clock, now + 3000));
    }
    ai::AoeStayNote(clock, true, now);                        // a step that launched
    CHECK(!ai::AoeStayBackedOff(clock, now));
    for (int i = 0; i < 4; ++i)
        ai::AoeStayNote(clock, false, now);
    ai::AoeStayNote(clock, false, now + ai::kAoeStayResetMs); // another effect, long after
    CHECK(clock.fails == 1);
}

// A landing whose launch the core dropped (duration 0): the next one, and the line left nothing out.
static void TestLedgeStepOutNextAfterNoLaunch()
{
    AoeHazardCircle const cloud{0.0f, 0.0f, 0.0f, 5.0f};
    float const steps[3] = {8.0f, kAoeFallbackStepYd, kAoeFallbackWideStepYd};
    std::vector<AoeHazardCircle> const none;
    std::vector<float> dispatched;
    bool leftOut = false;
    auto collect = [&](float stepYd, std::vector<AoeLanding>& out) { out.push_back({stepYd, 0.0f, 0.0f}); };
    auto second = [&](AoeLanding const& l)
    {
        dispatched.push_back(l.x);
        return dispatched.size() < 2 ? ai::AoeDispatch::NotLaunched : ai::AoeDispatch::Moved;
    };
    CHECK(ai::AoeRingSearch(none, cloud, steps, leftOut, collect, second));
    CHECK(!leftOut && dispatched.size() == 2 && dispatched[1] == kAoeFallbackStepYd);
    dispatched.clear();
    auto never = [&](AoeLanding const& l) { dispatched.push_back(l.x); return ai::AoeDispatch::NotLaunched; };
    CHECK(!ai::AoeRingSearch(none, cloud, steps, leftOut, collect, never));
    CHECK(!leftOut && dispatched.size() == 3);                  // at most three, and no short ring: the line left nothing out
}

static void TestLedgeStepOutGate()
{
    using ai::LedgeHoldGate;
    using ai::LedgeHoldGateFor;
    //                     exact  hazard liquid blink  player
    CHECK(LedgeHoldGateFor(false, true,  false, false, false) == LedgeHoldGate::StepOut);  // avoid aoe
    CHECK(LedgeHoldGateFor(true,  true,  false, false, false) == LedgeHoldGate::StepOut);  // a mine's route
    CHECK(LedgeHoldGateFor(true,  false, false, false, false) == LedgeHoldGate::StepOut);
    CHECK(LedgeHoldGateFor(false, true,  true,  false, false) == LedgeHoldGate::None);     // leaving magma: at once, line or not
    CHECK(LedgeHoldGateFor(false, false, false, true,  false) == LedgeHoldGate::None);     // Blink
    CHECK(LedgeHoldGateFor(false, false, false, false, true)  == LedgeHoldGate::None);     // a player's order
    CHECK(LedgeHoldGateFor(false, false, false, false, false) == LedgeHoldGate::Route);    // every other walk, as before
    CHECK(ai::LedgeHoldStepOutExempt(false, false, false, false));   // dead
    CHECK(ai::LedgeHoldStepOutExempt(true, true, false, false));     // feared or confused
    CHECK(ai::LedgeHoldStepOutExempt(true, false, true, false));     // in the pit
    CHECK(ai::LedgeHoldStepOutExempt(true, false, false, true));     // no floor under him
    CHECK(!ai::LedgeHoldStepOutExempt(true, false, false, false));
}

static void TestLedgeStepOutStayLine()
{
    CHECK(ai::LedgeHoldStayLineDue(false, 0, 100));
    CHECK(!ai::LedgeHoldStayLineDue(true, 1000, 2999));
    CHECK(ai::LedgeHoldStayLineDue(true, 1000, 3000));
    CHECK(ai::LedgeHoldStayLineDue(true, 0xFFFFFF00u, 2000u));       // a wrapped clock
}

// ---- #1265, AiPlayerbot.AvoidAoePackGuard: the step out of a cloud neither lands by nor walks past an idle pack ----

// The widened search as MovementAction::StrafeToSafety runs it: sixteen headings at the step and the two wider ones, each a
// straight walk from the bot; with the guard a walk that wakes a sleeper is no candidate and the shortest exit wins.
template <class Sees>
static bool RingPick(AoePoint const& bot, AoeHazardCircle const& cloud, std::vector<ai::AoeSleeper> const& sleepers,
    bool guard, Sees sees, AoePoint& out)
{
    float headings[kAoeFallbackHeadings] = {};
    AoeFallbackHeadings(headings);
    std::vector<AoeLanding> landings;
    for (float const stepYd : {6.0f, kAoeFallbackStepYd, kAoeFallbackWideStepYd})
        for (float const heading : headings)
        {
            AoePoint const to{bot.x + stepYd * std::cos(heading), bot.y + stepYd * std::sin(heading), bot.z};
            std::vector<AoePoint> const way{bot, to};
            if (guard && ai::AoeWalkWakes(sleepers, way, sees))
                continue;
            AoeLanding landing{to.x, to.y, to.z};
            landing.exitYd = guard ? ai::AoeExitYd(cloud, way) : 0.0f;
            landings.push_back(landing);
        }
    int const pick = ChooseClearAoeLanding({cloud}, cloud, landings.data(), int(landings.size()));
    if (pick < 0)
        return false;
    out = AoePoint{landings[pick].x, landings[pick].y, landings[pick].z};
    return true;
}

static bool SeesAll(std::size_t, AoePoint const&) { return true; }

static void TestPackLastResort()
{
    AoePoint const from{0.0f, 0.0f, 0.0f};
    // (a) A party member outside every effect: the tank first, else the nearest, within 30 yd.
    std::vector<ai::AoeMember> const party{{{8.0f, 0.0f, 0.0f}, false}, {{20.0f, 0.0f, 0.0f}, true}, {{0.0f, 40.0f, 0.0f}, false}};
    auto const any = [](ai::AoeMember const&) { return true; };
    CHECK(ai::AoePickMember(party, from, any) == 1);
    CHECK(ai::AoePickMember(party, from, [](ai::AoeMember const& m) { return !m.tank; }) == 0);
    CHECK(ai::AoePickMember(party, from, [](ai::AoeMember const& m) { return m.pos.y > 30.0f; }) == -1); // 40 yd
    CHECK(ai::AoePickMember(party, from, [](ai::AoeMember const&) { return false; }) == -1);

    // The walk towards him stops at the first 3 yd sample clear of every effect, not on his spot: a healer walking to the
    // tank stays out of cleave range, and a tank walking to the healer does not carry his mobs there.
    AoeHazardCircle const under{0.0f, 0.0f, 0.0f, 5.0f};
    auto const clearOfCloud = [&under](AoePoint const& p) { return !ai::InsideAoeHazard(under, p.x, p.y, p.z); };
    AoePoint stop;
    CHECK(ai::AoeFirstClearOnWay({from, AoePoint{24.0f, 0.0f, 0.0f}}, clearOfCloud, stop)); // the healer, to the tank
    CHECK(stop.x >= 5.0f && stop.x <= 8.0f && 24.0f - stop.x >= 15.0f);
    CHECK(ai::AoeFirstClearOnWay({from, AoePoint{0.0f, 2.0f, 0.0f}, AoePoint{0.0f, 29.0f, 0.0f}}, clearOfCloud, stop)); // the tank
    CHECK(stop.y >= 5.0f && stop.y <= 8.0f);
    // A second effect on the way is passed over; a way that never comes clear is no way.
    AoeHazardCircle const second{7.0f, 0.0f, 0.0f, 3.0f};
    CHECK(ai::AoeFirstClearOnWay({from, AoePoint{24.0f, 0.0f, 0.0f}},
        [&](AoePoint const& p) { return clearOfCloud(p) && !ai::InsideAoeHazard(second, p.x, p.y, p.z); }, stop));
    CHECK(stop.x >= 10.0f && stop.x <= 13.0f);
    CHECK(!ai::AoeFirstClearOnWay({from, AoePoint{3.0f, 0.0f, 0.0f}}, clearOfCloud, stop));

    // Never onto the member himself: the only clear sample of a tank 6 yd off is his spot, so there is no stop at all.
    CHECK(!ai::AoeFirstClearOnWay({from, AoePoint{6.0f, 0.0f, 0.0f}}, clearOfCloud, stop));
    CHECK(!ai::AoeFirstClearOnWay({from, AoePoint{9.0f, 0.0f, 0.0f}}, clearOfCloud, stop)); // clear only from 5 yd: within 5 of him
    CHECK(ai::AoeFirstClearOnWay({from, AoePoint{14.0f, 0.0f, 0.0f}}, clearOfCloud, stop) && 14.0f - stop.x >= 5.0f);

    // (b) The same ways without the 2 yd margin, still outside every real wake range.
    std::vector<ai::AoeSleeper> const sleeper{{16.0f, 0.0f, 0.0f, 9.0f}};
    std::vector<AoePoint> const band{from, AoePoint{6.0f, 0.0f, 0.0f}}; // 10 yd from it: in the margin
    CHECK(ai::AoeWalkWakes(sleeper, band, SeesAll));
    CHECK(!ai::AoeWalkWakes(sleeper, band, SeesAll, 0.0f));
    CHECK(ai::AoeWalkWakes(sleeper, {from, AoePoint{8.0f, 0.0f, 0.0f}}, SeesAll, 0.0f)); // 8 yd: it wakes

    // The order: in a fight a member, then the margin-less ways, then the own trail; out of one the trail first.
    std::string tried;
    auto const run = [&tried](bool inFight, bool member, bool noMargin, bool trail)
    {
        tried.clear();
        return ai::AoeLastResortRun(inFight, [&] { tried += 'm'; return member; }, [&] { tried += 'n'; return noMargin; },
            [&] { tried += 't'; return trail; });
    };
    CHECK(run(true, true, true, true) == ai::AoeLastResort::Member && tried == "m");
    CHECK(run(true, false, true, true) == ai::AoeLastResort::NoMargin && tried == "mn");
    CHECK(run(true, false, false, true) == ai::AoeLastResort::Trail && tried == "mnt");
    CHECK(run(false, true, true, true) == ai::AoeLastResort::Trail && tried == "t");
    CHECK(run(false, false, true, false) == ai::AoeLastResort::NoMargin && tried == "tmn");
    // (c) Nothing: it stays.
    CHECK(run(true, false, false, false) == ai::AoeLastResort::Stays);

    // The shortest exit is shortest by half a yard or it is not: the 6 yd step is not given up for rounding.
    AoeHazardCircle const cloud{0.0f, 0.0f, 0.0f, 5.0f};
    std::vector<AoeLanding> rounding{{6.0f, 0.0f, 0.0f}, {12.0f, 0.0f, 0.0f}, {0.0f, 6.0f, 0.0f}};
    rounding[0].exitYd = 5.000001f;
    rounding[1].exitYd = 5.0f;
    rounding[2].exitYd = 2.0f;
    CHECK(ChooseClearAoeLanding({cloud}, cloud, rounding.data(), 2) == 0);
    CHECK(ChooseClearAoeLanding({cloud}, cloud, rounding.data(), 3) == 2); // a real shorter exit still wins
    int long_steps = 0;
    for (int n = 0; n < 200; ++n)
    {
        AoePoint const bot{std::fmod(n * 0.37f, 4.0f) - 2.0f, std::fmod(n * 0.59f, 4.0f) - 2.0f, 0.0f};
        AoePoint to;
        if (!RingPick(bot, cloud, {}, true, SeesAll, to) || std::hypot(to.x - bot.x, to.y - bot.y) > 6.1f)
            ++long_steps;
    }
    CHECK(long_steps == 0);
    std::cout << "  [PASS] the last resort: a member, then no margin, then stay; the 6 yd step holds\n";
}

// What the launch is judged by (the route the dispatch really hands the core), sight round a corner, a flyer's height.
static void TestPackLaunch()
{
    AoePoint const from{0.0f, 0.0f, 0.0f};
    std::vector<ai::AoeSleeper> const pack{{10.0f, 8.0f, 0.0f, 9.0f}};
    AoeHazardCircle const cloud{-12.0f, 0.0f, 0.0f, 4.0f};
    auto const endHurts = [&cloud](AoePoint const& p) { return ai::InsideAoeHazard(cloud, p.x, p.y, p.z); };
    auto const wakes = [&pack](std::vector<AoePoint> const& way) { return ai::AoeWalkWakes(pack, way, SeesAll); };
    // The judged landing was clean; the dispatched route is another one (a cached way through the pack): not launched.
    CHECK(ai::AoeLaunchAllowed(from, {from, AoePoint{0.0f, -6.0f, 0.0f}}, endHurts, wakes));
    CHECK(!ai::AoeLaunchAllowed(from, {from, AoePoint{10.0f, 2.0f, 0.0f}, AoePoint{0.0f, -6.0f, 0.0f}}, endHurts, wakes));
    CHECK(!ai::AoeLaunchAllowed(from, {from, AoePoint{-12.0f, 0.0f, 0.0f}}, endHurts, wakes)); // ends in an effect
    // The core starts at the mover: the first vertex is not walked. A lone point is walked straight.
    CHECK(ai::AoeLaunchAllowed(from, {AoePoint{10.0f, 2.0f, 0.0f}, AoePoint{0.0f, -6.0f, 0.0f}}, endHurts, wakes));
    CHECK(!ai::AoeLaunchAllowed(from, {AoePoint{10.0f, 4.0f, 0.0f}}, endHurts, wakes));
    CHECK(!ai::AoeLaunchAllowed(from, {}, endHurts, wakes));

    // The pack read is the guard's own: the first decision reads, then once a second.
    CHECK(ai::AoeEnemyReadDue(0, 5));
    CHECK(!ai::AoeEnemyReadDue(5000, 5999));
    CHECK(ai::AoeEnemyReadDue(5000, 6000));

    // Round a corner: walking sideways into the sight of a mob whose range the bot is already inside wakes it, though no
    // step is nearer. One that sees the bot already may be walked away from.
    std::vector<ai::AoeSleeper> const hidden{{10.0f, 0.0f, 0.0f, 16.5f}};
    std::vector<AoePoint> const out{from, AoePoint{-1.7f, 6.0f, 0.0f}};
    CHECK(ai::AoeWalkWakes(hidden, out, [](std::size_t, AoePoint const& p) { return p.y > 3.0f; }));
    CHECK(!ai::AoeWalkWakes(hidden, out, SeesAll));
    // A flyer's height limit is its own: 7 yd above is in reach of it.
    std::vector<ai::AoeSleeper> const flyer{{10.0f, 0.0f, 7.0f, 18.0f, 20.0f}};
    CHECK(ai::AoeWalkWakes(flyer, {from, AoePoint{6.0f, 0.0f, 0.0f}}, SeesAll));
}

// AiPlayerbot.AvoidAoeKeepLanding (#1265): a member at (200,116) between the clouds of two ghouls, no target, the reaction
// engine every 100 ms. AoeKeptJudge is the engine's question (ReactionEndsEarly) about the walk under way.
static bool NoPack(std::vector<AoePoint> const&, float) { return false; }

struct KeepSim
{
    std::vector<AoeHazardCircle> clouds{{201.0f, 124.0f, 0.0f, 8.0f}, {199.0f, 115.0f, 0.0f, 8.0f}};
    AoePoint bot{200.0f, 116.0f, 0.0f};
    ai::AoeKeptStep step;
    bool walking = false, held = false;
    int orders = 0, stops = 0;
    std::vector<std::uint32_t> orderedMs;

    bool Inside(AoePoint const& p) const { return LandingInsideHazard(clouds, p.x, p.y, p.z); }

    // The nearest point clear of every cloud: sixteen headings, the near step first.
    void Order(std::uint32_t nowMs)
    {
        float headings[kAoeFallbackHeadings] = {};
        AoeFallbackHeadings(headings);
        for (float const yd : {6.0f, 12.0f, 20.0f})
            for (float const heading : headings)
            {
                AoePoint const to{bot.x + yd * std::cos(heading), bot.y + yd * std::sin(heading), 0.0f};
                if (Inside(to))
                    continue;
                ++orders;
                orderedMs.push_back(nowMs);
                step = ai::AoeKeptStep{std::uint32_t(orders), to, bot, nowMs};
                walking = held = true;
                return;
            }
    }

    // Runs `ms` of passes; `yd` walked each pass toward the landing.
    void Run(std::uint32_t fromMs, std::uint32_t ms, float yd)
    {
        for (std::uint32_t now = fromMs; now < fromMs + ms; now += 100)
        {
            if (held)
            {
                ai::AoeKeptVerdict const verdict = ai::AoeKeptJudge(step, walking, bot, now, clouds, NoPack);
                if (verdict == ai::AoeKeptVerdict::Stop)
                {
                    walking = false;
                    ++stops;
                }
                held = verdict == ai::AoeKeptVerdict::Keep;
            }
            if (!held && Inside(bot))
                Order(now);
            if (!walking)
                continue;
            float const left = std::hypot(step.landing.x - bot.x, step.landing.y - bot.y);
            if (left <= yd)
            {
                bot = step.landing;
                walking = false;
                continue;
            }
            bot.x += (step.landing.x - bot.x) * yd / left;
            bot.y += (step.landing.y - bot.y) * yd / left;
        }
    }
};

static void TestKeepLanding()
{
    // Two clouds: one order, at most one a second, out of both.
    KeepSim two;
    two.Run(1000, 1000, 0.7f);
    CHECK(two.orders == 1);
    two.Run(2000, 3000, 0.7f);
    CHECK(two.orders == 1 && two.stops == 0 && !two.walking && !two.Inside(two.bot));
    // Blocked: nothing moves for a second, then a new order; not before.
    KeepSim blocked;
    blocked.Run(1000, 1000, 0.0f);
    CHECK(blocked.orders == 1);
    blocked.Run(2000, 500, 0.0f);
    CHECK(blocked.orders == 2 && blocked.stops == 1 && blocked.orderedMs[1] - blocked.orderedMs[0] == ai::kAoeKeepStallMs);

    AoeHazardCircle const under{0.0f, 0.0f, 0.0f, 5.0f};
    auto const step = [](std::vector<AoePoint> const& way, float marginYd)
    {
        ai::AoeKeptStep kept{1, way.back(), way.front(), 1000};
        kept.way = way;
        kept.marginYd = marginYd;
        return kept;
    };
    std::vector<ai::AoeSleeper> sleepers{{16.0f, 0.0f, 0.0f, 9.0f}};
    auto const wakes = [&sleepers](std::vector<AoePoint> const& way, float marginYd)
    { return ai::AoeWalkWakes(sleepers, way, SeesAll, marginYd); };
    // The last resort's landing, taken without the margin, is judged without it to the end: never stopped.
    ai::AoeKeptStep bare = step({{0.0f, 0.0f, 0.0f}, {6.0f, 0.0f, 0.0f}}, 0.0f);
    CHECK(ai::AoeKeptJudge(bare, true, {0.5f, 0.0f, 0.0f}, 1100, {under}, wakes) == ai::AoeKeptVerdict::Keep);
    CHECK(ai::AoeKeptJudge(bare, true, {3.0f, 0.0f, 0.0f}, 1200, {under}, wakes) == ai::AoeKeptVerdict::Keep);
    // The margin it was not judged by would refuse it.
    ai::AoeKeptStep tight = step({{0.0f, 0.0f, 0.0f}, {6.0f, 0.0f, 0.0f}}, ai::kAoePackMarginYd);
    CHECK(ai::AoeKeptJudge(tight, true, {0.5f, 0.0f, 0.0f}, 1100, {under}, wakes) == ai::AoeKeptVerdict::Stop);
    // A route bent round a pack is judged by its own remaining corners, not by the straight line to its end.
    sleepers = {{10.0f, 8.0f, 0.0f, 9.0f}};
    ai::AoeKeptStep bent = step({{0.0f, 0.0f, 0.0f}, {0.0f, -6.0f, 0.0f}, {20.0f, -6.0f, 0.0f}, {24.0f, 0.0f, 0.0f}}, 2.0f);
    CHECK(wakes({{0.0f, 0.0f, 0.0f}, {24.0f, 0.0f, 0.0f}}, 2.0f));
    CHECK(ai::AoeKeptJudge(bent, true, {0.0f, -2.0f, 0.0f}, 1100, {under}, wakes) == ai::AoeKeptVerdict::Keep);
    CHECK(ai::AoeRemainingWay(bent.way, {10.0f, -6.0f, 0.0f}).size() == 3); // the corners behind him are gone
    sleepers = {{20.0f, -6.0f, 0.0f, 9.0f}}; // a pack that walked onto the route ahead
    CHECK(ai::AoeKeptJudge(bent, true, {0.0f, -3.0f, 0.0f}, 1200, {under}, wakes) == ai::AoeKeptVerdict::Stop);
    // Out of the first cloud (not yet by the margin), another one covers the landing: our walk stops.
    ai::AoeKeptStep covered = step({{0.0f, 0.0f, 0.0f}, {12.0f, 0.0f, 0.0f}}, 2.0f);
    std::vector<AoeHazardCircle> const late{under, {12.0f, 0.0f, 0.0f, 3.0f}};
    CHECK(ai::AoeKeptJudge(covered, true, {6.0f, 0.0f, 0.0f}, 1100, late, NoPack) == ai::AoeKeptVerdict::Stop);
    // A command waiting for the engine ends the hold, but an unsafe walk of ours is stopped first.
    ai::AoeKeptStep queued = step({{0.0f, 0.0f, 0.0f}, {12.0f, 0.0f, 0.0f}}, 2.0f);
    CHECK(ai::AoeKeptJudge(queued, true, {3.0f, 0.0f, 0.0f}, 1100, late, NoPack, true) == ai::AoeKeptVerdict::Stop);
    CHECK(ai::AoeKeptJudge(queued, true, {3.0f, 0.0f, 0.0f}, 1200, {under}, NoPack, true) == ai::AoeKeptVerdict::Release);
    // Clear of every cloud by the margin: the hold ends, the walk goes on by itself.
    ai::AoeKeptStep out = step({{0.0f, 0.0f, 0.0f}, {12.0f, 0.0f, 0.0f}}, 2.0f);
    CHECK(ai::AoeKeptJudge(out, true, {6.0f, 0.0f, 0.0f}, 1100, {under}, NoPack) == ai::AoeKeptVerdict::Keep);
    CHECK(ai::AoeKeptJudge(out, true, {7.5f, 0.0f, 0.0f}, 1200, {under}, NoPack) == ai::AoeKeptVerdict::Release);
    // Another movement (a player's order, a teleport) or the arrival: not ours to stop.
    CHECK(ai::AoeKeptJudge(out, false, {3.0f, 0.0f, 0.0f}, 1300, {under}, NoPack) == ai::AoeKeptVerdict::Over);
    // Moving away is no harm only for a start the mob could reach: 7 yd above it with a 6 yd limit, the walk down into
    // reach is news although every step is farther off.
    std::vector<ai::AoeSleeper> const below{{0.0f, 0.0f, 0.0f, 16.5f, 6.0f}};
    CHECK(ai::AoeWalkWakes(below, {{10.0f, 0.0f, 7.0f}, {14.0f, 0.0f, 5.0f}}, SeesAll));
    CHECK(!ai::AoeWalkWakes(below, {{10.0f, 0.0f, 5.0f}, {14.0f, 0.0f, 5.0f}}, SeesAll)); // it could reach him there already
    // The read covers the longest walk plus the core's widest aggro range (45 yd), the margin and both bodies.
    CHECK(ai::kAoePackReadYd >= ai::kAoePackMemberYd + 45.0f + ai::kAoePackMarginYd + 5.0f);
    CHECK(ai::kAoePackReadYd >= ai::kAoePackTrailBackYd + 45.0f + ai::kAoePackMarginYd + 5.0f);
    std::cout << "  [PASS] a kept walk is judged by its own route and margin, stopped when unsafe, released when clear\n";
}

static void TestKeepCreatureLanding()
{
    AoePoint const start{774.4f, -173.0f, -56.3f};
    AoePoint const places[] = {{766.1f, -177.0f, -57.8f}, {782.5f, -169.3f, -56.0f}};
    std::array<std::uint32_t, 14> const times{47474, 47573, 47674, 47774, 47873, 47974, 48071, 48172,
        48274, 48375, 48478, 48577, 48677, 48783};
    auto const* row = ai::FindCreatureAuraKeepout(349, 12222);
    CHECK(row);
    std::vector<AoeHazardCircle> const pulses{
        ai::CreaturePulseCircle(773.1f, -168.4f, -55.8f, row->pulseRadius, 1.5f),
        ai::CreaturePulseCircle(777.1f, -167.0f, -55.5f, row->pulseRadius, 1.5f),
        ai::CreaturePulseCircle(777.0f, -167.0f, -55.5f, row->pulseRadius, 1.5f),
        ai::CreaturePulseCircle(775.6f, -167.4f, -55.6f, row->pulseRadius, 1.5f)};
    for (bool playerLed : {false, true})
    {
        bool const enabled = ai::AoeKeepLandingOn(false, false, !playerLed, false, playerLed);
        CHECK(enabled);
        CHECK(!ai::AoeKeepLandingOn(false, true, !playerLed, false, playerLed));
        CHECK(!ai::AoeKeepLandingOn(false, false, !playerLed, true, playerLed));
        ai::AoeKeptStep step;
        int orders = 0;
        for (std::size_t i = 0; i < times.size(); ++i)
        {
            float const t = float(times[i] - times.front()) / float(times.back() - times.front());
            AoePoint const bot{start.x + (places[0].x - start.x) * t, start.y + (places[0].y - start.y) * t,
                start.z + (places[0].z - start.z) * t};
            if (i && enabled)
            {
                bool const walking = i + 1 < times.size();
                auto const verdict = ai::AoeKeptJudge(step, walking, bot, times[i], {}, NoPack, false, pulses);
                if (!walking)
                {
                    CHECK(verdict == ai::AoeKeptVerdict::Over);
                    break;
                }
                if (verdict == ai::AoeKeptVerdict::Keep)
                    continue;
            }
            step = ai::AoeKeptStep{std::uint32_t(++orders), places[i % 2], bot, times[i]};
            step.keepout = true;
        }
        CHECK(orders == 1 && step.landing.x == places[0].x);

        ai::AoeKeptStep blocked{1, places[0], start, times[0]};
        blocked.keepout = true;
        CHECK(ai::AoeKeptJudge(blocked, true, start, 48478, {}, NoPack, false, pulses) == ai::AoeKeptVerdict::Stop);
        ai::AoeKeptStep covered = blocked;
        auto const movedPulse = ai::CreaturePulseCircle(places[0].x, places[0].y, places[0].z, row->pulseRadius, 1.5f);
        CHECK(ai::AoeKeptJudge(covered, true, start, times[1], {}, NoPack, false, {movedPulse}) == ai::AoeKeptVerdict::Stop);
    }

    AoeHazardCircle const cloud{0, 0, 0, 6.5f};
    AoeLanding const slope[] = {{8, 0, 3}, {8, 0, 5.1f}};
    auto pulse = ai::CreaturePulseCircle(20, 0, 0, row->pulseRadius, 1.5f);
    CHECK(ChooseClearAoeLanding({pulse}, cloud, slope, 2) == 0);
    ai::AoeKeptStep cloudStep{1, {8, 0, 3}, {0, 0, 0}, 100};
    CHECK(ai::AoeKeptJudge(cloudStep, true, {1, 0, 0}, 200, {cloud}, NoPack, false, {pulse}) == ai::AoeKeptVerdict::Keep);

    pulse.x = 14;
    CHECK(ChooseClearAoeLanding({pulse}, cloud, slope, 2) == 1);
    CHECK(ai::AoeKeptJudge(cloudStep, true, {2, 0, 0}, 300, {cloud}, NoPack, false, {pulse}) == ai::AoeKeptVerdict::Stop);
}

// The core reaches a unit whose centre is within the effect's radius plus its own combat reach (IsInRange2d): measured on a
// ghoul cloud (radius 5.0), the tank stood 16.5 s at 5.0 yd and the rogue lost health at 5.8 yd while the run called them
// clear. With AvoidAoeKeepLanding the circle carries the bot's reach (1.5 yd for a player).
static void TestBodyReach()
{
    AoeHazardCircle const cloud{0.0f, 0.0f, 0.0f, ai::AoeCircleRadius(5.0f, 1.5f, true)};
    CHECK(ai::InsideAoeHazard(cloud, 5.0f, 0.0f, 0.0f)); // the tank
    CHECK(ai::InsideAoeHazard(cloud, 5.8f, 0.0f, 0.0f)); // the rogue
    CHECK(!ai::InsideAoeHazard(cloud, 6.6f, 0.0f, 0.0f));
    bool const playerLed = ai::AoeKeepLandingOn(false, false, false, false, true);
    AoeHazardCircle ordinaryCloud{0, 0, 0, ai::AoeCircleRadius(5.0f, 1.5f, playerLed)};
    ai::AoeAuraClock clock;
    ai::AoeFloorCircle(ordinaryCloud, clock, false, 0, 0, 100);
    AoeLanding const tooClose[] = {{6, 0, 0}, {6, 0, 3}};
    CHECK(ChooseClearAoeLanding({}, ordinaryCloud, tooClose, 2) == -1);
    ai::AoeKeptStep unsafeCloudStep{1, {6, 0, 3}, {0, 0, 0}, 100};
    CHECK(ai::AoeKeptJudge(unsafeCloudStep, true, {1, 0, 0}, 200, {ordinaryCloud}, NoPack) == ai::AoeKeptVerdict::Stop);

    AoeHazardCircle wideCloud{0, 0, 0, ai::AoeCircleRadius(8.0f, 1.5f, true)};
    wideCloud.flatDzYd = 8.0f;
    ai::AoeFloorCircle(wideCloud, clock, false, 0, 0, 100);
    CHECK(InsideAoeHazard(wideCloud, 4, 0, 6));
    CHECK(LandingInsideHazard({wideCloud}, 4, 0, 6));

    AoeHazardCircle narrowCloud{0, 0, 0, ai::AoeCircleRadius(4.0f, 1.5f, true)};
    narrowCloud.flatDzYd = 4.0f;
    ai::AoeFloorCircle(narrowCloud, clock, false, 0, 0, 100);
    CHECK(!InsideAoeHazard(narrowCloud, 1, 0, 5));
    CHECK(!LandingInsideHazard({narrowCloud}, 1, 0, 5));

    // The same circle judges the landing, and the release asks its margin past it: trigger and release never flip.
    CHECK(LandingInsideHazard({cloud}, 6.4f, 0.0f, 0.0f));
    ai::AoeKeptStep step{1, {12.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 1000};
    CHECK(ai::AoeKeptJudge(step, true, {7.5f, 0.0f, 0.0f}, 1100, {cloud}, NoPack) == ai::AoeKeptVerdict::Keep);
    CHECK(ai::AoeKeptJudge(step, true, {8.6f, 0.0f, 0.0f}, 1200, {cloud}, NoPack) == ai::AoeKeptVerdict::Release);
    // The target is no part of this bot's body: a boss 6 yd from the centre of a 5 yd cloud is clear of it, and a melee on
    // the clear side walks in. Only the bot's own stand carries its reach.
    AoeHazardCircle grown = cloud;
    grown.effectRadius = 5.0f;
    CHECK(!ai::InsideAoeEffect(grown, 6.0f, 0.0f, 0.0f));
    CHECK(ai::InsideAoeHazard(grown, 6.0f, 0.0f, 0.0f));
    CHECK(ai::InsideAoeEffect(grown, 4.9f, 0.0f, 0.0f));
    CHECK(ai::InsideAoeEffect(AoeHazardCircle{0.0f, 0.0f, 0.0f, 7.0f}, 6.0f, 0.0f, 0.0f)); // a trap's circle is its own
    // Without the key: the effect's radius alone, as every dungeon passed so far.
    CHECK(ai::AoeCircleRadius(5.0f, 1.5f, false) == 5.0f);
    // The existing radius rule defaults on in five-player runs.
    CHECK(ai::AoeKeepLandingOn(false, false, true, false));    // five-man run
    CHECK(!ai::AoeKeepLandingOn(false, false, true, true));    // raid run
    CHECK(!ai::AoeKeepLandingOn(false, false, false, true));   // raid
    CHECK(!ai::AoeKeepLandingOn(false, false, false, false));  // a party outside a run
    // A config line rules everywhere.
    for (bool run : {false, true})
        for (bool raid : {false, true})
        {
            CHECK(ai::AoeKeepLandingOn(true, true, run, raid));
            CHECK(!ai::AoeKeepLandingOn(false, true, run, raid));
        }
    std::cout << "  [PASS] the circle carries the bot's combat reach under the key\n";
}

static void TestPackGuard()
{
    // 1. The real case (Scholomance 12-23): the tank at (180.8, 89.0) in a 5 yd cloud, an idle elite at (197.6, 79.6).
    AoePoint const tank{180.8f, 89.0f, 85.0f};
    AoeHazardCircle const cloud{180.8f, 89.0f, 85.0f, 5.0f};
    std::vector<ai::AoeSleeper> const elite{{197.6f, 79.6f, 85.0f, 18.0f}};
    AoePoint to;
    CHECK(RingPick(tank, cloud, elite, false, SeesAll, to));
    CHECK(std::fabs(to.x - 186.8f) < 0.01f && std::fabs(to.y - 89.0f) < 0.01f); // today: due east, heading 0
    CHECK(RingPick(tank, cloud, elite, true, SeesAll, to));
    CHECK(std::hypot(to.x - 197.6f, to.y - 79.6f) >= std::hypot(tank.x - 197.6f, tank.y - 79.6f) - 0.5f); // no nearer the pack
    CHECK(!ai::AoeWalkWakes(elite, {tank, to}, SeesAll));
    CHECK(ai::AoeWalkWakes(elite, {tank, AoePoint{186.8f, 89.0f, 85.0f}}, SeesAll));

    // 2. The landing is clean, the way passes a pack.
    std::vector<ai::AoeSleeper> const beside{{10.0f, 8.0f, 0.0f, 9.0f}};
    AoePoint const from{0.0f, 0.0f, 0.0f};
    CHECK(!ai::AoeWalkWakes(beside, {from, AoePoint{-1.0f, 0.0f, 0.0f}}, SeesAll));
    CHECK(ai::AoeWalkWakes(beside, {from, AoePoint{24.0f, 0.0f, 0.0f}}, SeesAll));
    // A walk round it (the path the core takes) is judged by its corners, not by the straight line.
    CHECK(!ai::AoeWalkWakes(beside, {from, AoePoint{0.0f, -6.0f, 0.0f}, AoePoint{20.0f, -6.0f, 0.0f}, AoePoint{24.0f, 0.0f, 0.0f}},
        SeesAll));
    // Standing inside the margin already: walking away is allowed, nearer is not.
    std::vector<ai::AoeSleeper> const near{{10.0f, 0.0f, 0.0f, 9.0f}};
    CHECK(!ai::AoeWalkWakes(near, {from, AoePoint{-6.0f, 0.0f, 0.0f}}, SeesAll));
    CHECK(ai::AoeWalkWakes(near, {from, AoePoint{3.0f, 0.0f, 0.0f}}, SeesAll));

    // 3. Several clean landings: the shortest way out of the effect, not the first heading. The bot stands 3 yd west of the
    // cloud's centre, so west is the way out.
    AoeHazardCircle const offCentre{3.0f, 0.0f, 0.0f, 5.0f};
    CHECK(RingPick(from, offCentre, {}, false, SeesAll, to) && to.x > 0.0f);
    CHECK(RingPick(from, offCentre, {}, true, SeesAll, to) && to.x < 0.0f);
    CHECK(ai::AoeExitYd(offCentre, {from, to}) <= 2.5f); // within half a yard of the shortest, which is 2
    CHECK(std::fabs(ai::AoeExitYd(offCentre, {from, AoePoint{-6.0f, 0.0f, 0.0f}}) - 2.0f) < 0.6f);

    // 4. No clean landing: the bot's own trail, newest first, at most kAoePackTrailBackYd back; nothing passes: it stays.
    std::vector<AoePoint> const trail{{-40.0f, 0.0f, 0.0f}, {-20.0f, 0.0f, 0.0f}, {-10.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}};
    auto const outside = [&offCentre](AoePoint const& p) { return !ai::InsideAoeHazard(offCentre, p.x, p.y, p.z); };
    CHECK(ai::AoeTrailStep(trail, from, outside) == 2);
    CHECK(ai::AoeTrailStep(trail, from, [](AoePoint const& p) { return p.x < -30.0f; }) == -1); // beyond the bound
    CHECK(ai::AoeTrailStep(std::vector<AoePoint>{}, from, outside) == -1);

    // 5. A pack the bot does not see but the landing does: sight is asked from the point.
    auto const seenFromEast = [](std::size_t, AoePoint const& p) { return p.x > 2.0f; };
    CHECK(ai::AoeWalkWakes(near, {from, AoePoint{6.0f, 0.0f, 0.0f}}, seenFromEast));
    // 6. Another floor, or no sight of the point, refuses nothing.
    CHECK(!ai::AoeWalkWakes({{10.0f, 0.0f, 12.0f, 9.0f}}, {from, AoePoint{6.0f, 0.0f, 0.0f}}, SeesAll));
    CHECK(!ai::AoeWalkWakes(near, {from, AoePoint{6.0f, 0.0f, 0.0f}}, [](std::size_t, AoePoint const&) { return false; }));
    CHECK(!ai::AoeWalkWakes({{10.0f, 0.0f, 0.0f, 0.0f}}, {from, AoePoint{9.0f, 0.0f, 0.0f}}, SeesAll)); // never wakes

    // Inside the margin the half yard of slack stops at the wake range: repeated steps cannot creep into it.
    CHECK(ai::AoeWalkWakes({{8.9f, 0.0f, 0.0f, 9.0f}}, {from, AoePoint{0.3f, 0.0f, 0.0f}}, SeesAll));

    // 7. Mines and creature keep-outs keep their own picks.
    CHECK(ai::AoePackGuardOn(true, false, false));
    CHECK(!ai::AoePackGuardOn(false, false, false));
    CHECK(!ai::AoePackGuardOn(true, true, false));
    CHECK(!ai::AoePackGuardOn(true, false, true));
    {
        // #1265 the tank rule (HazardWalkOutFirm) turns the guard on with the key off, and never for a mine or a keep-out.
        bool const key = false, tankRule = true;
        CHECK(ai::AoePackGuardOn(key || tankRule, false, false));
        CHECK(!ai::AoePackGuardOn(key || tankRule, true, false)); // the armed mine's own escape: the tank leaves it
        CHECK(!ai::AoePackGuardOn(key || tankRule, false, true));
    }
    std::cout << "  [PASS] the pack guard refuses the landing and the way, takes the shortest exit, then the own trail\n";
}

int main()
{
    TestLedgeStepOutStrictLine();
    TestLedgeStepOutSearch();
    TestLedgeStepOutShortRing();
    TestLedgeStepOutNextPick();
    TestLedgeStepOutNextSide();
    TestLedgeStepOutIdlePackLast();
    TestLedgeStepOutLeavesTheWalk();
    TestLedgeStepOutRetryClock();
    TestLedgeStepOutNextAfterNoLaunch();
    TestLedgeStepOutShortRingForAMine();
    TestLedgeStepOutDefersCastCut();
    TestLedgeStepOutGate();
    TestLedgeStepOutStayLine();
    std::cout << "Starting TortoiseBots avoid-aoe policy tests...\n";

    // Radius gate: positive and within the 15yd cap.
    CHECK(IsAvoidableAoeRadius(5.0f));
    CHECK(IsAvoidableAoeRadius(15.0f));
    CHECK(!IsAvoidableAoeRadius(0.0f));
    CHECK(!IsAvoidableAoeRadius(-1.0f));
    CHECK(!IsAvoidableAoeRadius(15.1f));
    CHECK(kMaxAoeAvoidRadiusYd == 15.0f);
    std::cout << "  [PASS] radius cap gates all three sensor cases\n";

    // Melee order (donor): strafes first, toward-target third (strict);
    // tanking appends away-from-target and away-from-hazard fallbacks.
    {
        float out[5] = {};
        CHECK(MeleeAoeCandidates(false, out) == 3);
        CHECK(out[0] > 1.57f && out[0] < 1.58f);
        CHECK(out[1] < -1.57f && out[1] > -1.58f);
        CHECK(out[2] == 0.0f);
        CHECK(MeleeAoeCandidates(true, out) == 5);
        CHECK(out[3] > 3.14f && out[4] > 3.14f);
    }
    std::cout << "  [PASS] melee strafe-first order\n";

    // Ranged order: strafes, away, toward, away-from-hazard.
    {
        float out[5] = {};
        CHECK(RangedAoeCandidates(out) == 5);
        CHECK(out[0] > 0.0f && out[1] < 0.0f);
        CHECK(out[2] > 3.14f);
        CHECK(out[3] == 0.0f);
    }
    std::cout << "  [PASS] ranged strafe-first order\n";

    // Band tests: melee stays close, ranged stays in the cast band.
    CHECK(MeleeAoeLandingInRange(5.0f, 8.0f));
    CHECK(!MeleeAoeLandingInRange(8.1f, 8.0f));
    CHECK(RangedAoeLandingInRange(20.0f, 8.0f, 30.0f));
    CHECK(!RangedAoeLandingInRange(7.9f, 8.0f, 30.0f));
    CHECK(!RangedAoeLandingInRange(30.1f, 8.0f, 30.0f));
    std::cout << "  [PASS] stay-in-range band tests\n";

    // Spinning self-centred hazard (#971: Herod's Whirlwind 8989 -> 15578
    // is WEAPON_DAMAGE_NOSCHOOL around the caster, 8 yd — the old
    // school-damage-only gate never saw it). School damage keeps the old
    // rule (invisible emitters only: a selectable mob with a permanent
    // burning aura such as Fire Shield II 184 stays fightable); weapon
    // spins list anyone.
    CHECK(TriggerSpellMarksSpinHazard(2, 0, 0, false));    // school damage, emitter: old shape
    CHECK(TriggerSpellMarksSpinHazard(2, 22, 15, false));
    CHECK(!TriggerSpellMarksSpinHazard(2, 0, 0, true));    // school damage, selectable: stay and fight
    CHECK(!TriggerSpellMarksSpinHazard(2, 22, 15, true));  // Fire Shield II 184 shape: no step-out
    CHECK(TriggerSpellMarksSpinHazard(17, 22, 15, true));  // Herod 15578, selectable boss
    CHECK(TriggerSpellMarksSpinHazard(17, 22, 15, false)); // same spin on an emitter
    CHECK(TriggerSpellMarksSpinHazard(58, 22, 15, true));  // plain weapon damage spin
    CHECK(TriggerSpellMarksSpinHazard(31, 22, 15, true));  // weapon percent spin
    CHECK(!TriggerSpellMarksSpinHazard(17, 6, 0, true));   // single-target weapon hit (Cleave 15496): no spin
    CHECK(!TriggerSpellMarksSpinHazard(17, 6, 0, false));
    CHECK(!TriggerSpellMarksSpinHazard(17, 22, 0, true));  // weapon damage, wrong B target
    CHECK(!TriggerSpellMarksSpinHazard(17, 15, 22, true)); // weapon damage, swapped targets
    CHECK(!TriggerSpellMarksSpinHazard(10, 22, 15, true)); // heal around caster: not a hazard
    CHECK(!TriggerSpellMarksSpinHazard(0, 0, 0, false));   // empty effect
    std::cout << "  [PASS] whirlwind-type trigger marks a spin hazard\n";

    // Periodic trigger -> ground cloud (effect 27, persistent area aura).
    // Failing case before the fix: Sapphiron's Blizzard emitter 16474
    // (NOT_SELECTABLE, Chill 28534 -> Chill 28547 = effect 27, periodic
    // damage) was skipped by TriggerSpellMarksSpinHazard, which knows only
    // effects 2/17/58/31, so no bot ever stepped off the emitter.
    CHECK(!TriggerSpellMarksSpinHazard(27, 18, 28, false));  // the old gate: blind to effect 27
    CHECK(TriggerSpellMarksGroundHazard(27, false, false));  // Chill 28547 on emitter 16474: hazard
    CHECK(!TriggerSpellMarksGroundHazard(27, false, true));  // selectable mob's own cloud: stay and fight
    CHECK(!TriggerSpellMarksGroundHazard(27, true, false));  // positive cloud (a heal/buff field): no hazard
    CHECK(!TriggerSpellMarksGroundHazard(2, false, false));  // school damage is the spin gate's job
    CHECK(!TriggerSpellMarksGroundHazard(6, false, false));  // plain apply-aura (Locust Swarm 28786): no cloud
    CHECK(!TriggerSpellMarksGroundHazard(0, false, false));  // empty effect
    std::cout << "  [PASS] periodic trigger to a persistent area aura marks a ground hazard\n";

    // #1265 Scholomance Diseased Ghoul 10495 (its data, read from the client tables): on death it casts 17742 "Cloud of Disease" on itself,
    // effect 27 (persistent area aura, a dynamic object) with a periodic damage aura of 350 every 1 s, radius 5 yd (SpellRadius 8), 20 s
    // (SpellDuration 18): the dynamic-object sensor's cloud, a hazard whoever laid it. On spawn it carries 12627 "Disease Cloud" (aura 23,
    // periodic trigger of 12626: school damage, no ground radius) around the LIVING ghoul, a selectable mob's own fight: no hazard.
    CHECK(DynObjIsHostileHazard(false, false, false, 5.0f));   // 17742's cloud, laid by a creature: hostile
    CHECK(!DynObjIsHostileHazard(false, true, true, 5.0f));    // a friendly player's own cloud: never
    CHECK(!TriggerSpellMarksSpinHazard(2, 22, 15, true));      // 12626 under 12627 on the selectable living ghoul
    CHECK(!TriggerSpellMarksGroundHazard(2, false, true));
    CHECK(!IsAvoidableAoeRadius(0.0f));                        // 12626 names no ground radius
    {
        AoeHazardCircle c;
        CHECK(!c.friendlyCaster);                              // the circle says whose cloud it is, a friend's is told apart
    }
    std::cout << "  [PASS] Diseased Ghoul 17742 cloud is a hazard, 12627 on the living ghoul is not\n";

    // #1265 a flee never crosses a cloud: the mage's death of 2026-12-24 (cloud 206.2 128.7, 5 yd plus his reach). His step-out had
    // reached 211.1 128.8, and "flee from area" then ordered him west to 195.9 127.4, through the centre.
    {
        std::vector<AoeHazardCircle> const ghoul = {{206.2f, 128.7f, 0.0f, 6.5f}};
        CHECK(AoeWalkCrosses(ghoul, 211.1f, 128.8f, 0.0f, 195.9f, 127.4f));   // the death: inside, through the centre
        CHECK(AoeWalkCrosses(ghoul, 214.0f, 128.7f, 0.0f, 195.9f, 127.4f));   // from outside, through it
        CHECK(AoeWalkCrosses(ghoul, 211.1f, 128.8f, 0.0f, 207.0f, 128.7f));   // inside, deeper in
        CHECK(!AoeWalkCrosses(ghoul, 211.1f, 128.8f, 0.0f, 221.0f, 129.0f));  // inside, straight out
        CHECK(!AoeWalkCrosses(ghoul, 214.0f, 128.7f, 0.0f, 214.0f, 145.0f));  // outside, past it on his side
        CHECK(!AoeWalkCrosses(ghoul, 214.0f, 128.7f, 20.0f, 195.9f, 127.4f)); // another floor's cloud
        CHECK(!AoeWalkCrosses({}, 214.0f, 128.7f, 0.0f, 195.9f, 127.4f));
    }
    std::cout << "  [PASS] a flee walk through a cloud is a crossing, one away from it is not\n";

    // #1265 the mage of 2026-12-24 at step 208, 18.5 s in the cloud: the step-out took him east to x 211.5, "flee from area" took him
    // back west to 197 through the centre, four times (positions rounded). With the wider circle the first walk ends outside, and no
    // flee walk that is not a crossing can bring him back in.
    {
        std::vector<AoeHazardCircle> const ghoul = {{204.5f, 128.2f, 0.0f, 6.5f}};
        CHECK(!AoeWalkCrosses(ghoul, 205.5f, 128.4f, 0.0f, 211.5f, 128.8f)); // the step out
        CHECK(!InsideAoeHazard(ghoul[0], 211.5f, 128.8f, 0.0f));
        for (int flee = 0; flee < 4; ++flee) // t 73, 76, 79, 82
            CHECK(AoeWalkCrosses(ghoul, 211.5f, 128.8f, 0.0f, 197.0f, 127.4f));
        for (int x = 190; x <= 220; ++x)
            for (int y = 115; y <= 142; ++y)
                CHECK(AoeWalkCrosses(ghoul, 211.5f, 128.8f, 0.0f, float(x), float(y)) ||
                    !InsideAoeHazard(ghoul[0], float(x), float(y), 0.0f));
    }
    std::cout << "  [PASS] stepped out, no flee takes him back into the cloud\n";

    // #1265 no landing on this side of a ledge line: the nearest free spot over it, 3 yd up or down at most.
    {
        std::vector<AoeLineExit> const spots = {{1.0f, 0.0f, 0.0f, 12.0f, true}, {2.0f, 0.0f, 3.5f, 4.0f, true},
            {3.0f, 0.0f, 0.0f, 5.0f, false}, {4.0f, 0.0f, -2.5f, 8.0f, true}};
        CHECK(AoeLineExitPick(spots, 0.0f) == 3);   // the nearer ones: too high, or waking a pack or no way
        CHECK(AoeLineExitPick(spots, 6.0f) == 1);
        CHECK(AoeLineExitPick(spots, 20.0f) == -1);
        CHECK(AoeLineExitPick({}, 0.0f) == -1);
    }
    std::cout << "  [PASS] over the ledge line only to a near-level spot that wakes nobody\n";

    // #1265 g1, Scholomance 2026-12-24: the cloud at 198.8 115.5 107.7 on the ramp, radius 5 plus reach 1.5. The rogue and the priest
    // were sent 6.3 yd along the floor and 2.2 yd up: 6.7 yd in 3D, "clear" to the circle, poisoned on the server.
    {
        AoeHazardCircle cloud{198.8f, 115.5f, 107.7f, 6.5f};
        CHECK(!InsideAoeHazard(cloud, 201.2f, 121.4f, 109.9f));
        AoeAuraClock clock;
        AoeHazardCircle dry = cloud;
        AoeFloorCircle(dry, clock, false, 201.2f, 121.4f, 1000);
        CHECK(InsideAoeHazard(dry, 201.2f, 121.4f, 109.9f));                 // the rogue
        CHECK(InsideAoeHazard(dry, 203.1f, 120.0f, 110.0f));                 // the priest
        CHECK(!InsideAoeHazard(dry, 201.2f, 121.4f, 120.0f));                // another floor
        CHECK(LandingInsideHazard({dry}, 198.8f, 123.0f, 107.7f));           // 7.5 yd: not yet a landing
        CHECK(!LandingInsideHazard({dry}, 198.8f, 123.6f, 107.7f));          // radius + reach + 1.5
        // The aura rules: past the circle but still poisoned is inside, and a second after it is gone he is out.
        AoeHazardCircle poisoned = cloud;
        AoeFloorCircle(poisoned, clock, true, 198.8f, 122.5f, 2000);         // 7 yd
        CHECK(InsideAoeHazard(poisoned, 198.8f, 122.5f, 109.9f));
        AoeHazardCircle after = cloud;
        AoeFloorCircle(after, clock, false, 198.8f, 122.5f, 2900);
        CHECK(InsideAoeHazard(after, 198.8f, 122.5f, 109.9f));
        AoeHazardCircle gone = cloud;
        AoeFloorCircle(gone, clock, false, 198.8f, 122.5f, 3100);
        CHECK(!InsideAoeHazard(gone, 198.8f, 122.5f, 109.9f));
        // Still poisoned and standing 1.5 s past the landing distance: the circle grows past him, the next landing is further out.
        AoeAuraClock stood;
        AoeHazardCircle first = cloud;
        AoeFloorCircle(first, stood, true, 198.8f, 124.0f, 5000);            // 8.5 yd
        CHECK(!InsideAoeHazard(first, 198.8f, 124.0f, 109.9f));
        AoeHazardCircle later = cloud;
        AoeFloorCircle(later, stood, true, 198.8f, 124.0f, 6500);
        CHECK(InsideAoeHazard(later, 198.8f, 124.0f, 109.9f));
        CHECK(LandingInsideHazard({later}, 198.8f, 124.5f, 107.7f) && !LandingInsideHazard({later}, 198.8f, 126.0f, 107.7f));
    }
    std::cout << "  [PASS] a ground cloud is judged on the floor and by its aura\n";

    // #1265 s1, Scholomance 2026-12-24, step 224: the fight point 200 130, the sleeping pack "east B" at 208 105 and further east. Three
    // steps in a row went east: 203.1 108.7, 216.8 101.3, 218.3 104.1.
    {
        auto const yes = [](std::size_t) { return true; };
        auto const no = [](std::size_t) { return false; };
        // t 684: at 200.8 114.3. The eastern landings are farther from the fight than the limit: only the one near the fight point.
        std::vector<AoeLineExit> const first = {{203.1f, 108.7f, 0, 0, true}, {200.8f, 124.6f, 0, 0, true},
            {216.8f, 101.3f, 0, 0, true}};
        CHECK(AoeTankSpotPick(first, 200.0f, 130.0f, 200.8f, 114.3f, kAoeTankAnchorYd, yes, no) == 1);
        CHECK(AoeTankSpotPick(first, 200.0f, 130.0f, 200.8f, 114.3f, kAoeRangedAnchorYd, yes, no) == 1);
        // Two clouds on the fight point (200 128 and 203 134): nothing free within 8 yd, the 20 yd try finds the spot short of them.
        std::vector<AoeLineExit> const two = {{200.0f, 131.0f, 0, 0, true}, {200.0f, 117.0f, 0, 0, true}};
        auto const clear = [&](std::size_t i)
        {
            return std::hypot(two[i].x - 200.0f, two[i].y - 128.0f) >= 8.0f && std::hypot(two[i].x - 203.0f, two[i].y - 134.0f) >= 8.0f;
        };
        CHECK(AoeTankSpotPick(two, 200.0f, 130.0f, 200.0f, 122.0f, kAoeTankAnchorYd, clear, no) == -1);
        CHECK(AoeTankSpotPick(two, 200.0f, 130.0f, 200.0f, 122.0f, kAoeRangedAnchorYd, clear, no) == 1);
        // A walk through another cloud comes last, then the shortest walk wins; a refused spot is left and the next taken.
        std::vector<AoeLineExit> const near = {{200.0f, 127.0f, 0, 0, true}, {204.0f, 130.0f, 0, 0, true},
            {196.0f, 131.0f, 0, 0, true}};
        auto const through = [](std::size_t i) { return i == 0; };
        CHECK(AoeTankSpotPick(near, 200.0f, 130.0f, 201.0f, 122.0f, kAoeTankAnchorYd, yes, through) == 1);
        CHECK(AoeTankSpotPick(near, 200.0f, 130.0f, 201.0f, 122.0f, kAoeTankAnchorYd, [](std::size_t i) { return i != 1; }, through) == 2);
        CHECK(AoeTankSpotPick(near, 200.0f, 130.0f, 201.0f, 122.0f, kAoeTankAnchorYd, [](std::size_t i) { return i == 0; }, through) == 0);
        CHECK(AoeTankSpotPick(near, 200.0f, 130.0f, 201.0f, 122.0f, kAoeTankAnchorYd, no, through) == -1);
        // The last resorts keep out of the aggro radius itself (margin 0), not radius + 5.
        std::vector<AoeSleeper> const pack = {{215.0f, 100.0f, 104.7f, 20.0f, 6.0f}};
        CHECK(AoeEndNearSleeper(pack, {190.0f, 100.0f, 104.7f}, {192.0f, 100.0f, 104.7f}));
        CHECK(!AoeEndNearSleeper(pack, {190.0f, 100.0f, 104.7f}, {192.0f, 100.0f, 104.7f}, 0.0f));
        CHECK(AoeEndNearSleeper(pack, {190.0f, 100.0f, 104.7f}, {197.0f, 100.0f, 104.7f}, 0.0f));
    }
    std::cout << "  [PASS] the steps are judged from the fight, never away past it\n";

    // Six failed near paths do not starve the 20 yd try; one decision reads at most 18.
    {
        AoeQueryBudget reads;
        for (int attempt = 0; attempt < 4; ++attempt)
        {
            reads.NextTry();
            int got = 0;
            for (int i = 0; i < 10; ++i)
                got += reads.Take() ? 1 : 0;
            CHECK(got == (attempt < 3 ? 6 : 0));
        }
        CHECK(reads.total == 18);
    }

    // #1265 s2: the rogue's and the hunter's steps into the west pack (x 187-192, y 101-104), and s1's tank into east B.
    {
        std::vector<AoeSleeper> const west = {{189.5f, 102.5f, 105.0f, 18.0f, 6.0f}};
        CHECK(AoeEndNearSleeper(west, {199.6f, 110.6f, 105.5f}, {196.5f, 108.6f, 105.0f}));   // t 149
        CHECK(AoeEndNearSleeper(west, {196.5f, 108.6f, 105.0f}, {196.6f, 103.8f, 105.0f}));   // t 152
        CHECK(AoeEndNearSleeper(west, {197.5f, 108.9f, 105.0f}, {194.9f, 103.7f, 105.0f}));   // the hunter, t 159
        CHECK(!AoeEndNearSleeper(west, {196.6f, 103.8f, 105.0f}, {202.0f, 111.0f, 105.5f}));  // out, away from them: no harm
        CHECK(!AoeEndNearSleeper(west, {199.6f, 110.6f, 105.5f}, {200.0f, 130.0f, 109.8f}));
        std::vector<AoeSleeper> const east = {{215.0f, 100.0f, 104.7f, 20.0f, 6.0f}};
        CHECK(AoeEndNearSleeper(east, {200.8f, 114.3f, 107.1f}, {203.1f, 108.7f, 104.7f}));   // s1 t 684
        // A ranged member's limit is 20 yd from the fight point: a step 15 yd from it is taken though not nearer than he stands.
        std::vector<AoeLineExit> const spot = {{200.0f, 115.0f, 0, 0, false}};
        auto const any = [](std::size_t) { return true; };
        auto const none = [](std::size_t) { return false; };
        CHECK(AoeTankSpotPick(spot, 200.0f, 130.0f, 200.0f, 118.0f, kAoeRangedAnchorYd, any, none) == 0);
        CHECK(AoeTankSpotPick(spot, 200.0f, 130.0f, 200.0f, 118.0f, kAoeTankAnchorYd, any, none) == -1);
    }
    std::cout << "  [PASS] no step ends nearer to a sleeping pack than its aggro radius and 5 yd\n";

    // Inside a hostile dynamic object -> step out (the AvoidAuraWithDynamicObj
    // decision: DynObjIsHostileHazard gate, then the centre test). Failing
    // case before the sensor was real: the value was a stub, so this decision
    // never ran for Toxic Vapors 25786 (Kri, 8 yd) or Rain of Fire 28794
    // (Faerlina, 10 yd).
    {
        auto stepsOut = [](bool positive, bool playerCaster, bool friendly, AoeHazardCircle const& c,
                           float x, float y)
        {
            return DynObjIsHostileHazard(positive, playerCaster, friendly, c.radius) &&
                InsideAoeHazard(c, x, y, 0.0f);
        };
        AoeHazardCircle const vapors{0.0f, 0.0f, 0.0f, 8.0f};
        AoeHazardCircle const rain{0.0f, 0.0f, 0.0f, 10.0f};
        CHECK(stepsOut(false, false, false, vapors, 3.0f, 0.0f));   // bot in Kri's cloud: leave
        CHECK(stepsOut(false, false, true, rain, 9.0f, 0.0f));      // creature cloud whatever its faction
        CHECK(!stepsOut(false, false, false, vapors, 8.5f, 0.0f));  // outside the circle: stay
        CHECK(!stepsOut(false, true, true, rain, 1.0f, 0.0f));      // group mage's Blizzard: stay
        CHECK(!stepsOut(true, false, false, rain, 1.0f, 0.0f));     // positive effect: stay
        CHECK(!stepsOut(false, false, false, AoeHazardCircle{0.0f, 0.0f, 0.0f, 30.0f}, 1.0f, 0.0f)); // past the dodge cap
    }
    std::cout << "  [PASS] inside a hostile dynamic object steps out\n";

    // Escape step: just past the edge, capped at flee distance.
    CHECK(AoeEscapeStep(5.0f, 15.0f) == 6.0f);
    CHECK(AoeEscapeStep(20.0f, 15.0f) == 15.0f);
    std::cout << "  [PASS] escape step caps at flee distance\n";

    // Trap hazard radius: the spell's own circle (Flames 19628 is SpellRadius
    // index 8 = 5 yd) plus the margin, not the GO's 10 yd activation radius;
    // the activation radius is the fallback when the spell has none.
    CHECK(TrapHazardRadius(5.0f, 10.0f) == 5.0f + kTrapHazardMarginYd);
    CHECK(TrapHazardRadius(5.0f, 10.0f) < 10.0f);
    CHECK(TrapHazardRadius(0.0f, 10.0f) == 10.0f);
    CHECK(TrapHazardRadius(-1.0f, 10.0f) == 10.0f);
    // Willey's cannonball: no danger for tank and melee, still a no-go zone for healers and casters; other traps count for all.
    CHECK(HarmlessTrapForMelee(176211, true));
    CHECK(!HarmlessTrapForMelee(176211, false));
    CHECK(!HarmlessTrapForMelee(177764, true));
    CHECK(!HarmlessTrapForMelee(0, true));
    CHECK(kAoeAtSourceTargetA == 22); // CASTER_SRC
    CHECK(kAoeAtSourceTargetB == 15); // ENEMY_AOE_AT_SRC_LOC
    std::cout << "  [PASS] trap hazard radius is the spell's circle\n";

    // Maraudon: the approach at 7 yards is inside the 8-yard aura ring and the 7-yard cloud can overlap the next step.
    {
        std::vector<ai::AoeHazardCircle> hazards{{0, 0, 0, 8, 22638}, {0, 0, 0, 7, 21070}, {20, 0, 0, 5, 19628}};
        CHECK(LandingInsideHazard(hazards, 7.0f, 0.0f, 0.0f));
        CHECK(LandingInsideHazard(hazards, 6.5f, 0.0f, 0.0f));
        CHECK(ai::MaraudonSludgeEnemy(12222));
        CHECK(ai::MaraudonSludgeEnemy(12221));
        CHECK(!ai::MaraudonSludgeEnemy(12236));
        CHECK(!ai::MaraudonSludgeHazard(533, 22638));
        CHECK(!ai::MaraudonSludgeHazard(533, 21070));
        hazards.erase(std::remove_if(hazards.begin(), hazards.end(), [](auto const& hazard)
        {
            return ai::MaraudonSludgeHazard(349, hazard.spellId);
        }), hazards.end());
        CHECK(!LandingInsideHazard(hazards, 7.0f, 0.0f, 0.0f));
        CHECK(!LandingInsideHazard(hazards, 6.5f, 0.0f, 0.0f));
        CHECK(LandingInsideHazard(hazards, 20.0f, 0.0f, 0.0f));
    }

    // A landing inside any damaging circle is rejected; at its edge and
    // outside all of them it is accepted (the core measures centre to centre
    // in 3D, so a ledge above a fire is out).
    {
        std::vector<AoeHazardCircle> hazards;
        hazards.push_back(AoeHazardCircle{0.0f, 0.0f, 0.0f, 7.0f});
        hazards.push_back(AoeHazardCircle{20.0f, 0.0f, 0.0f, 7.0f});
        CHECK(LandingInsideHazard(hazards, 0.0f, 0.0f, 0.0f));
        CHECK(LandingInsideHazard(hazards, 6.9f, 0.0f, 0.0f));
        CHECK(!LandingInsideHazard(hazards, 7.0f, 0.0f, 0.0f));
        CHECK(LandingInsideHazard(hazards, 20.0f, 6.0f, 0.0f));
        CHECK(!LandingInsideHazard(hazards, 10.0f, 0.0f, 0.0f));
        CHECK(!LandingInsideHazard(hazards, 0.0f, 0.0f, 7.0f));
        std::vector<AoeHazardCircle> none;
        CHECK(!LandingInsideHazard(none, 0.0f, 0.0f, 0.0f));

        // The hold, the CastHoldsMove shape: never the step-out, never a move
        // whose target is the bot, never without a destination.
        CHECK(HazardsHoldMove(false, false, true, 0.0f, 0.0f, 0.0f, hazards));
        CHECK(!HazardsHoldMove(false, false, true, 10.0f, 0.0f, 0.0f, hazards));
        CHECK(!HazardsHoldMove(true, false, true, 0.0f, 0.0f, 0.0f, hazards));
        CHECK(!HazardsHoldMove(false, true, true, 0.0f, 0.0f, 0.0f, hazards));
        CHECK(!HazardsHoldMove(false, false, false, 0.0f, 0.0f, 0.0f, hazards));
    }
    std::cout << "  [PASS] landing and hold on every damaging circle\n";

    // One centre-to-centre metric for the step-out trigger and the hold: the
    // circle a trap is stepped out of is the same circle a landing is refused
    // inside, so the trigger cannot fire at the radius the landing accepts.
    {
        AoeHazardCircle const fire{0.0f, 0.0f, 0.0f, TrapHazardRadius(5.0f, 10.0f)};
        CHECK(InsideAoeHazard(fire, 6.9f, 0.0f, 0.0f));
        CHECK(!InsideAoeHazard(fire, 7.0f, 0.0f, 0.0f));
    }
    std::cout << "  [PASS] one centre-to-centre metric for trigger and landing\n";

    // A reach is judged where it stops, not at the target's centre: the
    // target centre moved toward the bot by the action's stop range.
    {
        AoePoint p = ReachEndpoint(0.0f, 0.0f, 0.0f, 20.0f, 0.0f, 0.0f, 5.0f);
        CHECK(std::fabs(p.x - 5.0f) < 0.001f);
        CHECK(std::fabs(p.y) < 0.001f);
        CHECK(std::fabs(p.z) < 0.001f);
        // No stop range (a point move): the target's own centre.
        p = ReachEndpoint(0.0f, 0.0f, 0.0f, 20.0f, 0.0f, 0.0f, 0.0f);
        CHECK(p.x == 0.0f && p.y == 0.0f);
        // A stop range longer than the gap clamps at the bot, never past it.
        p = ReachEndpoint(0.0f, 0.0f, 0.0f, 3.0f, 0.0f, 0.0f, 10.0f);
        CHECK(std::fabs(p.x - 3.0f) < 0.001f);
        // The same in 3D.
        p = ReachEndpoint(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 2.0f);
        CHECK(std::fabs(p.z - 2.0f) < 0.001f);
    }
    std::cout << "  [PASS] reach endpoint is the target moved toward the bot\n";

    // Widened last-resort search: sixteen headings all round the bot, nearest
    // step first, and only a landing clear of every damaging circle is taken.
    {
        float headings[kAoeFallbackHeadings] = {};
        AoeFallbackHeadings(headings);
        CHECK(kAoeFallbackHeadings == 16);
        CHECK(headings[0] == 0.0f);
        CHECK(headings[1] > 0.39f && headings[1] < 0.40f); // 22.5 degrees
        CHECK(headings[4] > 1.57f && headings[4] < 1.58f); // 90
        CHECK(headings[15] > 5.89f && headings[15] < 5.90f); // 2pi*15/16 (-22.5 degrees)

        // The fire being stepped out of: the bot starts inside it and a landing
        // in it is never an escape.
        AoeHazardCircle const leaving{ 0.0f, 0.0f, 0.0f, 7.0f };

        // One fire centred on the 12 yd ring at 202.5 degrees, wide enough to
        // cover every other heading on it: the fixed candidate directions
        // (0, +-90, 180) all land in fire, and only the 22.5 degree heading -
        // no fixed list has it - clears the circle.
        std::vector<AoeHazardCircle> fires;
        fires.push_back(AoeHazardCircle{
            12.0f * std::cos(3.5342917f), 12.0f * std::sin(3.5342917f), 0.0f, 23.8f});
        AoeLanding landings[kAoeFallbackHeadings] = {};
        for (int i = 0; i < kAoeFallbackHeadings; ++i)
            landings[i] = AoeLanding{ 12.0f * std::cos(headings[i]), 12.0f * std::sin(headings[i]), 0.0f };
        float const fixed[4] = { 0.0f, 1.5707963f, -1.5707963f, 3.1415927f };
        for (int i = 0; i < 4; ++i)
            CHECK(LandingInsideHazard(fires, 12.0f * std::cos(fixed[i]), 12.0f * std::sin(fixed[i]), 0.0f));
        CHECK(ChooseClearAoeLanding(fires, leaving, landings, kAoeFallbackHeadings) == 1);

        // Every candidate stands in fire: no move at all, not the least bad one.
        std::vector<AoeHazardCircle> everywhere;
        everywhere.push_back(AoeHazardCircle{ 0.0f, 0.0f, 0.0f, 20.0f });
        AoeLanding inFire[2] = { { 1.0f, 0.0f, 0.0f }, { 19.9f, 0.0f, 0.0f } };
        CHECK(ChooseClearAoeLanding(everywhere, leaving, inFire, 2) == -1);
        CHECK(ChooseClearAoeLanding(everywhere, leaving, inFire, 0) == -1);

        // The fire being left is a no-go on its own, without any listed hazard.
        std::vector<AoeHazardCircle> none;
        CHECK(ChooseClearAoeLanding(none, leaving, inFire, 2) == 1);
        AoeLanding inLeaving[2] = { { 1.0f, 0.0f, 0.0f }, { 3.0f, 0.0f, 0.0f } };
        CHECK(ChooseClearAoeLanding(none, leaving, inLeaving, 2) == -1);
        std::cout << "  [PASS] widened clear-landing search, no move when all stand in fire\n";
    }

    CHECK(kAoeFallbackStepYd == 12.0f);
    CHECK(kAoeFallbackWideStepYd == 20.0f);
    CHECK(kTrapScanRangeYd == 30.0f);

    // Tank drag (Venoxis P2: Poison Cloud 23861 is an 8 yd persistent-area
    // circle dropped under the boss): the step must take the boss, and the
    // melee around it, out of the cloud - the tank alone stepping to melee
    // reach only saves itself while the boss keeps standing in it. The step
    // is radius + both reaches + a margin, bounded by the hazard scan; the
    // landing must clear the same sum by the margin, and the cap is never
    // below that need (TankDragFitsCap).
    CHECK(TankDragStep(8.0f, 3.0f, 1.5f) == 14.0f);
    CHECK(TankDragStep(8.0f, 3.0f, 1.5f) <= kMaxTankDragStepYd);
    CHECK(!TankLandingDragsTargetOut(9.0f, 8.0f, 3.0f, 1.5f));
    CHECK(!TankLandingDragsTargetOut(12.0f, 8.0f, 3.0f, 1.5f));
    CHECK(TankLandingDragsTargetOut(13.0f, 8.0f, 3.0f, 1.5f));
    CHECK(TankLandingDragsTargetOut(14.0f, 8.0f, 3.0f, 1.5f));
    // The cap and the landing test must agree: a step the caller can take must
    // be a landing the drag test accepts, or the drag pass can never satisfy
    // it and the tank silently falls back to the bot-only escape. A tank at
    // the cloud centre finds a landing for a 15 yd cloud with a 10 yd target
    // reach and a 3 yd bot reach, and for the largest supported radius.
    CHECK(TankDragFitsCap(15.0f, 10.0f, 3.0f));
    CHECK(TankDragStep(15.0f, 10.0f, 3.0f) <= kMaxTankDragStepYd);
    CHECK(TankLandingDragsTargetOut(TankDragStep(15.0f, 10.0f, 3.0f), 15.0f, 10.0f, 3.0f));
    CHECK(TankDragFitsCap(kMaxAoeAvoidRadiusYd, 10.0f, 3.0f));
    CHECK(TankLandingDragsTargetOut(TankDragStep(kMaxAoeAvoidRadiusYd, 10.0f, 3.0f),
        kMaxAoeAvoidRadiusYd, 10.0f, 3.0f));
    // A need past the cap (a 15 yd cloud with a 30 yd reach) is refused, so the
    // caller drops the drag instead of the cap step that could never pass it.
    CHECK(!TankDragFitsCap(15.0f, 30.0f, 3.0f));
    CHECK(!TankDragFitsCap(15.0f, 10.0f, 15.0f));
    std::cout << "  [PASS] tank drag step takes the boss out of the cloud\n";

    // Only a hostile, non-positive circle is a hazard. The caster-friendly
    // exemption applies to a player-controlled caster only (a mage's Blizzard,
    // a pet's or a charmed unit's cloud): a trigger NPC's damaging cloud hurts
    // everyone, so a friendly-to-all creature still marks a hazard. A positive
    // ground effect is no danger, and the dodge cap still gates the circle (a
    // 30 yd pool is not stepped out of).
    CHECK(!DynObjIsHostileHazard(false, true, true, 8.0f));   // friendly player's cloud
    CHECK(DynObjIsHostileHazard(false, true, false, 8.0f));   // enemy player's cloud
    CHECK(DynObjIsHostileHazard(false, false, true, 8.0f));   // friendly creature's (trigger NPC) cloud
    CHECK(DynObjIsHostileHazard(false, false, false, 8.0f));  // hostile cloud
    CHECK(!DynObjIsHostileHazard(true, false, false, 8.0f));  // positive effect
    CHECK(!DynObjIsHostileHazard(true, true, false, 8.0f));   // positive player effect
    CHECK(!DynObjIsHostileHazard(false, false, false, 30.0f)); // past the dodge cap
    CHECK(!DynObjIsHostileHazard(false, false, false, 0.0f));  // no radius
    std::cout << "  [PASS] friendly or positive ground effects are no hazard\n";
    // A live ground ring (CREATE_AREATRIGGER, e.g. Flamestrike 8422: school
    // damage, a create-areatrigger effect and a periodic-dummy aura) marks a
    // hazard through its hurting effects only: the school-damage effect and a
    // periodic-damage aura, both non-positive. The create-areatrigger effect
    // itself, the periodic dummy, a persistent-area aura (the dynobj sensor
    // owns that cloud) and any positive effect mark nothing.
    CHECK(DamagingAreaTriggerEffect(2, 0, false));    // school damage, e.g. Flamestrike eff0
    CHECK(!DamagingAreaTriggerEffect(2, 0, true));    // positive school damage
    CHECK(DamagingAreaTriggerEffect(6, 3, false));    // periodic-damage aura
    CHECK(!DamagingAreaTriggerEffect(6, 3, true));    // positive periodic aura
    CHECK(!DamagingAreaTriggerEffect(6, 226, false)); // periodic dummy, e.g. Flamestrike eff2
    CHECK(!DamagingAreaTriggerEffect(179, 0, false)); // the create-areatrigger effect itself
    CHECK(!DamagingAreaTriggerEffect(27, 3, false));  // persistent aura: the dynobj sensor's cloud
    CHECK(!DamagingAreaTriggerEffect(0, 0, false));   // no effect
    std::cout << "  [PASS] only hurting areatrigger effects mark a hazard\n";

    // #1080: a listed proximity mine (Gnomeregan's Dark Iron Land Mine 8035: Detonation on any player within 10 yd once armed).
    // The ring is the core's trigger range plus both combat reaches plus the margin (SmartAI tests IsWithinDistInMap, which
    // adds them); only the listed map and entry count; every role but a tank with more than the lead time of arming left keeps
    // out of it; a landing of a step-out must clear the ring of another mine.
    ai::ProximityMine const* const mine = ai::FindProximityMine(90, 8035);
    CHECK(mine && mine->triggerYd == 10.0f);
    CHECK(!ai::FindProximityMine(90, 6212));   // the Agent that summons it is no mine
    CHECK(!ai::FindProximityMine(349, 8035));  // the entry on another map
    float const botReach = 1.5f, mineReach = 1.5f;
    CHECK(ai::ProximityMineRingYd(*mine, mineReach, botReach) == 10.0f + mineReach + botReach + ai::kProximityMineMarginYd);
    CHECK(ai::ProximityMineRingYd(*mine, mineReach, botReach) == 14.5f);
    // No fixed cap: a wider mine reach widens the real detonation range, and a ring capped under it would call a spot safe
    // that the core fires on.
    CHECK(ai::ProximityMineRingYd(*mine, 5.0f, botReach) == 10.0f + 5.0f + botReach + ai::kProximityMineMarginYd);
    // The lead time is the ring crossed at the bot's run speed plus the scheduling margin: 14.5 yd at 7 yd/s is 2071 ms,
    // and 400 ms of scheduling makes it 2471 ms. A slowed bot gets a longer lead, and a non-positive speed falls back to
    // the core's baseline run speed.
    std::uint32_t const leadMs = ai::ProximityMineLeadTimeMs(14.5f, 7.0f);
    CHECK(leadMs == 2471);
    CHECK(ai::ProximityMineLeadTimeMs(14.5f, 3.5f) == 4542); // a 50 % slow: twice the travel time
    CHECK(ai::ProximityMineLeadTimeMs(14.5f, 0.0f) == leadMs); // no speed read: the baseline
    CHECK(ai::ProximityMineAvoidedBy(true, true, true, false, true, false, 4000, 0)); // a healer steps out of an arming mine
    CHECK(ai::ProximityMineAvoidedBy(true, true, true, false, true, true, 0, 0));     // ... armed
    CHECK(ai::ProximityMineAvoidedBy(true, true, true, true, false, false, 4000, leadMs));  // a tank out of combat
    CHECK(!ai::ProximityMineAvoidedBy(true, true, true, true, true, false, 4000, leadMs));  // the tank holds the pack with 4 s of arming left
    CHECK(ai::ProximityMineAvoidedBy(true, true, true, true, true, false, 1000, leadMs));   // ... and starts leaving with 1.0 s left
    CHECK(ai::ProximityMineAvoidedBy(true, true, true, true, true, false, leadMs, leadMs));
    CHECK(!ai::ProximityMineAvoidedBy(true, true, true, true, true, false, leadMs + 1, leadMs));
    CHECK(!ai::ProximityMineAvoidedBy(true, true, true, true, true, false, -1, leadMs)); // a permanent arming aura never arms: hold
    CHECK(!ai::ProximityMineAvoidedBy(false, true, true, false, true, false, 4000, leadMs)); // AvoidCreatureAuras off: a no-op
    CHECK(!ai::ProximityMineAvoidedBy(false, true, true, false, true, true, 0, leadMs));  // ... armed or arming
    CHECK(!ai::ProximityMineAvoidedBy(true, false, true, false, true, false, 4000, leadMs)); // a dead mine
    CHECK(!ai::ProximityMineAvoidedBy(true, true, false, false, true, false, 4000, leadMs)); // a friendly one (never the party's own)
    CHECK(ai::ProximityMineAvoidedBy(true, true, true, true, true, true, 0, leadMs)); // #1133: the tank steps out of an armed mine
    CHECK(!ai::ProximityMineAvoidedBy(false, true, true, true, true, true, 0, leadMs)); // AvoidCreatureAuras off: still a no-op for the tank
    CHECK(mine->armingAura == 11816);
    // The tank's step-out drags its target out of an armed ring, never falls back to the bot-only escape: a normal and a
    // large target reach both fit the drag cap against the mine's ring.
    CHECK(ai::TankDragFitsCap(ai::ProximityMineRingYd(*mine, mineReach, botReach), 1.5f, 1.5f));
    CHECK(ai::TankDragFitsCap(ai::ProximityMineRingYd(*mine, mineReach, botReach), 5.0f, 1.5f));
    AoeHazardCircle const ring = ai::ProximityMineCircle(*mine, -775.0f, 575.0f, -290.0f, mineReach, botReach);
    CHECK(ai::InsideAoeHazard(ring, -775.0f, 575.0f + 14.4f, -290.0f));   // inside the ring
    CHECK(!ai::InsideAoeHazard(ring, -775.0f, 575.0f + 14.6f, -290.0f));  // just outside it
    CHECK(!ai::InsideAoeHazard(ring, -775.0f, 575.0f, -290.0f + 14.6f));  // the floor above it (3D)
    // The core's real range is 10 yd plus both reaches (12.5 yd here), so a landing at 11.5 yd is inside it and is rejected
    // even though it lies past the trigger range alone; the margin carries the ring to 14 yd.
    AoeHazardCircle const coreRing = ai::ProximityMineCircle(*mine, 0.0f, 0.0f, 0.0f, 1.5f, 1.0f);
    CHECK(ai::ProximityMineRingYd(*mine, 1.5f, 1.0f) == 14.0f);
    CHECK(ai::InsideAoeHazard(coreRing, 0.0f, 11.5f, 0.0f));
    CHECK(ai::InsideAoeHazard(coreRing, 0.0f, 13.5f, 0.0f));
    CHECK(!ai::InsideAoeHazard(coreRing, 0.0f, 14.1f, 0.0f));
    // The healer of the 12-08 run stood 4.7 yd from the stand with a mine at an Agent's feet 3 yd off it: inside; a landing well
    // past both mines is not, and it is judged against the other mines too.
    std::vector<AoeHazardCircle> mines = { ring, ai::ProximityMineCircle(*mine, -775.0f, 590.0f, -290.0f, mineReach, botReach) };
    CHECK(LandingInsideHazard(mines, -775.0f, 580.0f, -290.0f));
    CHECK(LandingInsideHazard(mines, -775.0f, 600.0f, -290.0f));   // clear of the first, inside the second
    CHECK(!LandingInsideHazard(mines, -775.0f, 555.0f, -290.0f));
    // A landing is judged against mines out to the widest landing plus a ring, not the 15 yd trigger list: a mine 18 yd off
    // with a candidate 14 yd that way (4 yd from it) is inside the scan and its ring (Codex review of #1083). The scan query
    // adds both reaches itself, the ring's reach terms.
    CHECK(ai::ProximityMineScanYd(*mine, ai::kWidestAoeStepYd) == ai::kWidestAoeStepYd + 10.0f + ai::kProximityMineMarginYd + 1.0f);
    CHECK(ai::ProximityMineScanYd(*mine, ai::kWidestAoeStepYd) > 18.0f && 18.0f > kMaxAoeAvoidRadiusYd);
    CHECK(ai::ProximityMineScanYd(*mine, kMaxTankDragStepYd) == kMaxTankDragStepYd + 10.0f + ai::kProximityMineMarginYd + 1.0f);
    CHECK(LandingInsideHazard(std::vector<AoeHazardCircle>{ai::ProximityMineCircle(*mine, 38.0f, 0.0f, 0.0f, mineReach, botReach)},
        30.0f, 0.0f, 0.0f));
    // The movement hazard a live mine is registered with reaches a yard past the ring, so a chase is not drawn back to its rim.
    CHECK(ai::ProximityMineHazardYd(*mine, mineReach, botReach) ==
        ai::ProximityMineRingYd(*mine, mineReach, botReach) + ai::kProximityMineHazardMarginYd);
    AoeHazardCircle const farMine = ai::ProximityMineCircle(*mine, 18.0f, 0.0f, 0.0f, mineReach, botReach);
    CHECK(LandingInsideHazard(std::vector<AoeHazardCircle>{farMine}, 14.0f, 0.0f, 0.0f));
    // A leash walk that starts and ends clear of a ring but crosses it is a walk into the mine (Codex review of #1083).
    AoeHazardCircle const m = ai::ProximityMineCircle(*mine, 0.0f, 0.0f, 0.0f, mineReach, botReach); // ring 14.5
    CHECK(ai::WalkEntersAoeHazard(m, -20.0f, 0.0f, 0.0f, 20.0f, 0.0f, 0.0f));   // across the middle
    CHECK(ai::WalkEntersAoeHazard(m, -20.0f, 8.0f, 0.0f, 20.0f, 8.0f, 0.0f));   // a chord, 8 yd off the centre
    CHECK(!ai::WalkEntersAoeHazard(m, -20.0f, 15.0f, 0.0f, 20.0f, 15.0f, 0.0f)); // passes 15 yd off: clear
    CHECK(ai::WalkEntersAoeHazard(m, -20.0f, 0.0f, 0.0f, 5.0f, 0.0f, 0.0f));    // ends inside
    CHECK(!ai::WalkEntersAoeHazard(m, 5.0f, 0.0f, 0.0f, 20.0f, 0.0f, 0.0f));    // starts inside, walks out: no refusal
    CHECK(!ai::WalkEntersAoeHazard(m, -20.0f, 0.0f, 0.0f, -15.0f, 0.0f, 0.0f));  // stops short of the ring
    CHECK(!ai::WalkEntersAoeHazard(m, -20.0f, 0.0f, 0.0f, -20.0f, 0.0f, 0.0f)); // no walk at all
    CHECK(!ai::WalkEntersAoeHazard(AoeHazardCircle{}, -20.0f, 0.0f, 0.0f, 20.0f, 0.0f, 0.0f)); // no radius

    AoeHazardCircle flatCloud{0.0f, 0.0f, 0.0f, 4.0f};
    flatCloud.flat = true;
    CHECK(ai::RouteEntersAoeHazard(flatCloud, {{-5.0f, 3.99f, 0.0f}, {5.0f, 3.99f, 5.0f}}));
    CHECK(ai::RouteEntersAoeHazard(flatCloud, {{-8.0f, 0.0f, 2.0f}, {8.0f, 0.0f, 10.0f}}));
    CHECK(!ai::RouteEntersAoeHazard(flatCloud, {{-8.0f, 0.0f, 6.0f}, {8.0f, 0.0f, 10.0f}}));
    CHECK(!ai::RouteEntersAoeHazard(flatCloud, {{0.0f, 0.0f, 0.0f}, {5.0f, 0.0f, 0.0f}}));

    // A mine's step-out is scored on the route it walks: it must leave the ring within one ring radius of ground
    // (the lead time's travel at run speed) and never come back in. Bends toward the mine are the escape itself
    // while inside; outside, only a leg that comes within the ring is a return.
    ai::AoeHazardCircle const escapeRing{ 0.0f, 0.0f, 0.0f, 14.5f };
    CHECK(ai::MineEscapeRouteFits(escapeRing, { { 0.0f, 13.0f, 0.0f }, { 0.0f, 16.0f, 0.0f } })); // radial out: 1.5 yd inside
    // A corridor jog inward, then out: 3.5 yd inside, under the 15 yd budget.
    CHECK(ai::MineEscapeRouteFits(escapeRing, { { 0.0f, 13.0f, 0.0f }, { 0.0f, 12.0f, 0.0f }, { 0.0f, 15.0f, 0.0f } }));
    // A leg that bends back toward the mine but stays outside the ring is a corner, not a return.
    CHECK(ai::MineEscapeRouteFits(escapeRing, { { 0.0f, 13.0f, 0.0f }, { 0.0f, 16.0f, 0.0f }, { 0.0f, 15.0f, 0.0f } }));
    // The far-side landing: out of the ring, but 19.5 yd of ground stays inside, over the lead time's travel.
    CHECK(!ai::MineEscapeRouteFits(escapeRing, { { 0.0f, 5.0f, 0.0f }, { 0.0f, -15.0f, 0.0f } }));
    // A route that leaves and then comes back in, and one that ends inside.
    CHECK(ai::RouteReentersAoe(escapeRing, { { 0.0f, 16.0f, 0.0f }, { 0.0f, 12.0f, 0.0f } }));
    CHECK(!ai::MineEscapeRouteFits(escapeRing, { { 0.0f, 16.0f, 0.0f }, { 0.0f, 12.0f, 0.0f } }));
    CHECK(!ai::MineEscapeRouteFits(escapeRing, { { 0.0f, 13.0f, 0.0f }, { 0.0f, 10.0f, 0.0f } }));
    // A leg that stays clear of the ring is no re-entry; a leg across the ring is; two points inside are the
    // escape continuing.
    CHECK(!ai::RouteReentersAoe(escapeRing, { { 0.0f, 20.0f, 0.0f }, { 0.0f, 16.0f, 0.0f }, { 0.0f, 20.0f, 0.0f } }));
    CHECK(ai::RouteReentersAoe(escapeRing, { { 0.0f, 20.0f, 0.0f }, { 0.0f, 10.0f, 0.0f }, { 0.0f, 20.0f, 0.0f } }));
    CHECK(!ai::RouteReentersAoe(escapeRing, { { 0.0f, 13.0f, 0.0f }, { 3.0f, 13.0f, 0.0f } }));
    CHECK(ai::MineEscapeRouteFits(escapeRing, { { 0.0f, 16.0f, 0.0f }, { 0.0f, 20.0f, 0.0f } })); // outside to outside
    // The exit distance itself: the lead budget rejects 19.5 yd, but the route is still a clean exit (it never
    // comes back in), so a wall-forced detour can be the last resort instead of standing in the ring.
    CHECK(ai::MineEscapeRouteExitYd(escapeRing, { { 0.0f, 5.0f, 0.0f }, { 0.0f, -15.0f, 0.0f } }) > 19.49f);
    CHECK(ai::MineEscapeRouteExitYd(escapeRing, { { 0.0f, 5.0f, 0.0f }, { 0.0f, -15.0f, 0.0f } }) < 19.51f);
    CHECK(ai::MineEscapeRouteExitYd(escapeRing, { { 0.0f, 13.0f, 0.0f }, { 0.0f, 10.0f, 0.0f } }) < 0.0f); // ends inside
    CHECK(ai::MineEscapeRouteExitYd(escapeRing, { { 0.0f, 16.0f, 0.0f }, { 0.0f, 12.0f, 0.0f } }) < 0.0f); // comes back in
    CHECK(ai::MineEscapeRouteExitYd(escapeRing, { { 0.0f, 13.0f, 0.0f }, { 0.0f, 16.0f, 0.0f } }) < 1.51f);
    // The active mine's own ring is in the hazard list too: the route's waypoints are inside it while the bot
    // leaves, and staying inside until the first exit is not an entry (checking the segment end alone vetoed
    // every such route).
    std::vector<ai::AoePoint> const insideWaypoints =
        { { 0.0f, 13.0f, 0.0f }, { 0.0f, 8.0f, 0.0f }, { 0.0f, 16.0f, 0.0f } };
    CHECK(ai::MineEscapeRouteExitYd(escapeRing, insideWaypoints) > 11.49f);  // 5 + 6.5 yd inside
    CHECK(!ai::RouteEntersAoeHazard(escapeRing, insideWaypoints));
    // A second mine along the way: the exit from the first may not walk into its ring (the exact dispatch skips
    // the hazard rewrite). The landing just past the first mine's rim is clear; one beyond the second is not.
    ai::AoeHazardCircle const secondMine{ 0.0f, 40.0f, 0.0f, 14.5f };
    CHECK(ai::RouteEntersAoeHazard(secondMine, { { 0.0f, 13.0f, 0.0f }, { 0.0f, 60.0f, 0.0f } }));
    CHECK(!ai::RouteEntersAoeHazard(secondMine, { { 0.0f, 13.0f, 0.0f }, { 0.0f, 20.0f, 0.0f } }));
    // A leg that passes within the radius on the way is an entry even though both ends are clear.
    CHECK(ai::RouteEntersAoeHazard(secondMine, { { -20.0f, 40.0f, 0.0f }, { 20.0f, 40.0f, 0.0f } }));
    CHECK(!ai::RouteEntersAoeHazard(secondMine, { { -20.0f, 25.0f, 0.0f }, { -20.0f, 55.0f, 0.0f } }));
    // A route that starts inside a circle and leaves is a way out; coming back in is an entry.
    CHECK(!ai::RouteEntersAoeHazard(secondMine, { { 0.0f, 40.0f, 0.0f }, { 0.0f, 60.0f, 0.0f } }));
    CHECK(ai::RouteEntersAoeHazard(secondMine, { { 0.0f, 40.0f, 0.0f }, { 0.0f, 60.0f, 0.0f }, { 0.0f, 20.0f, 0.0f } }));
    CHECK(!ai::RouteEntersAoeHazard(AoeHazardCircle{}, { { 0.0f, 0.0f, 0.0f }, { 0.0f, 40.0f, 0.0f } })); // no radius
    // The route's ground to the ring edge, not the landing's distance: a straight 20 yd walk from the centre of a
    // 14.5 yd ring leaves after 14.5 yd, a walk that ends inside reports -1 and a start outside reports 0.
    ai::AoeHazardCircle const routeRing{ 0.0f, 0.0f, 0.0f, 14.5f };
    std::vector<ai::AoePoint> const longRoute = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 20.0f, 0.0f } };
    CHECK(ai::RouteInsideLengthYd(routeRing, longRoute) > 14.49f && ai::RouteInsideLengthYd(routeRing, longRoute) < 14.51f);
    std::vector<ai::AoePoint> const shortRoute = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 10.0f, 0.0f } };
    CHECK(ai::RouteInsideLengthYd(routeRing, shortRoute) < 0.0f);
    std::vector<ai::AoePoint> const outsideRoute = { { 0.0f, 20.0f, 0.0f }, { 0.0f, 30.0f, 0.0f } };
    CHECK(ai::RouteInsideLengthYd(routeRing, outsideRoute) == 0.0f);
    std::vector<ai::AoePoint> const bentRoute = { { 0.0f, 5.0f, 0.0f }, { 0.0f, 10.0f, 0.0f }, { 0.0f, 12.0f, 0.0f }, { 0.0f, 17.0f, 0.0f } };
    CHECK(ai::RouteInsideLengthYd(routeRing, bentRoute) > 9.49f && ai::RouteInsideLengthYd(routeRing, bentRoute) < 9.51f); // 5 + 2 + 2.5 yd
    std::cout << "  [PASS] proximity mines: derived ring, listed entries, roles (lead time for the tank), landings and walks\n";

    // #1116: a live mine's ring as a keep-out row holds follow and chase like a listed creature aura. The row's pulse and keep-out
    // are the mine's ring, never tank-exempt (the tank pass is ProximityMineAvoidedBy's), and a follow goal inside the ring is not a
    // follow: a bot 15 yd out whose goal stands 3 yd from the mine plans an approach to the hold ring (or a hold), while a goal 30 yd
    // away leaves the native follow alone.
    ai::CreatureAuraKeepout const mineKeepout = ai::ProximityMineKeepoutRow(*mine, mineReach, botReach);
    CHECK(mineKeepout.mapId == 90u && mineKeepout.creatureEntry == 8035u);
    CHECK(mineKeepout.keepoutRadius == ai::ProximityMineRingYd(*mine, mineReach, botReach)); // trigger range plus both reaches plus the margin
    CHECK(mineKeepout.pulseRadius == mineKeepout.keepoutRadius);
    CHECK(mineKeepout.keepoutRadius > ai::ProximityMineRingYd(*mine)); // never the reach-free ring: the core fires at 14.5 yd
    CHECK(!mineKeepout.tankExempt);
    float hx = 0.0f, hy = 0.0f;
    CHECK(ai::PlanCreatureAuraFollow(mineKeepout, false, 15.0f, 0.0f, 3.0f, 0.0f, 0.0f, 0.0f, hx, hy) !=
        ai::CreatureAuraFollowStep::Follow); // the goal is inside the ring: no follow
    CHECK(ai::PlanCreatureAuraFollow(mineKeepout, false, 15.0f, 0.0f, 30.0f, 0.0f, 0.0f, 0.0f, hx, hy) ==
        ai::CreatureAuraFollowStep::Follow); // the goal is well past the ring: follow
    // A goal between the reach-free ring (11.5 yd) and the core's detonation range (14.5 yd): the follow and the chase
    // still stop outside it.
    CHECK(ai::PlanCreatureAuraFollow(mineKeepout, false, 20.0f, 0.0f, 14.0f, 0.0f, 0.0f, 0.0f, hx, hy) !=
        ai::CreatureAuraFollowStep::Follow);
    CHECK(ai::PlanCreatureAuraFollow(mineKeepout, false, 20.0f, 0.0f, 13.0f, 0.0f, 0.0f, 0.0f, hx, hy) !=
        ai::CreatureAuraFollowStep::Follow);
    std::cout << "  [PASS] a live mine's ring is a keep-out row for follow and chase\n";

    // #1116: the stand-pull walk is judged by the path the navmesh takes, not only its straight line A->B. A two-leg path around the
    // ring is clear; a path whose second leg crosses the ring is refused although the straight line A->B misses it (the old
    // WalkEntersAoeHazard result); a walk that starts inside and leaves on leg 1 is the allowed ring exit; leaving and coming back on
    // a later leg is refused.
    // These walks were drawn for the reach-free ring (the trigger range plus the margin), so they use
    // the reach-free circle; the reach-aware one is a few yards wider and is the step-out's.
    ai::AoeHazardCircle const pathRing = ai::ProximityMineCircle(*mine, 0.0f, 0.0f, 0.0f);
    using WalkPath = std::vector<std::array<float, 3>>;
    WalkPath const around = { { -20.0f, -20.0f, 0.0f }, { -20.0f, 20.0f, 0.0f }, { 20.0f, 20.0f, 0.0f } };
    // #1248 pin: the inverted geometry (a chord that crosses the ring, a path whose legs avoid it) is allowed.
    CHECK(ai::WalkEntersAoeHazard(pathRing, -20.0f, -20.0f, 0.0f, 20.0f, 20.0f, 0.0f)); // the chord crosses the ring
    CHECK(!ai::PathEntersAoeHazard(pathRing, around)); // both legs 20 yd off the centre
    WalkPath const detour = { { -20.0f, 13.0f, 0.0f }, { -20.0f, -13.0f, 0.0f }, { 20.0f, 13.0f, 0.0f } };
    CHECK(!ai::WalkEntersAoeHazard(pathRing, -20.0f, 13.0f, 0.0f, 20.0f, 13.0f, 0.0f)); // the straight line misses (13 yd off)
    CHECK(ai::PathEntersAoeHazard(pathRing, detour)); // but the second leg crosses the ring
    WalkPath const out = { { 3.0f, 0.0f, 0.0f }, { 20.0f, 0.0f, 0.0f }, { 25.0f, 5.0f, 0.0f } };
    CHECK(!ai::PathEntersAoeHazard(pathRing, out)); // starts inside, leaves on leg 1: the way out
    WalkPath const back = { { 3.0f, 0.0f, 0.0f }, { 20.0f, 0.0f, 0.0f }, { 25.0f, 5.0f, 0.0f }, { 5.0f, 0.0f, 0.0f } };
    CHECK(ai::PathEntersAoeHazard(pathRing, back)); // leaves on leg 1, back in on leg 3
    CHECK(!ai::PathEntersAoeHazard(pathRing, WalkPath{ { 20.0f, 0.0f, 0.0f } })); // fewer than two points: no walk

    // #1116 r2: a repeated start (a stitched path puts its start first) collapses, so a bot inside a ring is not refused the
    // walk out; every leg up to the first point outside the ring is that way out; a walk that never leaves is a walk into it.
    WalkPath const repeated = { { 3.0f, 0.0f, 0.0f }, { 3.0f, 0.0f, 0.0f }, { 20.0f, 0.0f, 0.0f } };
    CHECK(!ai::PathEntersAoeHazard(pathRing, repeated)); // the repeat is no leg: the way out
    WalkPath const stillInside = { { 3.0f, 0.0f, 0.0f }, { 6.0f, 0.0f, 0.0f }, { 9.0f, 0.0f, 0.0f }, { 20.0f, 0.0f, 0.0f } };
    CHECK(!ai::PathEntersAoeHazard(pathRing, stillInside)); // legs 1-3 stay inside, leg 4 is the way out
    WalkPath const inside = { { 3.0f, 0.0f, 0.0f }, { 5.0f, 0.0f, 0.0f } };
    CHECK(ai::PathEntersAoeHazard(pathRing, inside)); // starts and stays inside
    WalkPath const noLeg = { { 20.0f, 0.0f, 0.0f }, { 20.0f, 0.0f, 0.0f } };
    CHECK(!ai::PathEntersAoeHazard(pathRing, noLeg)); // the repeat leaves one point: no walk
    WalkPath const stoodStill = { { 3.0f, 0.0f, 0.0f }, { 3.0f, 0.0f, 0.0f } };
    CHECK(!ai::PathEntersAoeHazard(pathRing, stoodStill)); // {start, start} inside is no walk, not a refusal of the way out
    std::cout << "  [PASS] the stand-pull walk is judged by its path\n";

    // #1116 r2: follow and chase hold at a mine's ring only on the bot's own floor; the row's radii are the ring's slice at that
    // height (the bands are 2D, the ring is 3D).
    ai::CreatureAuraKeepout onFloor{};
    ai::CreatureAuraKeepout offFloor{};
    CHECK(ai::ProximityMineKeepoutRowAt(*mine, mineReach, botReach, 0.0f, onFloor));
    CHECK(onFloor.keepoutRadius == ai::ProximityMineRingYd(*mine, mineReach, botReach) && onFloor.pulseRadius == onFloor.keepoutRadius);
    CHECK(ai::ProximityMineKeepoutRowAt(*mine, mineReach, botReach, 5.0f, offFloor));
    float const ringOnFloor = ai::ProximityMineRingYd(*mine, mineReach, botReach);
    CHECK(std::fabs(offFloor.keepoutRadius - std::sqrt(ringOnFloor * ringOnFloor - 25.0f)) < 0.001f); // the ring's slice at 5 yd up
    // #1248 pin: the exact ring height is outside the band (off == ring: no row), and a
    // spot just inside it still gets a tiny slice; the sign of dz is ignored both ways.
    CHECK(!ai::ProximityMineKeepoutRowAt(*mine, mineReach, botReach, ringOnFloor, offFloor));
    CHECK(ai::ProximityMineKeepoutRowAt(*mine, mineReach, botReach, ringOnFloor - 0.01f, offFloor));
    CHECK(offFloor.keepoutRadius > 0.0f && offFloor.keepoutRadius < 1.0f);
    CHECK(!ai::ProximityMineKeepoutRowAt(*mine, mineReach, botReach, -ringOnFloor, offFloor));
    CHECK(ai::ProximityMineKeepoutRowAt(*mine, mineReach, botReach, -ringOnFloor + 0.01f, offFloor));
    CHECK(ai::ProximityMineKeepoutRowAt(*mine, mineReach, botReach, 13.0f, offFloor)); // 13 yd up is still inside the 14.5 yd ring
    CHECK(!ai::ProximityMineKeepoutRowAt(*mine, mineReach, botReach, 15.0f, offFloor)); // 15 yd up is outside it
    std::cout << "  [PASS] a mine holds a bot only on its own floor\n";

    // #1116 r3: the hold's height is the closer of the bot's spot and the goal: a bot 15 yd above a mine whose goal stands at the
    // mine's level is held (dz 0), a goal 15 yd up over a bot on the mine's floor too; both above (15 yd) is no row at the ring
    CHECK(ai::ProximityMineHoldDz(0.0f, 15.0f, 0.0f) == 0.0f);  // the goal is at the mine's level
    CHECK(ai::ProximityMineHoldDz(0.0f, 0.0f, 15.0f) == 0.0f);  // the bot stands at the mine's level
    CHECK(ai::ProximityMineHoldDz(0.0f, 15.0f, 16.0f) == 15.0f); // both above: the closer one
    CHECK(!ai::ProximityMineKeepoutRowAt(*mine, mineReach, botReach, ai::ProximityMineHoldDz(0.0f, 15.0f, 16.0f), offFloor));
    std::cout << "  [PASS] the hold reads the bot's and the goal's height\n";

    // #1116 r3: the shared hold's own transition (ScanKeepoutHold, what MovementAction::HoldOutsideKeepout returns) is driven with a
    // fake scan of one armed hostile 8035 on map 90, for the follow and the chase lane each with its own engaged state: held with
    // zero dispatches while the mine stands, released (engaged cleared) and dispatching again the tick the scan is empty.
    {
        struct FakeUnit { int guid; bool alive; bool hostile; };
        auto holds = [&](FakeUnit const& u)
        {
            ai::CreatureAuraKeepout row{};
            return ai::ProximityMineAvoidedBy(true, u.alive, u.hostile, false, false, true, 0, 0) &&
                ai::ProximityMineKeepoutRowAt(*mine, mineReach, botReach, 0.0f, row);
        };
        std::vector<FakeUnit> scan = { { 7, true, true } };
        int followEngaged = 0, chaseEngaged = 0;
        int followDispatch = 0, chaseDispatch = 0;
        auto tick = [&](int& engaged, int& dispatches)
        {
            std::vector<int> guids;
            for (FakeUnit const& u : scan)
                guids.push_back(u.guid);
            bool const held = ai::ScanKeepoutHold(guids, engaged, [&](int const& g)
            {
                for (FakeUnit const& u : scan)
                    if (u.guid == g)
                        return holds(u);
                return false;
            });
            if (!held)
                ++dispatches; // the native follow / chase starts only when the hold lets go
            return held;
        };
        for (int i = 0; i < 3; ++i)
        {
            CHECK(tick(followEngaged, followDispatch));
            CHECK(tick(chaseEngaged, chaseDispatch));
        }
        CHECK(followDispatch == 0 && chaseDispatch == 0);
        CHECK(followEngaged == 7 && chaseEngaged == 7);
        // The mine dies (or leaves the scan): each lane lets go on its own tick and dispatches, with no stale engaged state.
        scan.clear();
        CHECK(!tick(followEngaged, followDispatch));
        CHECK(followEngaged == 0 && followDispatch == 1 && chaseEngaged == 7 && chaseDispatch == 0);
        CHECK(!tick(chaseEngaged, chaseDispatch));
        CHECK(chaseEngaged == 0 && chaseDispatch == 1);
        // A dead or non-hostile mine never holds a lane.
        scan = { { 7, false, true }, { 8, true, false } };
        CHECK(!tick(followEngaged, followDispatch) && followDispatch == 2);
        // A lane that held one candidate hands over to a later one without a dispatch in between.
        scan = { { 9, false, true }, { 7, true, true } };
        CHECK(tick(followEngaged, followDispatch) && followEngaged == 7 && followDispatch == 2);
        std::cout << "  [PASS] the shared hold engages, holds and releases each lane from a fake scan\n";
    }

    TestPackGuard();
    TestKeepLanding();
    TestKeepCreatureLanding();
    TestBodyReach();
    TestPackLaunch();
    TestPackLastResort();
    TestCloudWalk();
    TestCloudFollow();

    std::cout << "All avoid-aoe policy tests passed.\n";
    // #1265 the way the bot came: a 5 yd cloud at 0 0, bot in its middle.
    {
        auto const any = [](std::size_t) { return true; };
        auto const no = [](std::size_t) { return false; };
        auto const pick = [&](AoeTrailWalks& trail, std::vector<AoeLineExit> const& spots, float pathYd, int& reads, float anchorX = 0.0f)
        {
            return AoeTankSpotPick(spots, anchorX, 0.0f, 0.0f, 0.0f, kAoeRangedAnchorYd, any, no,
                [&](std::size_t i) { return trail.Of(i, spots[i], [&] { ++reads; return pathYd; }); });
        };
        int reads = 0;
        AoeTrailWalks ramp{ 0, 0, 0, 0, 0, 5.0f, false };
        std::vector<AoeLineExit> const up = {{3, 0, 9, 0, true, true}, {7, 0, 0, 0, true}};
        CHECK(pick(ramp, up, 9.5f, reads) == 1); // a trail point up the ramp is no way out
        std::vector<AoeLineExit> const flat = {{3, 0, 0, 0, true, true}, {7, 0, 0, 0, true}};
        AoeTrailWalks far{ 0, 0, 0, 0, 0, 5.0f, false }, longer = far, shorter = far;
        CHECK(pick(far, flat, 17.5f, reads) == 1); // more than the radius and 12 yd of walking
        CHECK(pick(longer, flat, 12.0f, reads) == 1); // ranked by the walk, not the map
        CHECK(pick(shorter, flat, 6.0f, reads) == 0);
        // Four path reads a decision, kept for its next try.
        std::vector<AoeLineExit> six;
        for (int k = 0; k < 6; ++k)
            six.push_back({float(k + 1), 0, 0, 0, true, true});
        AoeTrailWalks spent{ 0, 0, 0, 0, 0, 5.0f, false };
        reads = 0;
        CHECK(pick(spent, six, -1.0f, reads) == -1 && reads == 4);
        CHECK(pick(spent, six, -1.0f, reads) == -1 && reads == 4);
        // A tank keeps his anchor's bound, in the wide try too.
        std::vector<AoeLineExit> const back = {{-4, 0, 0, 0, true, true}};
        AoeTrailWalks tank{ 0, 0, 0, 6, 0, 5.0f, true }, mage{ 0, 0, 0, 6, 0, 5.0f, false };
        CHECK(pick(tank, back, 4.0f, reads, 6.0f) == -1);
        CHECK(pick(mage, back, 4.0f, reads, 6.0f) == 0);
    }
    std::cout << "  [PASS] a trail point is on the bot's floor, a short walk and inside the tank's bound\n";

    // #1265 the walk back after an anchored step that found nothing judges the way the same: not the 44 yd ramp.
    {
        std::vector<AoePoint> const way{{-9.0f, 0, 0}, {-4.0f, 0, 0}};
        auto const any = [](AoePoint const&) { return true; };
        auto const back = [&](ai::AoeTrailWalks* walks, float lastYd, float restYd)
        {
            return ai::AoeTrailBack(way, AoePoint{0, 0, 0}, walks, any, [&](std::size_t k) { return k == 1 ? lastYd : restYd; }, any);
        };
        AoeTrailWalks ramp{ 0, 0, 0, 0, 0, 5.0f, false }, flat = ramp;
        CHECK(back(&ramp, 44.0f, 10.0f) == 0);
        CHECK(back(&flat, 4.0f, 10.0f) == 1);
        CHECK(back(nullptr, 44.0f, 10.0f) == 1); // no anchored step: as before
        AoeTrailWalks tank{ 0, 0, 0, 6, 0, 5.0f, true };
        CHECK(back(&tank, 4.0f, 9.0f) == -1); // both farther than 8 yd from the fight point
    }
    std::cout << "  [PASS] the walk back keeps the trail rule\n";

    // #1265 the middle of a 7.5 yd cloud: the points inside it take none of the four reads, the free one at 12 yd is asked.
    {
        std::vector<AoePoint> const way{{12.0f, 0, 0}, {6.0f, 0, 0}, {4.0f, 0, 0}, {2.0f, 0, 0}, {0, 0, 0}};
        auto const out = [](AoePoint const& p) { return std::hypot(p.x, p.y) >= 7.5f; };
        auto const any = [](AoePoint const&) { return true; };
        int reads = 0;
        auto const path = [&](std::size_t k) { ++reads; return way[k].x; };
        AoeTrailWalks tank{ 0, 0, 0, 10, 0, 7.5f, true };
        CHECK(ai::AoeTrailBack(way, AoePoint{0, 0, 0}, &tank, out, path, any) == 0 && reads == 1);
        // The anchored step used all four: one is left for the walk back, and only one.
        AoeTrailWalks spent{ 0, 0, 0, 10, 0, 7.5f, true };
        spent.read = {{11, -1.0f}, {12, -1.0f}, {13, -1.0f}, {14, -1.0f}};
        reads = 0;
        CHECK(ai::AoeTrailBack(way, AoePoint{0, 0, 0}, &spent, out, path, any) == 0 && reads == 1);
        std::vector<AoePoint> const two{{13.0f, 0, 0}, {12.0f, 0, 0}};
        AoeTrailWalks again = spent;
        again.read.resize(4);
        reads = 0;
        CHECK(ai::AoeTrailBack(two, AoePoint{0, 0, 0}, &again, out, [&](std::size_t) { ++reads; return -1.0f; }, any) == -1 &&
            reads == 1);
    }
    std::cout << "  [PASS] the walk back asks the cloud before it reads, and keeps one read\n";

    return 0;
}
