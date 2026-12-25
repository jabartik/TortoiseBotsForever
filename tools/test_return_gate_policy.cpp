// Standalone check for TortoiseBots.Run.ReturnMindsGates (runtime/DungeonRunPolicy.h: GateOnWay, ReturnGateRetargets,
// ReturnGateLanded): a wipe return never leaves the party to walk through a gate a script keeps shut. The coordinates
// are the live Stratholme case: leg 4 of the undead side, the slaughter gate 175374, the return point south of it.
//   g++ -std=c++17 -Wall -Wextra tools/test_return_gate_policy.cpp -o /tmp/test_return_gate && /tmp/test_return_gate
#include "../runtime/DungeonRunPolicy.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>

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

constexpr std::uint32_t kGate = 175374, kGateTwo = 900002;
constexpr float kGateX = 4039.97f, kGateY = -3504.30f, kGateTwoY = -3488.0f;

// Rows of the plan, by index.
enum : std::size_t { kRow8, kRow9, kReturn, kRow11, kRow12, kPast, kRow14, kRow15, kWait, kRows };

static PlanStep At(PlanStepKind kind, float x, float y, float z)
{
    PlanStep s;
    s.kind = kind;
    s.leg = 4;
    s.x = x;
    s.y = y;
    s.z = z;
    if (kind == PlanStepKind::WaitClear)
        s.radius = 10.0f;
    ai::NormalizePlanStep(s);
    return s;
}

static DungeonPlan LivePlan()
{
    DungeonPlan plan;
    plan.steps = {
        At(PlanStepKind::Move, 3983.133f, -3577.067f, 127.174f), At(PlanStepKind::Move, 3983.925f, -3575.091f, 128.669f),
        At(PlanStepKind::Move, 3989.333f, -3570.4f, 128.474f), At(PlanStepKind::Move, 4027.361f, -3511.015f, 122.808f),
        At(PlanStepKind::Move, 4033.172f, -3506.852f, 122.032f), At(PlanStepKind::Move, 4032.905f, -3499.385f, 122.89f),
        At(PlanStepKind::Move, 4030.771f, -3470.052f, 122.336f), At(PlanStepKind::Move, 4009.16f, -3434.68f, 120.951f),
        At(PlanStepKind::WaitClear, 3995.31f, -3425.23f, 120.99f)};
    CHECK(plan.steps.size() == kRows);
    return plan;
}

// The doors as the glue's reader sees them: a plane across the way at the gate's y, 10 yd to each side of its origin.
struct Doors
{
    bool shut = true;
    bool second = false;
    std::vector<std::uint32_t> Crossed(float ax, float ay, float bx, float by) const
    {
        std::vector<std::uint32_t> out;
        auto const hit = [&](float gateY)
        {
            if ((ay - gateY) * (by - gateY) >= 0.0f)
                return false;
            float const x = ax + (bx - ax) * (gateY - ay) / (by - ay);
            return std::fabs(x - kGateX) <= 10.0f;
        };
        if (shut && hit(kGateY))
            out.push_back(kGate);
        if (second && hit(kGateTwoY))
            out.push_back(kGateTwo);
        return out;
    }
};

static Facts Party()
{
    Facts f;
    f.total = 5;
    f.alive = 5;
    f.carrier = "Tanky";
    f.seen = true;
    f.holdUnitsRead = true;
    return f;
}

struct Result
{
    std::vector<std::string> orders;
    std::vector<std::string> events; // the return-gate events
    std::string sentTo;              // the lead bot's own teleport order
};

struct Case
{
    bool key = true;
    bool reader = true;                 // the glue gave the door reader
    // Rows a live hostile holds on their own read until the return has stepped back behind the gate (live: the Black
    // Guard Sentries that killed the party), and rows still held after that.
    std::set<std::size_t> heldFirst = {kRow11, kRow12, kPast, kRow14, kRow15};
    std::set<std::size_t> heldLater;
    bool openBeforeReturn = false;      // the gate opens before the return is chosen
    bool openAfterSend = false;         // the gate opens after the teleports went out
    bool gatherOnPoint = false;         // the revived party already stands on the return's point
    std::size_t present = kWait;        // the step the party wiped on
};

