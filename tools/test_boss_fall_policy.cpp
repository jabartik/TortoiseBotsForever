// TortoiseBots.Run.BossDeadNeedsRecord through Tick: a boss that is only down for a moment is not dead.
//   g++ -std=c++17 -I. -Iruntime -Wall -Wextra tools/test_boss_fall_policy.cpp -o /tmp/test_boss_fall && /tmp/test_boss_fall
#include "../forever/src/host/run/TbRunMidBindPure.h"
#include "../runtime/DungeonRunPolicy.h"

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

using namespace TortoiseBots::DungeonRun;
using ai::DungeonPlan;
using ai::PlanStep;
using ai::PlanStepKind;

static constexpr std::uint32_t kBoss = 100;

static DungeonPlan Plan()
{
    PlanStep boss;
    boss.kind = PlanStepKind::Boss;
    boss.leg = 1;
    boss.entry = kBoss;
    boss.entries = {101, 102}; // the other two of a council
    boss.radius = 20.0f;
    ai::NormalizePlanStep(boss);
    PlanStep next;
    next.kind = PlanStepKind::Move;
    next.leg = 1;
    next.x = 80.0f;
    ai::NormalizePlanStep(next);
    DungeonPlan plan;
    plan.steps = {boss, next};
    return plan;
}

static void Key(bool on)
{
    RunTuning tuning;
    tuning.bossDeadNeedsRecord = on;
    SetTuning(tuning);
}

static Facts Party(std::uint32_t members = 5)
{
    Facts f;
    f.total = members;
    f.alive = members;
    f.carrier = "Tanky";
    f.seen = true;
    f.holdUnitsRead = true;
    return f;
}

static UnitFact Unit(std::uint64_t guid, std::uint32_t entry)
{
    UnitFact u;
    u.guid = guid;
    u.entry = entry;
    u.hostile = true;
    u.attackable = true;
    u.distLead = 5.0f;
    return u;
}

// The fight: the named ones stand and the party is in combat.
static Facts Fight(std::vector<std::uint32_t> const& standing, std::uint32_t members = 5)
{
    Facts f = Party(members);
    f.anyInCombat = true;
    f.leadInCombat = true;
    for (std::uint32_t entry : standing)
    {
        f.units.push_back(Unit(entry, entry));
        f.bossReadAlive = f.bossReadAlive || entry == kBoss;
    }
    return f;
}

// The boss lies dead at his spot, nothing of the row stands, the fight is over.
static Facts Down(std::uint32_t members = 5)
{
    Facts f = Party(members);
    f.bossDeadNearSpot = true;
    f.bossOwnDead = true;
    return f;
}

// Ticks `f` for `ms`; false as soon as the run leaves the boss row.
static bool Stays(Run& r, Facts const& f, std::uint32_t ms)
{
    for (std::uint32_t t = 0; t < ms; t += kTickMs)
    {
        Tick(r, f);
        if (r.step != 0 || r.state != State::Running)
            return false;
    }
    return true;
}

static std::size_t Rose(Run& r)
{
    std::size_t n = 0;
    for (auto const& note : r.runEvents)
        n += note.name == "boss-rose" ? 1u : 0u;
    r.runEvents.clear();
    return n;
}

static void TestFallsAndStandsUp(std::uint32_t members)
{
    Key(true);
    DungeonPlan const plan = Plan();
    Run r = Start(&plan, 0);
    std::size_t rose = 0;
    CHECK(Stays(r, Fight({kBoss}, members), 5000));
    CHECK(Stays(r, Down(members), 8000));
    CHECK(r.note.find("is down") != std::string::npos);
    CHECK(ReadingOfCurrentBoss(r, Down(members), 0) != BossReading::Dead);
    rose += Rose(r);
    CHECK(Stays(r, Fight({kBoss}, members), 3000));
    rose += Rose(r);
    CHECK(rose == 1);
    // He falls again: the 20 s start over, and the line is not said twice.
    CHECK(Stays(r, Down(members), 8000));
    CHECK(Stays(r, Fight({kBoss}, members), 3000));
    CHECK(Rose(r) == 0);
    CHECK(Stays(r, Down(members), 20000));
    CHECK(!Stays(r, Down(members), 2000));
    CHECK(r.step == 1);
}

static void TestCouncilOfThree()
{
    Key(true);
    DungeonPlan const plan = Plan();
    Run r = Start(&plan, 0);
    CHECK(Stays(r, Fight({kBoss, 101, 102}), 5000));
    Facts twoLeft = Fight({101, 102});
    twoLeft.bossDeadNearSpot = true;
    twoLeft.bossOwnDead = true;
    CHECK(Stays(r, twoLeft, 30000)); // one of the council is down, two stand
    CHECK(Stays(r, Down(), 8000));
    Facts oneUp = Fight({102});
    oneUp.bossDeadNearSpot = true;
    oneUp.bossOwnDead = true;
    CHECK(Stays(r, oneUp, 3000));    // a peer stands up again
    CHECK(Stays(r, Down(), 20000));  // the 20 s start over
    CHECK(!Stays(r, Down(), 2000));
    CHECK(r.step == 1);
}

static void TestRecordSaysDoneAtOnce()
{
    Key(true);
    DungeonPlan const plan = Plan();
    Run r = Start(&plan, 0);
    CHECK(Stays(r, Fight({kBoss}), 3000));
    Facts done = Down();
    done.bossEncounterKnown = true;
    done.bossEncounterDone = true;
    Tick(r, done);
    CHECK(r.step == 1);
}

