// The run Tick side of TortoiseBots.Run.FollowShutDoorWaitSec (point 5):
// - a waiting member is not counted as lost by the gather, straggle/too-far or strand clocks
// - no rescue teleport (far bring / fetch) fetches him during the wait
// - the status line says "N waits at the shut gate <entry>"
#include "../runtime/DungeonRunPolicy.h"
#include <cstdio>
#include <iostream>
#include <string>

using namespace TortoiseBots::DungeonRun;
using ai::DungeonPlan;
using ai::PlanStep;
using ai::PlanStepKind;

static int failures = 0;
static int cases = 0;
#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        ++failures; \
    } \
} while (0)

namespace
{
PlanStep MoveStep(float x)
{
    PlanStep s;
    s.kind = PlanStepKind::Move;
    s.x = x;
    ai::NormalizePlanStep(s);
    return s;
}

DungeonPlan Plan()
{
    DungeonPlan plan;
    plan.name = "gate";
    plan.steps = {MoveStep(10.0f)};
    return plan;
}

Facts Party(bool wait, float waitYd = 80.0f)
{
    Facts f;
    f.total = 5;
    f.alive = 5;
    f.carrier = "Tanky";
    f.leadAlive = true;
    f.leadX = 0.0f;
    f.leadY = 0.0f;
    f.leadZ = 0.0f;
    f.seen = true;
    f.holdUnitsRead = true;
    struct M { const char* name; float yd; };
    M const rows[] = {{"Tanky", 0.0f}, {"Heals", waitYd}, {"Mage", 4.0f},
        {"Rogue", 6.0f}, {"Hunter", 8.0f}};
    for (M const& row : rows)
    {
        MemberFact m;
        m.name = row.name;
        m.yd = row.yd;
        m.x = row.yd;
        if (wait && std::string(row.name) == "Heals")
        {
            m.doorWait = true;
            m.doorWaitDoor = 7;
        }
        f.members.push_back(m);
        if (!m.doorWait && row.yd > f.maxMemberYd)
            f.maxMemberYd = row.yd;
    }
    return f;
}

void TestGatherAndStatus()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan);
    Facts f = Party(true, 80.0f);
    ++cases;
    // Gather, straggle and direct-join lost checks leave the waiting member out.
    CHECK(PartyGathered(Party(true, 80.0f)));
    CHECK(!PartyGathered(Party(false, 80.0f)));
    f.directJoinRead = true;
    for (MemberFact& m : f.members)
        if (m.doorWait)
            m.withLead = false;
    CHECK(NotWithLead(f) == nullptr);
    // Straggle clock: a waiting member out of the gather gains no time, a non-waiting one does.
    r.phase = Phase::Gather;
    f.anyInCombat = false;
    UpdateStraggle(r, f, 1000);
    CHECK(r.straggle.find("Heals") == r.straggle.end());
    Facts control = Party(false, 80.0f);
    control.maxMemberYd = 80.0f;
    control.directJoinRead = false;
    UpdateStraggle(r, control, 1000);
    CHECK(r.straggle.find("Heals") != r.straggle.end());
    // Status line after Tick carries the waiting phrase; the run is not paused for the waiting member.
    r = Start(&plan);
    f = Party(true, 80.0f);
    Tick(r, f);
    CHECK(StatusLine(r).find("1 waits at the shut gate 7") != std::string::npos);
    CHECK(r.state == State::Running);
    std::string order;
    CHECK(!SummonStraggler(r, f, order));
    CHECK(order.empty());
}

void TestNoRescueTeleport()
{
    DungeonPlan plan = Plan();
    Run r = Start(&plan);
    Facts f = Party(true, 80.0f);
    f.teleportReturnYd = 40.0f;
    f.reviveRouteReturn = true;
    f.leadOffFloor = false;
    f.leadInCombat = false;
    f.leadFloorUnread = false;
    ++cases;
    const MemberFact* waiting = nullptr;
    for (MemberFact const& m : f.members)
        if (m.name == "Heals")
            waiting = &m;
    CHECK(waiting && waiting->doorWait);
    CHECK(!FetchFar(r, f, *waiting));
    r.farBringDue.insert("Heals");
    CHECK(!FarBringMemberPending(r, f, "Heals"));
    std::string order;
    CHECK(!FarBringTick(r, f, 1000, order));
    CHECK(order.empty());
    // Stranded clock/watcher: a waiting member in a fight near the lead is not the at-lead fight.
    Facts near = Party(true, 5.0f);
    for (MemberFact& m : near.members)
        if (m.doorWait)
            m.inCombat = true;
    CHECK(!PartyFightsAtLead(r, near));
    for (MemberFact& m : near.members)
        if (m.doorWait)
            m.doorWait = false;
    CHECK(PartyFightsAtLead(r, near));
}
}

int main()
{
    TestGatherAndStatus();
    TestNoRescueTeleport();
    std::printf("%s (%d cases)\n", failures ? "RESULT: FAIL" : "RESULT: PASS", cases);
    return failures ? 1 : 0;
}
