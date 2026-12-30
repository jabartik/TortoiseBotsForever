// A healer whose hurt friend is in spell range but out of sight walks until he sees him, and the stand pull's leash
// does not take him back (Stratholme living step 32, 12-24: 43 s without a heal, the tank died).
#include "../ai/playerbot/policy/heal/HealSightWalkPolicy.h"
#include "../ai/playerbot/policy/combat/StandPullLeashPolicy.h"
#include "../ai/playerbot/policy/death/PartyRaisePolicy.h"
#include "../ai/playerbot/HealingTriagePolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <utility>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::ApproachPoint;
using ai::HealSightFacts;
using ai::RangedApproachChoice;
using ai::SelectHealSightPoint;
using ai::StandLeashMove;
using ai::StandLeashSource;

static ApproachPoint P(float x, float y, float z = 0.0f)
{
    ApproachPoint p;
    p.x = x;
    p.y = y;
    p.z = z;
    return p;
}

static HealSightFacts Stuck()
{
    HealSightFacts f;
    f.keyOn = true;
    f.inRun = true;
    f.healer = true;
    f.friendNeeds = true;
    f.inRange = true;
    f.inSight = false;
    f.pullNotArrived = false;
    return f;
}

static bool AllSteps(ApproachPoint const&, ApproachPoint const&) { return true; }

static void TestWanted()
{
    CHECK(ai::HealSightWalkWanted(Stuck()));
    HealSightFacts f = Stuck(); f.keyOn = false;        CHECK(!ai::HealSightWalkWanted(f));
    f = Stuck(); f.healer = false;                       CHECK(!ai::HealSightWalkWanted(f)); // damage dealers as before
    f = Stuck(); f.friendNeeds = false;                  CHECK(!ai::HealSightWalkWanted(f));
    f = Stuck(); f.inRange = false;                      CHECK(!ai::HealSightWalkWanted(f));
    f = Stuck(); f.inSight = true;                       CHECK(!ai::HealSightWalkWanted(f)); // he stops and heals
    f = Stuck(); f.pullNotArrived = true;                CHECK(!ai::HealSightWalkWanted(f)); // the run holds him
    f = Stuck(); f.inRun = false;                        CHECK(!ai::HealSightWalkWanted(f)); // outside a run as before
}

// A refused spot (a door, a ledge, a cloud, too far): he holds, he never takes the old walk.
static void TestStep()
{
    CHECK(ai::HealSightStepFor(false, false, false) == ai::HealSightStep::Other);
    CHECK(ai::HealSightStepFor(false, true, true) == ai::HealSightStep::Walk);
    CHECK(ai::HealSightStepFor(false, true, false) == ai::HealSightStep::Hold);
    // A sight pull: no walk of any kind to a friend he does not see, hurt and in range or not.
    HealSightFacts f = Stuck(); f.sightPull = true; f.pullNotArrived = true; f.friendNeeds = false; f.inRange = false;
    CHECK(ai::HealSightHeldByPull(f));
    CHECK(ai::HealSightStepFor(ai::HealSightHeldByPull(f), ai::HealSightWalkWanted(f), false) == ai::HealSightStep::Hold);
    f.inSight = true;                  CHECK(!ai::HealSightHeldByPull(f));
    f = Stuck();                       CHECK(!ai::HealSightHeldByPull(f));
    f.sightPull = true; f.healer = false; CHECK(!ai::HealSightHeldByPull(f));
}