// A record that does not say done: no body says it, the row pauses after kBossRecordWaitMs.
static void TestRecordDeniesTheBody()
{
    Key(true);
    DungeonPlan const plan = Plan();
    Run r = Start(&plan, 0);
    Facts fight = Fight({kBoss});
    fight.bossEncounterKnown = true;
    fight.bossWakeRead = true;
    for (std::uint32_t t = 0; t < 3000; t += kTickMs)
        Tick(r, fight);
    CHECK(r.bossAliveRow == 0);
    r.pulls = 1; // the row's own fight (BossBodyCounts)
    Facts down = Down();
    down.bossEncounterKnown = true;
    CHECK(Stays(r, down, 60000));
    CHECK(r.bossAliveRow == static_cast<std::size_t>(-1)); // a skip now is no skip of a living boss
    CHECK(r.note.find("record") != std::string::npos);
    CHECK(!Stays(r, down, 70000));
    CHECK(r.step == 0 && r.state == State::Paused);
}

// The instance search (a boss dead away from his spot) is no way round a record that does not say done.
static void TestSearchDoesNotTickADeniedBoss()
{
    Key(true);
    DungeonPlan const plan = Plan();
    Run r = Start(&plan, 0);
    r.pulls = 1;
    Facts gone = Party();
    gone.bossEncounterKnown = true;
    for (std::uint32_t t = 0; t < 700000 && !r.bossSearchWanted; t += kTickMs)
        Tick(r, gone);
    CHECK(r.bossSearchWanted);
    r.pulls = 1;
    Facts found = gone;
    found.bossSearchRead = true;
    found.bossSearchOwnDead = true;
    Tick(r, found);
    CHECK(r.step == 0 && r.state == State::Paused);
}

// A row ticked off earlier (a wipe return replays it): read alive, the tick is taken back.
static void TestTickTakenBack()
{
    Key(true);
    DungeonPlan const plan = Plan();
    Run r = Start(&plan, 0);
    r.bossStepsDown.insert(0);
    CHECK(Stays(r, Fight({kBoss}), 2000));
    CHECK(r.bossStepsDown.count(0) == 0);
    CHECK(Rose(r) == 1);
}

// Key off: the first tick that reads him dead ends the row, as before, and nothing new is written.
static void TestKeyOff()
{
    Key(false);
    DungeonPlan const plan = Plan();
    Run r = Start(&plan, 0);
    CHECK(Stays(r, Fight({kBoss}), 5000));
    CHECK(ReadingOfCurrentBoss(r, Down(), 0) == BossReading::Dead);
    Tick(r, Down());
    CHECK(r.step == 1);
    CHECK(r.note.find("is down") == std::string::npos);
    CHECK(Rose(r) == 0);
}

// A resume asks the record again: a body it denies is still not counted.
static void TestResumeStillAsksTheRecord()
{
    Key(true);
    DungeonPlan const plan = Plan();
    Run r = Start(&plan, 0);
    Facts fight = Fight({kBoss});
    fight.bossEncounterKnown = true;
    for (std::uint32_t t = 0; t < 3000; t += kTickMs)
        Tick(r, fight);
    r.pulls = 1;
    Facts down = Down();
    down.bossEncounterKnown = true;
    CHECK(!Stays(r, down, 130000));
    CHECK(r.step == 0 && r.state == State::Paused);
    CHECK(Resume(r));
    for (std::uint32_t t = 0; t < 60000; t += kTickMs)
        Tick(r, down);
    CHECK(r.step == 0);
}

// The read a start inside the dungeon takes (after a server restart there is no run, only the instance): with the key
// on the record decides where there is one; without a record, and with the key off, the body counts as before.
static void TestStartReadAsksTheRecord()
{
    namespace MB = TortoiseBots::run::midbind;
    using MB::BossRecord;
    using S = MB::StepState;
    for (bool dead : {false, true})
        for (BossRecord record : {BossRecord::None, BossRecord::Done, BossRecord::NotDone})
        {
            S const off = dead || record == BossRecord::Done ? S::Done : S::Live;
            CHECK(MB::BossStepState(dead, record, false) == off);
        }
    CHECK(MB::BossStepState(true, BossRecord::NotDone, true) == S::Live);
    CHECK(MB::BossStepState(false, BossRecord::NotDone, true) == S::Live);
    CHECK(MB::BossStepState(true, BossRecord::Done, true) == S::Done);
    CHECK(MB::BossStepState(false, BossRecord::Done, true) == S::Done);
    CHECK(MB::BossStepState(true, BossRecord::None, true) == S::Done);
    CHECK(MB::BossStepState(false, BossRecord::None, true) == S::Live);
    // A dead boss body the record denies, with a cleared pack behind it: the start is that boss row.
    for (bool on : {false, true})
    {
        std::vector<MB::StepObs> steps(3);
        steps[0].state = S::Done;
        steps[1].state = MB::BossStepState(true, BossRecord::NotDone, on);
        steps[2].state = S::Live;
        MB::StartPick const pick = MB::ChooseStart(steps, true, 0, 0, 0);
        CHECK(pick.use && pick.start == (on ? 1u : 2u));
    }
}

int main()
{
    TestResumeStillAsksTheRecord();
    TestStartReadAsksTheRecord();
    TestKeyOff();
    TestFallsAndStandsUp(5);
    TestFallsAndStandsUp(40);
    TestCouncilOfThree();
    TestRecordSaysDoneAtOnce();
    TestRecordDeniesTheBody();
    TestSearchDoesNotTickADeniedBoss();
    TestTickTakenBack();
    std::cout << "PASS: boss fall\n";
    return 0;
}
