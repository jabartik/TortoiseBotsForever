// Standalone check for TortoiseBots.Run.FightBackPassIdle (runtime/DungeonRunPolicy.h, StandFightBackMoveClearGate): an enemy
// that only stands by the firing stand stops holding the fight-back return after 10 s without a fight; a fight, a listed
// unit, a boss and a moving unit hold it as before. Everything goes through Tick.
//   g++ -std=c++17 -I. -Iruntime tools/test_fight_back_idle_policy.cpp -o /tmp/test_fight_back_idle_policy && /tmp/test_fight_back_idle_policy
#include "../runtime/DungeonRunPolicy.h"

#include <cstdlib>
#include <iostream>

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

// The fight point, and the firing stand 4 yd from it; the pull row's own entry and a unit of another one.
static constexpr float kFightX = 393.3f, kFightY = 324.0f, kFightZ = 8.17f;
static constexpr float kStandX = 393.3f, kStandY = 320.0f, kStandZ = 9.9f;
static constexpr std::uint32_t kOwn = 20134821, kOther = 11368;

static bool Has(const std::string& text, const char* part)
{
    return text.find(part) != std::string::npos;
}

static PlanStep Row(PlanStepKind kind, float x, float y, float z, std::uint32_t flags = 0)
{
    PlanStep s;
    s.kind = kind;
    s.x = x;
    s.y = y;
    s.z = z;
    s.flags = flags;
    ai::NormalizePlanStep(s);
    return s;
}

static DungeonPlan Plan(std::uint32_t laterBoss = 0)
{
    DungeonPlan plan;
    PlanStep pull = Row(PlanStepKind::Pull, kStandX + 3.0f, kStandY, kStandZ,
        ai::kPlanFlagStandPull | ai::kPlanFlagStandPullNoWalk | ai::kPlanFlagStandPullFightBack);
    pull.entries = { kOwn };
    pull.radius = 10.0f;
    plan.steps = { Row(PlanStepKind::Move, kFightX, kFightY + 30.0f, kFightZ),
        Row(PlanStepKind::Rest, kFightX, kFightY, kFightZ, ai::kPlanFlagRestFull),
        Row(PlanStepKind::Move, kStandX, kStandY, kStandZ), pull };
    if (laterBoss)
    {
        PlanStep boss = Row(PlanStepKind::Boss, kStandX, kStandY - 60.0f, kStandZ);
        boss.entry = laterBoss;
        plan.steps.push_back(boss);
    }
    return plan;
}

static StandPackReach Idle(std::uint64_t guid, std::uint32_t entry, float yd, float reachYd = 18.0f)
{
    StandPackReach u;
    u.guid = guid;
    u.entry = entry;
    u.x = kStandX;
    u.y = kStandY - yd;
    u.z = kStandZ;
    u.reachYd = reachYd;
    u.standing = true;
    return u;
}

static MemberFact At(const std::string& name, float y)
{
    MemberFact m;
    m.name = name;
    m.x = kFightX;
    m.y = y;
    m.z = kFightZ;
    return m;
}

// The party at the fight point, out of combat, the stand's live read holding `reach`.
static Facts Quiet(std::vector<StandPackReach> reach)
{
    Facts f;
    f.total = 5;
    f.alive = 5;
    f.carrier = "Tanky";
    f.seen = true;
    f.holdUnitsRead = true;
    f.leadX = kFightX;
    f.leadY = kFightY;
    f.leadZ = kFightZ;
    f.members = { At("Tanky", kFightY), At("Prist", kFightY + 1.0f) };
    f.pointLiquid = [](float, float, float) { return false; };
    f.pointFloorZ = [](float, float, float z) { return z; };
    f.rescueRead = true;
    f.rescueReadX = kStandX;
    f.rescueReadY = kStandY;
    f.rescueReadZ = kStandZ;
    f.rescueReach = std::move(reach);
    return f;
}

// The same party while a unit 35 yd off still has it in combat: a caster who keeps shooting, or one that runs away.
static Facts Fighting(std::vector<StandPackReach> reach, bool fleeing)
{
    Facts f = Quiet(std::move(reach));
    UnitFact u;
    u.guid = 99;
    u.entry = 4242;
    u.x = kStandX;
    u.y = kStandY - 35.0f;
    u.z = kStandZ;
    u.distLead = 39.0f;
    u.hostile = true;
    u.attackable = true;
    u.hitsParty = !fleeing;
    u.fleeing = fleeing;
    u.health = 50;
    u.maxHealth = 100;
    f.engagedUnits = { u };
    f.engagedRead = true;
    f.anyInCombat = true;
    f.leadInCombat = true;
    f.members[1].engaged = { u };
    f.members[1].inCombat = true;
    return f;
}

static Run AtTheStandRow(const DungeonPlan& plan)
{
    Run r = Start(&plan, 2);
    r.restDue = false;
    r.standFightBackStandStep = 3;
    return r;
}

static bool Walks(const std::string& order)
{
    return order.rfind("move 393.3 320.0 9.9", 0) == 0;
}

// Ticks `f` for `ms`: the run clock at the first order to the stand, 0 when none went out.
static std::uint64_t RunFor(Run& r, const Facts& f, std::uint32_t ms)
{
    for (std::uint32_t t = 0; t < ms && r.state == State::Running; t += kTickMs)
        if (Walks(Tick(r, f)))
            return r.runMs;
    return 0;
}