static void TestPlayerDungeonHealer()
{
    // The healer is out of combat and drinking. Only the tank's fight matters.
    bool const drinking = true;
    bool const inSight = false;
    ApproachPoint const tank = P(19, 0, 8);
    std::vector<ApproachPoint> const ramp = {P(0, 0), P(0, 9), tank};
    auto const sees = [&](ApproachPoint const& point)
    {
        return point.z >= 6.0f && ai::ApproachDistanceSq(point, tank) <= 30.0f * 30.0f;
    };
    auto const step = [&](bool playerDungeonHealer, std::uint32_t mana, float health, bool safe)
    {
        bool const wakes = ai::HealSightUrgentPatient(playerDungeonHealer && drinking, mana, health, true);
        bool const wanted = !inSight && ai::HealSightUrgentPatient(playerDungeonHealer, mana, health, true);
        bool const walks = wanted && SelectHealSightPoint(ramp, sees, AllSteps,
            [safe](ApproachPoint const&) { return safe; }).valid;
        return std::make_pair(wakes, ai::HealSightStepFor(false, wanted, walks));
    };
    CHECK(step(true, 88, 79, true) == std::make_pair(true, ai::HealSightStep::Walk));
    CHECK(step(true, 96, 90, true) == std::make_pair(false, ai::HealSightStep::Other));
    CHECK(step(true, 96, 80, true) == std::make_pair(false, ai::HealSightStep::Other));
    CHECK(step(true, 88, 79, false) == std::make_pair(true, ai::HealSightStep::Hold));
    CHECK(step(true, 0, 79, true) == std::make_pair(false, ai::HealSightStep::Other));
    CHECK(step(false, 88, 79, true) == std::make_pair(false, ai::HealSightStep::Other));
    CHECK(!ai::HealSightUrgentPatient(true, 88, 79, false));

    ai::HealingCandidate const tankCandidate{ 1, 65, 100, 0, true, false, false, false };
    ai::HealingCandidate const visibleMember{ 2, 85, 100, 0, false, false, false, true };
    std::vector<ai::HealingCandidate> triage = { visibleMember, tankCandidate };
    ai::FilterHealingLineOfSight(triage, false, true, true);
    CHECK(triage.size() == 1 && triage[0].guid == visibleMember.guid);
    CHECK(ai::HealSightUrgentPatient(true, 88, tankCandidate.health, true, visibleMember.health));
    CHECK(step(true, 88, tankCandidate.health, true) == std::make_pair(true, ai::HealSightStep::Walk));
    CHECK(!ai::HealSightUrgentPatient(true, 88, 79, true, 15)); // the visible tank already has the heal pick
    CHECK(!ai::HealSightUrgentPatient(true, 88, 65, true, 79)); // an ordinary pick below 80 % keeps its place
    CHECK(ai::HealSightUrgentPatient(true, 88, 65, true, 85, 79));
    CHECK(!ai::HealSightUrgentPatient(true, 88, 79, true, 85, 65));
}

// The route is capped: a friend a floor below can be 15 yd off and 120 yd by path.
static void TestCap()
{
    std::vector<ApproachPoint> const path = { P(0, 0), P(30, 0), P(30, 30) };
    auto const far = [](ApproachPoint const& p) { return p.y >= 15.0f; };   // 45 yd of walking
    CHECK(!SelectHealSightPoint(path, far, AllSteps).valid);
    for (float health : {79.0f, 81.0f})
    {
        CHECK(ai::HealSightUrgentPatient(true, 88, health, true) == (health < 80.0f));
        CHECK(SelectHealSightPoint(path, far, AllSteps, TortoiseBots::partyraise::kPlayerPartyDetourYd).valid);
    }
    auto const near = [](ApproachPoint const& p) { return p.y >= 5.0f; };   // 35 yd
    CHECK(SelectHealSightPoint(path, near, AllSteps).valid);
}

static void TestEnds()
{
    CHECK(ai::HealSightWalkEnds(true, true, false, 10.0f));    // the heal pick moved on
    CHECK(ai::HealSightWalkEnds(false, false, false, 10.0f));  // the friend needs nothing any more
    CHECK(ai::HealSightWalkEnds(false, true, true, 10.0f));    // in view early
    CHECK(!ai::HealSightWalkEnds(false, true, false, 10.0f));
    CHECK(!ai::HealSightWalkEnds(false, true, true, 1.0f));    // the last step
}

// A hidden tank below 40 % goes before visible members who are all above 60 %.
static void TestHiddenTank()
{
    auto const picks = [](std::uint32_t tankHp, std::uint32_t mateHp, bool first)
    {
        ai::HealingCandidate tank{ 1, tankHp, 100, 0, true, false, false, false };
        ai::HealingCandidate mate{ 2, mateHp, 100, 0, false, false, false, true };
        std::vector<ai::HealingCandidate> c = { tank, mate };
        ai::FilterHealingLineOfSight(c, false, true, first);
        return c.size();
    };
    CHECK(picks(30, 80, true) == 2);    // the tank stays a pick, and his band is the more urgent one
    CHECK(picks(39, 61, true) == 2);
    CHECK(picks(40, 80, true) == 1);
    CHECK(picks(30, 60, true) == 1);    // a visible member who is hurt too comes first
    CHECK(picks(30, 80, false) == 1);   // outside a run as before

    // A tank whose walk was refused does not keep the visible ones waiting.
    ai::HealingCandidate tank{ 1, 30, 100, 0, true, false, false, false };
    ai::HealingCandidate mate{ 2, 80, 100, 0, false, false, false, true };
    tank.walkRefused = true;
    std::vector<ai::HealingCandidate> c = { tank, mate };
    ai::FilterHealingLineOfSight(c, false, true, true);
    CHECK(c.size() == 1 && c[0].guid == 2);
    CHECK(ai::HealSightStillRefused(true, 9999, false));
    CHECK(!ai::HealSightStillRefused(true, 10000, false)); // 10 s are over
    CHECK(!ai::HealSightStillRefused(true, 100, true));    // seen again
    CHECK(!ai::HealSightStillRefused(false, 100, false));

    // A hurt pet in view does not push the hidden tank out.
    tank.walkRefused = false;
    ai::HealingCandidate pet{ 3, 50, 100, 0, false, true, false, true };
    c = { tank, pet };
    ai::FilterHealingLineOfSight(c, false, true, true);
    CHECK(c.size() == 2);
}