// A full wipe at the wait row after the fights (as the live near-wipe), the revive, the gather at the entrance, the return's teleports and its landing.
static Result Play(Run& r, const DungeonPlan& plan, std::shared_ptr<Doors> doors, const Case& c)
{
    RunTuning tuning;
    tuning.stockPotions = false;
    tuning.packMopUp = false;
    tuning.restSettleMs = 0;
    tuning.returnMindsGates = c.key;
    SetTuning(tuning);

    r = Start(&plan, c.present);
    r.startStep = 0;
    r.routeKnown = true;
    r.checkpoint = kReturn; // the newest point the live return chose

    Result out;
    auto const tick = [&](const Facts& f)
    {
        std::string const order = Tick(r, f);
        if (!order.empty())
            out.orders.push_back(order);
        for (Run::EventNote const& e : TakeRunEvents(r))
            if (e.name == "return-gate")
                out.events.push_back(e.why);
        return order;
    };

    Facts dead = Party();
    dead.leadX = plan.steps[c.present].x;
    dead.leadY = plan.steps[c.present].y;
    dead.leadZ = plan.steps[c.present].z;
    dead.dead = 5;
    dead.alive = 0;
    dead.leadAlive = false;
    for (int i = 0; i < 32; ++i)
        tick(dead);

    const PlanStep& back = plan.steps[kReturn];
    Facts f = Party();
    f.leadX = c.gatherOnPoint ? back.x : 3700.0f;
    f.leadY = c.gatherOnPoint ? back.y : -3400.0f;
    f.leadZ = c.gatherOnPoint ? back.z : 130.0f;
    f.maxMemberYd = 5;
    for (const char* name : {"Ann", "Bo", "Cy", "Di"})
    {
        MemberFact m;
        m.name = name;
        m.yd = 5.0f;
        f.members.push_back(m);
    }
    f.pointLiquid = [](float, float, float) { return false; };
    f.pointFloorZ = [](float, float, float z) { return z; };
    if (c.reader)
        f.shutDoorsOnPiece = [doors](float ax, float ay, float, float bx, float by, float)
        { return doors->Crossed(ax, ay, bx, by); };
    if (c.openBeforeReturn)
        doors->shut = false;

    // The glue's read of the point the run asked for: clear, or held by one hostile standing on it.
    bool back3 = false; // the return has asked for its own point behind the gate
    auto const read = [&]()
    {
        if (!r.rescueScanWanted)
            return;
        f.rescueRead = true;
        f.rescueReadX = r.rescueScanX;
        f.rescueReadY = r.rescueScanY;
        f.rescueReadZ = r.rescueScanZ;
        f.rescueReach.clear();
        if (std::fabs(plan.steps[kReturn].y - r.rescueScanY) < 0.5f)
            back3 = true;
        for (std::size_t const row : back3 ? c.heldLater : c.heldFirst)
        {
            const PlanStep& p = plan.steps[row];
            if (std::fabs(p.x - r.rescueScanX) < 0.5f && std::fabs(p.y - r.rescueScanY) < 0.5f)
            {
                StandPackReach unit;
                unit.guid = 77;
                unit.entry = 10394;
                unit.x = p.x;
                unit.y = p.y;
                unit.z = p.z;
                unit.reachYd = 1.0f;
                f.rescueReach.push_back(unit);
            }
        }
    };
    std::size_t sent = 0;
    for (int i = 0; i < 60 && r.state == State::Running && sent < 5; ++i)
    {
        read();
        std::string const order = tick(f);
        if (order.compare(0, 7, "rescue ") == 0)
        {
            ++sent;
            if (order.compare(0, 12, "rescue from ") == 0)
                out.sentTo = order;
        }
    }
    if (c.openAfterSend)
        doors->shut = false;
    if (r.plan && r.strandOn)
    {
        const PlanStep& to = plan.steps[r.strandIdx];
        f.leadX = to.x;
        f.leadY = to.y;
        f.leadZ = to.z;
        for (int i = 0; i < 10 && r.strandOn; ++i)
            tick(f);
    }
    return out;
}

static bool SentTo(const Result& res, const DungeonPlan& plan, std::size_t row)
{
    std::string const to = " to " + Num(OrderedCoord(plan.steps[row].x)) + " " + Num(OrderedCoord(plan.steps[row].y)) + " ";
    return res.sentTo.find(to) != std::string::npos;
}