static void TestIdleEnemyKeyOffPausesAsBefore()
{
    DungeonPlan const plan = Plan();
    Run r = AtTheStandRow(plan);
    CHECK(RunFor(r, Quiet({ Idle(20, kOther, 20.0f) }), 30000) == 0);
    CHECK(r.state == State::Paused);
    CHECK(Has(r.note, "is held by entry 11368"));
}

// The live case: nothing fights, one enemy stands 20 yd from the stand (reach 18: inside the margin only). Also one whose
// reach covers the stand, and one beside the way.
static void TestIdleEnemyIsPassedAfterTheWait()
{
    for (StandPackReach const& unit : { Idle(20, kOther, 20.0f), Idle(20, kOther, 15.0f), Idle(20, kOther, 20.0f, 22.0f) })
    {
        DungeonPlan const plan = Plan();
        Run r = AtTheStandRow(plan);
        Facts const f = Quiet({ unit });
        CHECK(RunFor(r, f, 9000) == 0);
        CHECK(r.state == State::Running);
        CHECK(Has(r.note, "fight-back move clear: waiting 10 s: entry 11368"));
        std::uint64_t const walked = RunFor(r, f, 5000);
        CHECK(walked >= 10000 && walked <= 10000 + 2 * kTickMs);
        CHECK(r.state == State::Running);
        CHECK(r.standFightBackStandStep == static_cast<std::size_t>(-1));
        CHECK(Has(r.note, "entry 11368"));
        CHECK(Has(r.note, unit.y == kStandY - 15.0f ? "15.0 yd from the firing stand of step 3" : "20.0 yd from the firing stand of step 3"));
        CHECK(Has(r.note, "fought nobody for 10 s: the party goes on"));
    }
}

// A caster still shooting from 35 yd, or an enemy running away: no step towards the stand while it lasts, however long, and
// the whole wait again once it is over.
static void TestARealFightIsNeverWalkedPast()
{
    for (bool const fleeing : { false, true })
    {
        DungeonPlan const plan = Plan();
        Run r = AtTheStandRow(plan);
        Facts const quiet = Quiet({ Idle(20, kOther, 20.0f) });
        CHECK(RunFor(r, quiet, 8000) == 0);
        CHECK(RunFor(r, Fighting({ Idle(20, kOther, 20.0f) }, fleeing), 30000) == 0);
        CHECK(r.state == State::Running);
        std::uint64_t const over = r.runMs;
        CHECK(RunFor(r, quiet, 9000) == 0);
        std::uint64_t const walked = RunFor(r, quiet, 5000);
        CHECK(walked >= over + 10000);
    }
}

static void TestWhatStillHoldsTheReturn()
{
    auto const held = [](const DungeonPlan& plan, std::vector<StandPackReach> reach)
    {
        Run r = AtTheStandRow(plan);
        CHECK(RunFor(r, Quiet(std::move(reach)), 30000) == 0);
        CHECK(r.state == State::Paused);
        CHECK(Has(r.note, "fight-back move clear: "));
    };
    // The pull row's own enemy standing idle.
    held(Plan(), { Idle(20, kOwn, 15.0f) });
    // A boss of the plan, and a unit standing in one formation with him or with the row's own enemy.
    held(Plan(kOther), { Idle(20, kOther, 20.0f) });
    for (std::uint32_t const mate : { 777u, kOwn })
    {
        StandPackReach guard = Idle(20, kOther, 20.0f), other = Idle(21, mate, mate == kOwn ? 45.0f : 40.0f);
        guard.formation = other.formation = 5;
        held(Plan(mate == kOwn ? 0 : mate), { guard, other });
    }
    // A boss row's `entries` (his guards, a second boss) are boss units too.
    DungeonPlan guarded = Plan(777);
    guarded.steps.back().entries = { kOther };
    held(guarded, { Idle(20, kOther, 20.0f) });
    // One that moves (a wanderer, an evader, a fleer the party lost) does not only stand.
    StandPackReach moving = Idle(20, kOther, 20.0f);
    moving.standing = false;
    held(Plan(), { moving });
    // An idle bystander beside a listed one: the listed one still holds.
    held(Plan(), { Idle(20, kOther, 20.0f), Idle(21, kOwn, 15.0f) });
}

// A party of 40 (4 tanks, 10 healers) is quiet only when every one of them is.
static void TestQuietReadsEveryMember()
{
    Facts f = Quiet({});
    f.total = f.alive = 40;
    f.members.clear();
    for (int i = 0; i < 40; ++i)
    {
        MemberFact m = At("Bot" + std::to_string(i), kFightY);
        m.healer = i >= 4 && i < 14;
        f.members.push_back(m);
    }
    CHECK(FightBackPartyQuiet(f));
    f.members[39].engaged = Fighting({}, false).engagedUnits;
    CHECK(!FightBackPartyQuiet(f));
    f = Quiet({});
    f.engagedUnits = Fighting({}, false).engagedUnits; // a pet's fight
    CHECK(!FightBackPartyQuiet(f));
    f = Quiet({});
    f.anyInCombat = true;
    CHECK(!FightBackPartyQuiet(f));
}

int main()
{
    CHECK(!RunTuning{}.fightBackPassIdle);
    TestIdleEnemyKeyOffPausesAsBefore();
    RunTuning tuned;
    tuned.fightBackPassIdle = true;
    SetTuning(tuned);
    TestIdleEnemyIsPassedAfterTheWait();
    TestARealFightIsNeverWalkedPast();
    TestWhatStillHoldsTheReturn();
    TestQuietReadsEveryMember();
    std::cout << "test_fight_back_idle_policy: PASS\n";
    return 0;
}