static void TestPoint()
{
    // Around a corner: east 4 yd, then north. The friend is seen only past y = 2. He stands 7.2 yd away: the old rule
    // walked to 90 % of that and never got there.
    std::vector<ApproachPoint> const path = { P(0, 0), P(4, 0), P(4, 6) };
    auto const sees = [](ApproachPoint const& p) { return p.y >= 2.0f; };
    RangedApproachChoice c = SelectHealSightPoint(path, sees, AllSteps);
    CHECK(c.valid);
    CHECK(std::fabs(c.point.x - 4.0f) < 0.01f);
    CHECK(c.point.y >= 2.0f + ai::kHealSightPastYd - 0.01f); // a step past the corner's edge
    CHECK(c.point.y <= 2.0f + ai::kHealSightPastYd + ai::kHealSightSampleYd);

    // Never farther than the friend (the path's end).
    c = SelectHealSightPoint(path, [](ApproachPoint const& p) { return p.y >= 5.9f; }, AllSteps);
    CHECK(c.valid && c.point.y <= 6.01f);

    // Sight lost again behind a pillar: the walk ends at the last spot that saw him.
    c = SelectHealSightPoint(path, [](ApproachPoint const& p) { return p.y >= 2.0f && p.y <= 2.7f; }, AllSteps);
    CHECK(c.valid && c.point.y >= 2.0f && c.point.y <= 2.7f);

    // A door, a drop or a cloud before sight: no walk; after sight: the walk ends before it.
    auto const blockedAt = [](float y)
    {
        return [y](ApproachPoint const&, ApproachPoint const& to) { return to.y < y; };
    };
    CHECK(!SelectHealSightPoint(path, sees, blockedAt(1.5f)).valid);
    c = SelectHealSightPoint(path, sees, blockedAt(2.7f));
    CHECK(c.valid && c.point.y >= 2.0f && c.point.y < 2.7f);

    // No sight anywhere on the path, or no path.
    CHECK(!SelectHealSightPoint(path, [](ApproachPoint const&) { return false; }, AllSteps).valid);
    CHECK(!SelectHealSightPoint(std::vector<ApproachPoint>{ P(0, 0) }, sees, AllSteps).valid);
}

// The healer's walk to (p): the path's prefix up to it, against one sleeper with the leash's own measure.
static auto ClearOf(ai::StandPullIdlePack const& pack, int& asked)
{
    return [pack, &asked](ApproachPoint const& p)
    {
        ++asked;
        ai::StandPullWalkPoint const way[] = { { 0.0f, 0.0f, 0.0f }, { p.x < 24.0f ? p.x : 24.0f, 0.0f, 0.0f }, { p.x, p.y, p.z } };
        return !ai::StandPullSupportWalkPassesIdlePack(way, 3, pack);
    };
}

// Healer at (0, 0), the hurt tank at (24, 10), first sight at x = 14, a sleeper at (15, 6). No stand leash.
static void TestSleeper()
{
    std::vector<ApproachPoint> const path = { P(0, 0), P(24, 0), P(24, 10) };
    auto const sees = [](ApproachPoint const& p) { return p.x >= 14.0f; };
    int asked = 0;
    // Every spot that sees him is past the sleeper: no walk, he holds (and the heal pick goes to somebody he sees).
    RangedApproachChoice c = SelectHealSightPoint(path, sees, AllSteps, ClearOf({ 15.0f, 6.0f, 8.0f }, asked));
    CHECK(!c.valid);
    CHECK(asked <= 3);                  // bounded
    CHECK(ai::HealSightStepFor(false, true, c.valid) == ai::HealSightStep::Hold);
    // Only the step past the first sight wakes it: he stops at the first sight.
    c = SelectHealSightPoint(path, sees, AllSteps, ClearOf({ 19.0f, 6.0f, 6.9f }, asked));
    CHECK(c.valid && c.point.x >= 14.0f && c.point.x < 15.0f);
    // The first two refused: a later spot is tried.
    c = SelectHealSightPoint(path, sees, AllSteps, [](ApproachPoint const& p) { return p.x >= 18.0f; });
    CHECK(c.valid && c.point.x >= 18.0f);
}