static std::string const kPause = "gate 175374 is shut between the return point and step 9";

// The live case's shape: the points past the gate are held, the return steps back behind the shut gate; the holders
// have moved on by then. The way from that point crosses the gate, so the first clear move row past it is taken.
static void TestReturnGoesPastTheShutGate()
{
    DungeonPlan const plan = LivePlan();
    Run r;
    Result const res = Play(r, plan, std::make_shared<Doors>(), Case{});
    CHECK(SentTo(res, plan, kPast));
    CHECK(r.step == kPast && r.state == State::Running);
    CHECK(res.events.size() == 1);
    CHECK(res.events[0] == "gate 175374: return point step 3 (3989.3 -3570.4 128.5) -> step 6 (4032.9 -3499.4 122.9)");

    // The first way past is held: the next one, never back and forth.
    Case one;
    one.heldLater = {kPast};
    Run s;
    Result const next = Play(s, plan, std::make_shared<Doors>(), one);
    CHECK(SentTo(next, plan, kRow14) && s.step == kRow14 && s.state == State::Running && next.events.size() == 1);
}

// The live case itself: everything past the gate stays held. The return goes as before and the run pauses.
static void TestNoPointPastTheGatePauses()
{
    DungeonPlan const plan = LivePlan();
    Case held;
    held.heldLater = {kPast, kRow14, kRow15};
    Run r;
    Result const res = Play(r, plan, std::make_shared<Doors>(), held);
    CHECK(SentTo(res, plan, kReturn) && r.step == kReturn);
    CHECK(r.state == State::Paused && r.note == kPause);
    CHECK(res.events.size() == 1 && res.events[0].find("no point past the gate") != std::string::npos);

    // No move row past the gate at all, the party revived away from the point or already on it.
    DungeonPlan bare = LivePlan();
    for (std::size_t i = kRow11; i <= kRow15; ++i)
    {
        bare.steps[i] = At(PlanStepKind::WaitClear, bare.steps[i].x, bare.steps[i].y, bare.steps[i].z);
    }
    for (bool const onPoint : {false, true})
    {
        Case c;
        c.heldFirst.clear();
        c.gatherOnPoint = onPoint;
        Run t;
        Result const none = Play(t, bare, std::make_shared<Doors>(), c);
        CHECK(SentTo(none, bare, kReturn) && t.step == kReturn && t.state == State::Paused && t.note == kPause);
    }
}

// Key 0 gives the order log of a run with no door reader at all, and returns to its own point.
static void TestKeyOffIsTheBase()
{
    DungeonPlan const plan = LivePlan();
    Case off;
    off.key = false;
    Case none;
    none.reader = false;
    Run a, b;
    Result const x = Play(a, plan, std::make_shared<Doors>(), off);
    Result const y = Play(b, plan, std::make_shared<Doors>(), none);
    CHECK(x.orders == y.orders && x.events.empty() && y.events.empty());
    CHECK(SentTo(x, plan, kReturn) && a.step == kReturn && a.state == State::Running && b.state == a.state &&
        a.note == b.note);
}

static void TestASecondGateMovesThePointFurther()
{
    DungeonPlan const plan = LivePlan();
    auto doors = std::make_shared<Doors>();
    doors->second = true;
    Run r;
    Result const res = Play(r, plan, doors, Case{});
    CHECK(SentTo(res, plan, kRow14) && r.step == kRow14 && r.state == State::Running && res.events.size() == 1);
}

// The gate is read at the return, not at the wipe; one that opens after the send pauses nothing.
static void TestAGateThatOpensMeanwhile()
{
    DungeonPlan const plan = LivePlan();
    Case before;
    before.openBeforeReturn = true;
    Run a;
    Result const x = Play(a, plan, std::make_shared<Doors>(), before);
    CHECK(SentTo(x, plan, kReturn) && a.step == kReturn && a.state == State::Running && x.events.empty());

    Case after;
    after.openAfterSend = true;
    after.heldLater = {kPast, kRow14, kRow15}; // no way past: the return's own point is sent
    Run b;
    Result const y = Play(b, plan, std::make_shared<Doors>(), after);
    CHECK(SentTo(y, plan, kReturn) && b.step == kReturn && b.state == State::Running && y.events.size() == 1);
}

