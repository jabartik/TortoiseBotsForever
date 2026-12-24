// A healer whose hurt friend is in spell range but out of sight walks until he sees him, and the stand pull's leash
// does not take him back (Stratholme living step 32, 12-24: 43 s without a heal, the tank died).
#include "../ai/playerbot/policy/heal/HealSightWalkPolicy.h"
#include "../ai/playerbot/policy/combat/StandPullLeashPolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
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
    f.healer = true;
    f.friendNeeds = true;
    f.inRange = true;
    f.inSight = false;
    f.pullNotArrived = false;
    return f;
}

static void TestWanted()
{
    CHECK(ai::HealSightWalkWanted(Stuck()));
    HealSightFacts f = Stuck(); f.keyOn = false;        CHECK(!ai::HealSightWalkWanted(f));
    f = Stuck(); f.healer = false;                       CHECK(!ai::HealSightWalkWanted(f)); // damage dealers as before
    f = Stuck(); f.friendNeeds = false;                  CHECK(!ai::HealSightWalkWanted(f));
    f = Stuck(); f.inRange = false;                      CHECK(!ai::HealSightWalkWanted(f));
    f = Stuck(); f.inSight = true;                       CHECK(!ai::HealSightWalkWanted(f)); // he stops and heals
    f = Stuck(); f.pullNotArrived = true;                CHECK(!ai::HealSightWalkWanted(f)); // the run holds him
}

static bool AllSteps(ApproachPoint const&, ApproachPoint const&) { return true; }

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
    TestPoint();
    TestDrop();
    TestLeash();
    TestStops();
    TestGroups();
    std::cout << "PASS test_heal_sight_walk\n";
    return 0;
}