// A hurt friend unseen below a dais: no step off it while a pull is still on its way. Once the fight is on, or with no
// pull, the healer comes down off the ledge as before: one stuck on an island would give that friend no heal at all.
static void TestLedge()
{
    HealSightFacts f = Stuck();
    CHECK(!ai::HealSightNoLedgeStep(f));             // the fight is on, or no pull
    f.pullNotArrived = true;                         CHECK(ai::HealSightNoLedgeStep(f)); // a sight or stand pull
    f.friendNeeds = false; f.inRange = false;        CHECK(ai::HealSightNoLedgeStep(f));
    f = Stuck(); f.pullNotArrived = true; f.healer = false; CHECK(!ai::HealSightNoLedgeStep(f));
    f = Stuck(); f.pullNotArrived = true; f.inRun = false;  CHECK(!ai::HealSightNoLedgeStep(f));
    f = Stuck(); f.pullNotArrived = true; f.keyOn = false;  CHECK(!ai::HealSightNoLedgeStep(f));
}

static void TestDrop()
{
    CHECK(!ai::HealSightDrop(P(0, 0, 0), P(4, 0, 0)));
    CHECK(!ai::HealSightDrop(P(0, 0, 3), P(6, 0, 0)));   // a stair or a ramp
    CHECK(ai::HealSightDrop(P(0, 0, 5), P(1, 0, 0)));    // off a ledge
    CHECK(!ai::HealSightDrop(P(0, 0, 0), P(1, 0, 5)));   // up is no drop
}

static void TestLeash()
{
    CHECK(ai::HealSightKeepsOffLeash(Stuck(), false));
    CHECK(!ai::HealSightKeepsOffLeash(Stuck(), true));   // the walk back still sees him: it goes
    HealSightFacts f = Stuck(); f.inSight = true;        CHECK(ai::HealSightKeepsOffLeash(f, false)); // arrived: stays
    f = Stuck(); f.inRun = false;                        CHECK(!ai::HealSightKeepsOffLeash(f, false));
    f = Stuck(); f.pullNotArrived = true;                CHECK(!ai::HealSightKeepsOffLeash(f, false));
    f = Stuck(); f.healer = false;                       CHECK(!ai::HealSightKeepsOffLeash(f, false));
    f = Stuck(); f.friendNeeds = false;                  CHECK(!ai::HealSightKeepsOffLeash(f, false));
    f = Stuck(); f.keyOn = false;                        CHECK(!ai::HealSightKeepsOffLeash(f, false));

    // The live geometry: stand 3512,-3405; the walk into sight ends at 3520.3,-3409.9, 9.7 yd out.
    ai::StandPullLeash leash;
    leash.on = true;
    leash.x = 3512.0f; leash.y = -3405.0f; leash.z = 135.1f;
    leash.packArrived = true;
    ai::StandLeashMoveFacts m;
    m.bx = 3516.3f; m.by = -3407.5f; m.bz = 134.3f;
    m.dx = 3520.3f; m.dy = -3409.9f; m.dz = 134.4f;
    m.source = StandLeashSource::SupportWalk;
    CHECK(ai::StandLeashJudgeMove(leash, m).move != StandLeashMove::Allow);  // this was the walk back
    m.source = StandLeashSource::HealSight;
    CHECK(ai::StandLeashJudgeMove(leash, m).move == StandLeashMove::Allow);
    // Through an idle pack it stays refused.
    m.routeCrossesIdlePack = true;
    CHECK(ai::StandLeashJudgeMove(leash, m).move == StandLeashMove::Hold);
    m.routeCrossesIdlePack = false;
    // Before the pull arrived the edge holds as for every support walk.
    leash.packArrived = false;
    CHECK(ai::StandLeashJudgeMove(leash, m).move != StandLeashMove::Allow);
}