// A gate the plan opens itself (an open row before the present step, or a leg's door need) is no obstacle.
static void TestAPlanOpenedGateIsNoObstacle()
{
    DungeonPlan row = LivePlan();
    row.steps[kRow8] = At(PlanStepKind::Move, row.steps[kRow8].x, row.steps[kRow8].y, row.steps[kRow8].z);
    row.steps[kRow8].kind = PlanStepKind::Open;
    row.steps[kRow8].entry = kGate;
    Run a;
    Result const x = Play(a, row, std::make_shared<Doors>(), Case{});
    CHECK(SentTo(x, row, kReturn) && a.step == kReturn && x.events.empty());

    DungeonPlan need = LivePlan();
    ai::PlanLegNeed door;
    door.leg = 4;
    door.mode = ai::LegNeedMode::Door;
    door.object = kGate;
    need.needs = {door};
    CHECK((PlanOpenedGates(Start(&need, kWait)).count(kGate) == 1));
}

// The present step is not reached yet: a move row just past the gate is no way round, or the party would be put
// through a gate it never passed. The return goes as before and the run pauses.
static void TestThePresentStepIsNeverAWayRound()
{
    DungeonPlan const plan = LivePlan();
    Case c;
    c.present = kPast;
    c.heldFirst = {kRow11, kRow12, kPast};
    Run r;
    Result const res = Play(r, plan, std::make_shared<Doors>(), c);
    CHECK(SentTo(res, plan, kReturn) && r.step == kReturn);
    CHECK(r.state == State::Paused && r.note == "gate 175374 is shut between the return point and step 6");
}

// The door the present step is about to open (its object, or the door it names) is the plan's own, no script gate:
// the open row stands on the door, so the way to it ends inside it.
static void TestTheDoorThePresentStepOpensIsNoObstacle()
{
    DungeonPlan plan = LivePlan();
    plan.steps[kPast] = At(PlanStepKind::Open, kGateX - 4.0f, kGateY + 0.3f, 122.0f);
    plan.steps[kPast].entry = kGate;
    Case c;
    c.present = kPast;
    c.heldFirst.clear();
    Run r;
    Result const res = Play(r, plan, std::make_shared<Doors>(), c);
    CHECK(SentTo(res, plan, kRow12) && r.step == kRow12 && r.state == State::Running && res.events.empty());

    DungeonPlan named = LivePlan();
    named.steps[kPast].door = kGate;
    CHECK(PlanOpenedGates(Start(&named, kPast)).count(kGate) == 1);
    CHECK(PlanOpenedGates(Start(&named, kRow12)).count(kGate) == 0); // a later row's door is not open yet
}

// The bound: a gate farther than kReturnGateWayYd (100 yd) along the rows is not judged.
static void TestOnlyTheFirstHundredYardsAreTested()
{
    DungeonPlan const plan = LivePlan();
    auto doors = std::make_shared<Doors>();
    doors->shut = false;
    doors->second = true; // about 97 yd from the return's point along the rows, about 107 yd from two rows earlier
    RunTuning tuning;
    tuning.returnMindsGates = true;
    SetTuning(tuning);
    Run const r = Start(&plan, kWait);
    Facts f = Party();
    f.shutDoorsOnPiece = [doors](float ax, float ay, float, float bx, float by, float)
    { return doors->Crossed(ax, ay, bx, by); };
    CHECK(GateOnWay(r, f, kReturn).entry == kGateTwo && GateOnWay(r, f, kReturn).row == kRow14);
    CHECK(GateOnWay(r, f, kRow8).entry == 0);
}

int main()
{
    TestReturnGoesPastTheShutGate();
    TestNoPointPastTheGatePauses();
    TestKeyOffIsTheBase();
    TestASecondGateMovesThePointFurther();
    TestAGateThatOpensMeanwhile();
    TestAPlanOpenedGateIsNoObstacle();
    TestOnlyTheFirstHundredYardsAreTested();
    TestThePresentStepIsNeverAWayRound();
    TestTheDoorThePresentStepOpensIsNoObstacle();
    std::cout << "return gate policy: all tests passed\n";
    return 0;
}
