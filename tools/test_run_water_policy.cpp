// Standalone checks for two underwater cases of the dungeon run, both through DungeonRun::Tick:
//   1. the dead-lead raise (#1265) is never aimed beside a member below the surface: the next dry one is taken, and with
//      everybody waiting in the pool the last point; only dry ground counts, so a member wading is passed over too;
//   2. a pull row whose target stands deep under water: it is pulled from above, the fight it cannot join is let go and
//      the row is skipped as not cleared, so the run goes on; a unit near the surface stays a fight;
//   3. who counts as swimming (MemberInWater): the waits for swimmers and the order to fetch a member use it.
//
// With everybody who waits in the water, the dead are raised at the latest dry clear point; with none, the old wait.
//
//   g++ -std=c++17 -I. -Iruntime tools/test_run_water_policy.cpp -o /tmp/t && /tmp/t
#include "../runtime/DungeonRunPolicy.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace TortoiseBots::DungeonRun;
using ai::DungeonPlan;
using ai::PlanStep;
using ai::PlanStepKind;

static PlanStep At(PlanStepKind kind, float x, float y = 0.0f, std::vector<std::uint32_t> entries = {})
{
    PlanStep s;
    s.kind = kind;
    s.x = x;
    s.y = y;
    s.entries = entries;
    ai::NormalizePlanStep(s);
    return s;
}

static MemberFact Mem(const std::string& name, float x, float y, float z)
{
    MemberFact m;
    m.name = name;
    m.x = x;
    m.y = y;
    m.z = z;
    m.yd = x;
    return m;
}

// ---- 1. the raise spot ----

// A pool around Ann (x 80..84, y below 10): its surface at z 0 and its floor at `floor`. Everywhere else dry.
static void Pool(Facts& f, float floor, float northEdge)
{
    auto inPool = [northEdge](float x, float y) { return x > 75.0f && x < 90.0f && y < northEdge; };
    f.pointLiquidSurfaceZ = [inPool](float x, float y, float) {
        return inPool(x, y) ? 0.0f : std::numeric_limits<float>::quiet_NaN();
    };
    f.pointLiquid = [inPool](float x, float y, float z) { return inPool(x, y) && z < 0.0f; };
    f.pointFloorZ = [inPool, floor](float x, float y, float z) { return inPool(x, y) ? floor : z; };
}

// The lead bot dead 82 yd from the living, Ann and Bo waiting for their bring. Ticks until a raise is named.
static Run Raise(float annZ, bool annFlag, float floor, float northEdge = 10.0f, float wetFromX = 1000.0f)
{
    DungeonPlan plan;
    plan.steps = {At(PlanStepKind::Move, 10), At(PlanStepKind::Move, 50), At(PlanStepKind::Move, 60),
        At(PlanStepKind::Pull, 300, 0, {4442})};
    Run r = Start(&plan, 3);
    for (char const* name : {"Ann", "Bo"})
    {
        r.reviveBring[name] = Run::ReviveBring();
        r.waitFor.insert(name);
    }
    Facts f;
    f.total = 5;
    f.alive = 3;
    f.dead = 2;
    f.deadNames = {"Tank", "Cy"};
    f.carrier = "Tank";
    f.seen = true;
    f.holdUnitsRead = true;
    f.reviveRouteReturn = true;
    f.leadAlive = false;
    MemberFact ann = Mem("Ann", 82.0f, 0.0f, annZ);
    ann.inWater = annFlag;
    // Bo stands 30 yd north of her, out of the pool unless it reaches that far (then in the water as she is).
    MemberFact bo = Mem("Bo", 84.0f, 30.0f, northEdge > 30.0f ? annZ : 0.0f);
    bo.inWater = northEdge > 30.0f && annFlag;
    f.members = {ann, bo, Mem("Di", 85.0f, 0.0f, annZ)};
    Pool(f, floor, northEdge);
    // The plan's points from x `wetFromX` to 70 stand in liquid.
    auto const pool = f.pointLiquid;
    f.pointLiquid = [pool, wetFromX](float x, float y, float z) { return (x >= wetFromX && x <= 70.0f) || pool(x, y, z); };
    for (std::uint32_t ms = 0; ms < 60000 && r.ghostRescues.empty(); ms += kTickMs)
    {
        f.raiseLandings.clear(); // the glue reads every spot the run asked for: all clear
        for (RaiseSpot const& s : r.raiseSpots)
            f.raiseLandings.push_back({s.anchor, s.x, s.y, s.z, std::string()});
        Tick(r, f);
    }
    return r;
}

static RaiseSpot Spot(const Run& r)
{
    CHECK((r.ghostRescues == std::vector<std::string>{"Tank", "Cy"}));
    return r.ghostRescueAt;
}

static void TestRaiseNeverBesideAMemberBelowTheSurface()
{
    // Deep water, her own flag unread: her z under the surface counts.
    RaiseSpot s = Spot(Raise(-1.5f, false, -20.0f));
    CHECK(s.anchor == "Bo" && !s.atPoint);
    // Deep water, deeper than the swim band: her own flag counts.
    s = Spot(Raise(-6.0f, true, -20.0f));
    CHECK(s.anchor == "Bo" && !s.atPoint);
    // Wading (the floor a yard under the surface) is no swimming, but her flag says she is not on dry ground.
    s = Spot(Raise(-1.0f, true, -1.0f));
    CHECK(s.anchor == "Bo" && !s.atPoint);
    // The control: on the bank just above the same pool she is the spot.
    s = Spot(Raise(0.5f, false, -20.0f));
    CHECK(s.anchor == "Ann" && !s.atPoint);
}