static void TestStops()
{
    CHECK(ai::HealSightWalkStops(true, 6.0f));                     // the friend came into sight early
    CHECK(!ai::HealSightWalkStops(true, ai::kHealSightPastYd));    // the last step past the edge is walked
    CHECK(!ai::HealSightWalkStops(false, 6.0f));
}

// --- the ranged damage dealer's walk into sight (Cannon Master Willey, find-willey-L-1224: the hunter stood 52 s without
// line of sight from second 58, "reach spell" useless because the target was in range).

static ai::RangedSightFacts Blind()
{
    ai::RangedSightFacts f;
    f.botLedRun = true;
    f.rangedDps = true;
    f.fighting = true;
    f.inRange = true;
    f.inSight = false;
    return f;
}

static void TestRangedWanted()
{
    CHECK(ai::RangedSightWanted(Blind()));
    ai::RangedSightFacts f = Blind();
    f.botLedRun = false; // only in a bot-led run
    CHECK(!ai::RangedSightWanted(f));
    f = Blind();
    f.rangedDps = false; // healers have their own walk, melee and tanks their reach
    CHECK(!ai::RangedSightWanted(f));
    f = Blind();
    f.fighting = false; // nobody walks to an enemy before the fight
    CHECK(!ai::RangedSightWanted(f));
    f = Blind();
    f.inRange = false; // out of range is the reach's case
    CHECK(!ai::RangedSightWanted(f));
    f = Blind();
    f.inSight = true;
    CHECK(!ai::RangedSightWanted(f));
    f = Blind();
    f.heldByPull = true; // never out of a sight pull's corner
    CHECK(!ai::RangedSightWanted(f));
}

static void TestRangedWait()
{
    ai::RangedSightClock c;
    std::uint32_t const at = 58000;
    CHECK(!ai::RangedSightDue(c, 10997, true, at));
    CHECK(!ai::RangedSightDue(c, 10997, true, at + 2000)); // "more than 2 s"
    CHECK(ai::RangedSightDue(c, 10997, true, at + 2001));
    CHECK(ai::RangedSightDue(c, 10997, true, at + 52000)); // and stays due: the 52 s of the note
    CHECK(!ai::RangedSightDue(c, 10997, false, at + 52100)); // seen once: the clock starts over
    CHECK(!ai::RangedSightDue(c, 10997, true, at + 52200));
    CHECK(!ai::RangedSightDue(c, 11054, true, at + 56000)); // another target has its own clock
}

static void TestRangedPoint()
{
    // The wall ends 20 yd along: walked. 30 yd along: past the 25 yd cap, no spot (the healer's cap stays 40).
    std::vector<ApproachPoint> const path = { P(0, 0), P(0, 40) };
    auto const all = [](ApproachPoint const&, ApproachPoint const&) { return true; };
    auto const at20 = [](ApproachPoint const& p) { return p.y >= 20.0f; };
    auto const at30 = [](ApproachPoint const& p) { return p.y >= 30.0f; };
    CHECK(ai::SelectHealSightPoint(path, at20, all, ai::kRangedSightMaxWalkYd).valid);
    CHECK(!ai::SelectHealSightPoint(path, at30, all, ai::kRangedSightMaxWalkYd).valid);
    CHECK(ai::SelectHealSightPoint(path, at30, all).valid);
    CHECK(ai::kRangedSightMaxWalkYd == 25.0f);
    CHECK(ai::kRangedSightPackMarginYd == 5.0f);
}

// The rule is per member: five with one healer, and forty with four tanks and ten healers.
static void TestGroups()
{
    int const sizes[][2] = { { 5, 1 }, { 40, 10 } };
    for (auto const& size : sizes)
    {
        int walkers = 0;
        for (int i = 0; i < size[0]; ++i)
        {
            HealSightFacts f = Stuck();
            f.healer = i < size[1];
            walkers += ai::HealSightWalkWanted(f) ? 1 : 0;
        }
        CHECK(walkers == size[1]);
    }
}

int main()
{
    TestWanted();
    TestStep();
    TestPlayerDungeonHealer();
    TestCap();
    TestEnds();
    TestHiddenTank();
    TestPoint();
    TestDrop();
    TestLeash();
    TestStops();
    TestSleeper();
    TestLedge();
    TestGroups();
    TestRangedWanted();
    TestRangedWait();
    TestRangedPoint();
    std::cout << "PASS test_heal_sight_walk\n";
    return 0;
}