// Both waiting members in the water, swimming or wading: the raise goes to the latest dry clear point. A wet point is
// passed over; with every point wet nothing is raised and the pause can name why.
static void TestRaiseAtThePointWhenEverybodySwims()
{
    RaiseSpot s = Spot(Raise(-1.5f, true, -20.0f, 100.0f));
    CHECK(s.atPoint && s.x == 60.0f);
    s = Spot(Raise(-1.0f, true, -1.0f, 100.0f));
    CHECK(s.atPoint && s.x == 60.0f);
    s = Spot(Raise(-1.5f, true, -20.0f, 100.0f, 55.0f));
    CHECK(s.atPoint && s.x == 50.0f);
    Run const none = Raise(-1.5f, true, -20.0f, 100.0f, 5.0f);
    CHECK(none.ghostRescues.empty() && none.raiseSpots.empty());
    CHECK(none.raiseWhy == "no raise, there is no clear landing");
    CHECK(none.state == State::Running);
}

// ---- 2. the pull target ----

struct PullOutcome
{
    int pulls = 0;
    std::size_t step = 0;
    std::string note;
    State state = State::Running;
};

// A pull row for 4827, the one unit of it at `unitZ` under a surface at -31.8, the party above the water. Once pulled,
// the unit is engaged and hurts nobody.
static PullOutcome Pull(float unitZ)
{
    DungeonPlan plan;
    plan.steps = {At(PlanStepKind::Pull, 5, 5, {4827}), At(PlanStepKind::Move, 80)};
    Facts f;
    f.total = 5;
    f.alive = 5;
    f.seen = true;
    f.holdUnitsRead = true;
    f.carrier = "Tank";
    f.leadZ = -30.4f;
    f.pointLiquid = [](float, float, float z) { return z < -31.8f; };
    f.pointLiquidSurfaceZ = [](float, float, float z) {
        return z < -31.8f ? -31.8f : std::numeric_limits<float>::quiet_NaN();
    };
    UnitFact u;
    u.guid = 7;
    u.entry = 4827;
    u.distLead = 8.0f;
    u.x = 5.0f;
    u.y = 5.0f;
    u.z = unitZ;
    u.attackable = true;
    f.units = {u};
    Run r = Start(&plan);
    PullOutcome out;
    CHECK(Tick(r, f) == "pullback 7"); // a row's own target is pulled, deep or not
    out.pulls = 1;
    Facts fight = f;
    fight.anyInCombat = fight.leadInCombat = fight.engagedRead = true;
    u.engaged = true;
    fight.engagedUnits = {u};
    for (std::uint32_t ms = 0; ms < 40000 && r.state == State::Running && r.step == 0; ms += kTickMs)
        Tick(r, fight);
    for (std::uint32_t ms = 0; ms < 10000 && r.state == State::Running && r.step == 0; ms += kTickMs)
        Tick(r, f);
    out.step = r.step;
    out.note = r.note;
    out.state = r.state;
    return out;
}

static void TestPullTargetUnderWater()
{
    PullOutcome const deep = Pull(-37.0f); // 5.2 yd under the surface, 6.6 under the lead bot
    CHECK(deep.state == State::Running);
    CHECK(deep.step == 1);
    CHECK(deep.note.find("pack skipped, not cleared: 4827 left alive") != std::string::npos);
    PullOutcome const shallow = Pull(-33.0f); // 1.2 yd under: a fight like any other
    CHECK(shallow.step == 0);
}

// ---- 3. who counts as swimming ----

// A surface at z 0 over a floor `floor`, or a dry spot under that height (a room below a pool: no liquid at the member).
static bool Swims(float memberZ, bool ownFlag, float floor, bool liquidAtSpot = true)
{
    Facts f;
    f.pointLiquidSurfaceZ = [](float, float, float) { return 0.0f; };
    f.pointFloorZ = [floor](float, float, float) { return floor; };
    f.pointLiquid = [liquidAtSpot](float, float, float z) { return liquidAtSpot && z < 0.0f; };
    MemberFact m = Mem("Ann", 0.0f, 0.0f, memberZ);
    m.inWater = ownFlag;
    return MemberInWater(f, m);
}

static void TestWhoCountsAsSwimming()
{
    CHECK(Swims(-1.5f, false, -20.0f));              // below the surface, within the swim band
    CHECK(!Swims(-6.0f, false, -20.0f));             // deeper than the band: only her own flag says so
    CHECK(Swims(-6.0f, true, -20.0f));
    CHECK(!Swims(0.5f, false, -20.0f));              // above the surface
    CHECK(!Swims(-1.5f, false, -20.0f, false));      // no liquid at her spot: dry, whatever the surface above says
    CHECK(!Swims(-1.0f, true, -1.0f));               // wading: the floor is 1 yd below the surface, whatever her flag says
}

int main()
{
    TestRaiseNeverBesideAMemberBelowTheSurface();
    TestPullTargetUnderWater();
    TestRaiseAtThePointWhenEverybodySwims();
    TestWhoCountsAsSwimming();
    std::cout << "run water: PASS\n";
    return 0;
}
