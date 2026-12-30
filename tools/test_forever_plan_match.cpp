// Standalone tests of forever/src/host/run/TbPlanMatch.h (the pure part of `.tb plan check` and of the step unit load, review fixes N5) and of
// forever/src/host/TbSqlNamesPure.h (the names the schema guard validates).
//   g++ -std=c++17 -Wall -Wextra tools/test_forever_plan_match.cpp -o /tmp/test_forever_plan_match && /tmp/test_forever_plan_match
#include "../forever/src/host/run/TbPlanMatch.h"
#include "../forever/src/host/TbSqlNamesPure.h"

#include <cstdlib>
#include <iostream>

using namespace TortoiseBots::run;

static int g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { std::cerr << "FAILED line " << __LINE__ << ": " #cond "\n"; std::exit(1); } } while (0)

static StepUnit Row(int leg, int seq, int idx, unsigned entry, float x, float y, float z, char const* role)
{
    StepUnit u;
    u.leg = std::uint8_t(leg);
    u.seq = std::uint16_t(seq);
    u.idx = std::uint8_t(idx);
    u.entry = entry;
    u.x = x;
    u.y = y;
    u.z = z;
    u.role = role;
    return u;
}

using Spawns = std::map<std::uint32_t, std::vector<SpawnRef>>;
static SpawnLookup Lookup(Spawns const& s)
{
    return [&s](std::uint32_t entry) -> std::vector<SpawnRef> const* { auto it = s.find(entry); return it == s.end() ? nullptr : &it->second; };
}

static UnitCheck const& At(PlanCheck const& c, int leg, int seq, int idx)
{
    for (UnitCheck const& u : c.units)
        if (u.leg == leg && u.seq == seq && u.idx == idx)
            return u;
    std::cerr << "no such unit\n";
    std::exit(1);
}

static void MatcherOrder()
{
    // The exporter's duplicate: a pack row and a patrol row of the SAME creature, one spawn. The patrol row is nearer to the spawn than the pack row.
    Spawns spawns{ { 11318, { { 100, 0.4f, 0, 0 } } } };
    std::vector<StepUnit> rows{ Row(2, 2, 0, 11318, 0, 0, 0, "pack"), Row(2, 2, 1, 11318, 0.5f, 0, 0, "patrol") };
    PlanCheck c = MatchPlanUnits(rows, Lookup(spawns));
    // the old single pass gave the spawn to the patrol row (0.1 yd) and left the PACK row missing; now the pack row takes it and the patrol row shares it
    CHECK(At(c, 2, 2, 0).result == UnitResult::Matched && At(c, 2, 2, 0).spawnId == 100);
    CHECK(At(c, 2, 2, 1).result == UnitResult::Matched && At(c, 2, 2, 1).spawnId == 100);
    CHECK(c.matchedCount == 2 && c.missingCount == 0 && c.steps == 1 && c.stepsOk == 1 && c.stepsShort == 0);
}

static void PatrolTakesAFreeSpawn()
{
    // a patrol that is a creature of its own (a second spawn of the entry, 4.9 yd away) takes the free one, not its pack row's
    Spawns spawns{ { 11321, { { 1, -111.34f, 52.05f, -18.69f }, { 2, -111.0f, 57.0f, -18.69f } } } };
    std::vector<StepUnit> rows{ Row(5, 1, 0, 11321, -111.34f, 52.05f, -18.69f, "pack"), Row(5, 1, 1, 11321, -111.0f, 56.9f, -18.69f, "patrol") };
    PlanCheck c = MatchPlanUnits(rows, Lookup(spawns));
    CHECK(At(c, 5, 1, 0).spawnId == 1);
    CHECK(At(c, 5, 1, 1).spawnId == 2 && At(c, 5, 1, 1).result == UnitResult::Matched);
}

static void PatrolNeverTakesAnotherMembersSpawn()
{
    // pack A (spawn 1 at the origin), pack B (spawn 2 at 0,40); the patrol row stands at 0,20: 20 yd from both, the nearest row is A (tie: lower idx), whose spawn is
    // 20 yd away (> 15): the patrol row stays missing, it does NOT take B's spawn.
    Spawns spawns{ { 7, { { 1, 0, 0, 0 }, { 2, 0, 40, 0 } } } };
    std::vector<StepUnit> rows{ Row(1, 1, 0, 7, 0, 0, 0, "pack"), Row(1, 1, 1, 7, 0, 40, 0, "pack"), Row(1, 1, 2, 7, 0, 20, 0, "patrol") };
    PlanCheck c = MatchPlanUnits(rows, Lookup(spawns));
    CHECK(At(c, 1, 1, 0).spawnId == 1 && At(c, 1, 1, 1).spawnId == 2);
    CHECK(At(c, 1, 1, 2).result == UnitResult::Missing && !At(c, 1, 1, 2).optional);
    CHECK(c.stepsShort == 1);
    // a patrol row nearest to B shares B's spawn
    rows[2] = Row(1, 1, 2, 7, 0, 33, 0, "patrol");
    c = MatchPlanUnits(rows, Lookup(spawns));
    CHECK(At(c, 1, 1, 2).spawnId == 2 && At(c, 1, 1, 2).result == UnitResult::Near);
}

static void PatrolOfAnotherStepOrEntryDoesNotShare()
{
    Spawns spawns{ { 7, { { 1, 0, 0, 0 } } }, { 8, { { 9, 0, 0, 0 } } } };
    // the pack row is in another step: no link
    std::vector<StepUnit> rows{ Row(1, 1, 0, 7, 0, 0, 0, "pack"), Row(1, 2, 0, 7, 0.2f, 0, 0, "patrol") };
    CHECK(At(MatchPlanUnits(rows, Lookup(spawns)), 1, 2, 0).result == UnitResult::Missing);
    // a pack row of another entry in the same step: no link
    rows = { Row(1, 1, 0, 8, 0, 0, 0, "pack"), Row(1, 1, 1, 7, 0.2f, 0, 0, "patrol") };
    PlanCheck c = MatchPlanUnits(rows, Lookup(spawns));
    CHECK(At(c, 1, 1, 1).spawnId == 1);                         // the patrol row finds the free spawn of ITS entry: that is pass 2, not sharing
    // a linked pack row that found nothing leaves the patrol row missing
    Spawns none{ { 7, { { 1, 500, 500, 0 } } } };
    rows = { Row(1, 1, 0, 7, 0, 0, 0, "pack"), Row(1, 1, 1, 7, 0.2f, 0, 0, "patrol") };
    c = MatchPlanUnits(rows, Lookup(none));
    CHECK(At(c, 1, 1, 0).result == UnitResult::Missing && At(c, 1, 1, 1).result == UnitResult::Missing);
}

static void OptionalAndTally()
{
    // entry 8996 has no spawn at all: optional, and its step is ok with the found member
    Spawns spawns{ { 1, { { 10, 0, 0, 0 } } } };
    std::vector<StepUnit> rows{ Row(6, 4, 0, 1, 0, 0, 0, "pack"), Row(6, 4, 1, 8996, 3, 0, 0, "pack") };
    PlanCheck c = MatchPlanUnits(rows, Lookup(spawns));
    CHECK(At(c, 6, 4, 1).optional && At(c, 6, 4, 1).result == UnitResult::Missing);
    CHECK(c.matchedCount == 1 && c.missingCount == 1 && c.optionalCount == 1 && c.stepsOk == 1 && c.stepsShort == 0);
    // the same thing run twice gives the same bytes (deterministic)
    PlanCheck d = MatchPlanUnits(rows, Lookup(spawns));
    CHECK(d.units.size() == c.units.size() && d.units[0].spawnId == c.units[0].spawnId);
    // a step with only missing non-optional members is short
    Spawns far{ { 1, { { 10, 100, 0, 0 } } } };
    c = MatchPlanUnits({ Row(0, 1, 0, 1, 0, 0, 0, "pack") }, Lookup(far));
    CHECK(c.missingCount == 1 && c.stepsShort == 1 && c.stepsOk == 0);
}

// The pack-clear hold reads a step's exact matches alone (MatchedSpawnsOfStep): a row 6 yd from a spawn is Near, and a
// Near spawn can be another pack's or a skipped pack's; a spawn another step's row binds is not this step's; and the
// exporter's pack + patrol duplicate of one creature is one spawn, under the pack row's role.
static void MatchedSpawnsOfAStep()
{
    Spawns spawns{ { 7, { { 1, 0, 0, 0 }, { 2, 0, 16, 0 }, { 3, 0, 30, 0 } } } };
    std::vector<StepUnit> rows{
        Row(1, 1, 0, 7, 0, 0, 0, "pack"),       // spawn 1, exactly
        Row(1, 1, 1, 7, 0, 24, 0, "pack"),      // 6 yd from spawn 3: Near, so no spawn of the row's own
        Row(2, 1, 0, 7, 0, 16, 0, "pack"),      // spawn 2, another step's exact match
        Row(1, 1, 2, 7, 0, 0.5f, 0, "patrol")   // the exporter's duplicate of spawn 1
    };
    PlanCheck c = MatchPlanUnits(rows, Lookup(spawns));
    CHECK(At(c, 1, 1, 0).result == UnitResult::Matched && At(c, 1, 1, 0).spawnId == 1);
    CHECK(At(c, 1, 1, 1).result == UnitResult::Near && At(c, 1, 1, 1).spawnId == 3);
    CHECK(At(c, 2, 1, 0).result == UnitResult::Matched && At(c, 2, 1, 0).spawnId == 2);
    CHECK(At(c, 1, 1, 2).result == UnitResult::Matched && At(c, 1, 1, 2).spawnId == 1);
    std::vector<StepPackSpawn> const step1 = MatchedSpawnsOfStep(c, 1, 1);
    CHECK(step1.size() == 1 && step1[0].spawnId == 1 && step1[0].entry == 7 && step1[0].role == "pack");
    std::vector<StepPackSpawn> const step2 = MatchedSpawnsOfStep(c, 2, 1);
    CHECK(step2.size() == 1 && step2[0].spawnId == 2);
    CHECK(MatchedSpawnsOfStep(c, 9, 9).empty());
}

static void CacheHoldsAcrossReloadAndEviction()
{
    PlanCheckCache cache;
    auto make = [](char const* plan) { auto c = std::make_shared<PlanCheck>(); c->plan = plan; c->matchedCount = 7; return std::shared_ptr<PlanCheck const>(c); };
    PlanCheckKey first{ 389, 1, "p0" };
    cache.Put(first, make("p0"), 1000);
    std::shared_ptr<PlanCheck const> held = cache.Find(first);
    CHECK(held && held->matchedCount == 7);
    CHECK(cache.FindYoungerThan(first, 1500, 1000) != nullptr);         // a forced refresh inside the bound is answered from the cache
    CHECK(cache.FindYoungerThan(first, 2000, 1000) == nullptr);         // at the bound it recomputes
    for (int i = 1; i <= int(PlanCheckCache::kCap); ++i)                // the 17th key evicts the first
        cache.Put(PlanCheckKey{ 389, std::uint32_t(i), "p" + std::to_string(i) }, make("x"), 3000);
    CHECK(cache.Size() == PlanCheckCache::kCap && cache.Find(first) == nullptr);
    CHECK(held->plan == "p0" && held->matchedCount == 7);               // the holder's copy survived the eviction
    std::shared_ptr<PlanCheck const> second = cache.Find(PlanCheckKey{ 389, 2, "p2" });
    cache.Clear();                                                      // what a successful reload does
    CHECK(cache.Size() == 0 && second && second->plan == "x" && held->plan == "p0");
}

static ai::DungeonPlan PrekillLayout()
{
    ai::DungeonPlan plan;
    plan.name = "prekill-test";
    plan.map = 33;
    auto addStep = [&plan](int leg, int seq, ai::PlanStepKind kind)
    {
        ai::PlanStep step;
        step.leg = std::uint8_t(leg);
        step.seq = std::uint16_t(seq);
        step.kind = kind;
        plan.steps.push_back(step);
    };
    addStep(1, 1, ai::PlanStepKind::Pull);
    addStep(1, 2, ai::PlanStepKind::Move);
    addStep(1, 3, ai::PlanStepKind::Pull);
    addStep(1, 4, ai::PlanStepKind::Boss);
    return plan;
}

static void PrekillSelectsOnlyTheListedEarlierRows()
{
    ai::DungeonPlan const plan = PrekillLayout();
    std::vector<StepUnit> const rows{ Row(1, 1, 0, 11, 0, 0, 0, "pack"), Row(1, 1, 1, 11, 5, 0, 0, "pack"),
        Row(1, 3, 0, 22, 0, 0, 0, "pack"), Row(1, 4, 0, 33, 0, 0, 0, "boss") };
    Spawns const spawns{ { 11, { { 10, 0, 0, 0 }, { 12, 5, 0, 0 } } }, { 22, { { 20, 0, 0, 0 } } }, { 33, { { 30, 0, 0, 0 } } } };
    SpawnLookup const lookup = Lookup(spawns);
    EncounterLookup const encounterOf = [&plan](std::uint32_t, std::uint32_t entry) { return PrekillPlanRowEncounterKey(plan, entry); };
    PlanCheck const check = MatchPlanUnits(rows, lookup);
    // a start at step 2 kills the two rows of step (1,1) and nothing of the pull at (1,3) or the boss at (1,4)
    PrekillSelection const sel = SelectPrekillTargets(plan, rows, check, lookup, encounterOf, 2);
    CHECK(sel.targets.size() == 2 && sel.targets[0].spawnId == 10 && sel.targets[1].spawnId == 12);
    CHECK(sel.targets[0].entry == 11 && sel.notLoaded == 0 && sel.kept.empty() && sel.encounterLater == 0);
    // The selection carries the spawns the later rows list: the kill loop checks an encounter's whole group against them.
    CHECK(sel.later.count(20) == 1 && sel.later.count(30) == 1 && sel.later.count(10) == 0);
    // a start at step 0 kills nothing; past the last step every pull and boss row is killed
    CHECK(SelectPrekillTargets(plan, rows, check, lookup, encounterOf, 0).targets.empty());
    CHECK(SelectPrekillTargets(plan, rows, check, lookup, encounterOf, plan.steps.size()).targets.size() == 4);
    // A spawn an earlier row and a later row both list is kept. The one-to-one check gives it to the earlier row, so the later
    // row reads Missing there: the later claim must come from the raw rows, never from the check.
    std::vector<StepUnit> const bothRows{ Row(1, 1, 0, 11, 0, 0, 0, "pack"), Row(1, 3, 0, 11, 0, 0, 0, "pack") };
    Spawns const oneSpawn{ { 11, { { 10, 0, 0, 0 } } } };
    SpawnLookup const oneLookup = Lookup(oneSpawn);
    PlanCheck const sharedCheck = MatchPlanUnits(bothRows, oneLookup);
    CHECK(At(sharedCheck, 1, 1, 0).spawnId == 10);
    CHECK(At(sharedCheck, 1, 3, 0).result == UnitResult::Missing);   // the shared spawn is bound to the earlier row only
    CHECK(PrekillProtectedSpawns(plan, bothRows, oneLookup, 2).count(10) == 1);
    // It is dead in a real run by the start (the earlier pull killed it), so it is killed and counted as listed again.
    PrekillSelection const sharedSel = SelectPrekillTargets(plan, bothRows, sharedCheck, oneLookup, encounterOf, 2);
    CHECK(sharedSel.targets.size() == 1 && sharedSel.targets[0].spawnId == 10 && sharedSel.kept.empty());
    CHECK(sharedSel.listedAgain == (std::set<std::uint32_t>{ 10 }) && sharedSel.later.count(10) == 0);
    // a row the check could not bind exactly is counted, never guessed at, and its own spawn is still not protected (500 yd away)
    std::vector<StepUnit> const far{ Row(1, 1, 0, 11, 0, 0, 0, "pack"), Row(1, 4, 0, 44, 500, 0, 0, "boss") };
    Spawns const farSpawns{ { 11, { { 10, 0, 0, 0 } } }, { 44, { { 40, 0, 0, 0 } } } };
    SpawnLookup const farLookup = Lookup(farSpawns);
    PlanCheck const farCheck = MatchPlanUnits(far, farLookup);
    CHECK(farCheck.units[1].result == UnitResult::Near || farCheck.units[1].result == UnitResult::Missing);
    CHECK(PrekillProtectedSpawns(plan, far, farLookup, 2).empty());
    PrekillSelection const farSel = SelectPrekillTargets(plan, far, farCheck, farLookup, encounterOf, 4);
    CHECK(farSel.targets.size() == 1 && farSel.targets[0].spawnId == 10 && farSel.notLoaded == 1);
}

// The grids a prekill loads: one per distinct cell of the targets the map has no creature for, at the first missing
// spawn's own point, and none for a spawn whose respawn is pending (its grid already holds the spawn, so a load cannot
// bring the creature back).
static void PrekillLoadsTheGridsOfItsMissingTargets()
{
    PrekillGridCellOf const cellOf = [](float x, float y)
    {
        return PrekillGridCell{ x < 100.0f ? 0u : 1u, y < 0.0f ? 0u : 1u };
    };
    std::vector<PrekillMissingSpawn> const missing{
        { 10.0f, 5.0f, false },     // cell (0, 1)
        { 20.0f, -5.0f, false },    // cell (0, 0)
        { 150.0f, 5.0f, true },     // a pending respawn: its cell is not loaded
        { 30.0f, -5.0f, false } };  // cell (0, 0) again: one load for both
    std::vector<PrekillGridLoad> const loads = PrekillGridsToLoad(missing, cellOf);
    CHECK(loads.size() == 2);
    CHECK(loads[0].cell.x == 0 && loads[0].cell.y == 1 && loads[0].x == 10.0f && loads[0].y == 5.0f);
    CHECK(loads[1].cell.x == 0 && loads[1].cell.y == 0 && loads[1].x == 20.0f && loads[1].y == -5.0f);
    // The pending respawn alone loads nothing, and no missing spawn loads nothing.
    std::vector<PrekillMissingSpawn> const pendingOnly{ { 10.0f, 5.0f, true } };
    CHECK(PrekillGridsToLoad(pendingOnly, cellOf).empty());
    CHECK(PrekillGridsToLoad({}, cellOf).empty());
}

// The live pool member standing at a pooled-out spawn's point (PrekillPoolStandIn): only an alive creature of the same
// pool within 1 yd, nearest first, ties by lower spawn id; a protected creature or a protected point makes the spot the
// run's, and a member of another pool is never a stand-in.
static void PrekillFindsThePoolStandInAtTheSpot()
{
    // Two alternates at one point, only the higher spawn id alive: the pool picked it.
    std::vector<PrekillPoolCandidate> const alternates{
        { 300, 10, 100.0f, 20.0f, 3.0f, false },
        { 301, 10, 100.0f, 20.0f, 3.0f, true } };
    CHECK(PrekillPoolStandIn(10, 100.0f, 20.0f, 3.0f, alternates, {}, {}).spawnId == 301);

    // 1.5 yd away is another spot, and a non-pooled creature is no alternate.
    std::vector<PrekillPoolCandidate> const far{ { 40, 10, 101.5f, 20.0f, 3.0f, true } };
    CHECK(PrekillPoolStandIn(10, 100.0f, 20.0f, 3.0f, far, {}, {}).spawnId == 0);
    std::vector<PrekillPoolCandidate> const notPooled{ { 41, 0, 100.0f, 20.0f, 3.0f, true } };
    CHECK(PrekillPoolStandIn(10, 100.0f, 20.0f, 3.0f, notPooled, {}, {}).spawnId == 0);

    // A live member of a different pool at the point is another pool's, never this row's stand-in.
    std::vector<PrekillPoolCandidate> const otherPool{ { 43, 11, 100.0f, 20.0f, 3.0f, true } };
    CHECK(PrekillPoolStandIn(10, 100.0f, 20.0f, 3.0f, otherPool, {}, {}).spawnId == 0);

    std::vector<PrekillPoolCandidate> const one{ { 42, 10, 100.0f, 20.0f, 3.0f, true } };
    CHECK(PrekillPoolStandIn(0, 100.0f, 20.0f, 3.0f, one, {}, {}).spawnId == 0);
    PrekillPoolPick const byId = PrekillPoolStandIn(10, 100.0f, 20.0f, 3.0f, one, { 42 }, {});
    CHECK(byId.spawnId == 0 && byId.kept);
    PrekillPoolPick const byPoint = PrekillPoolStandIn(10, 100.0f, 20.0f, 3.0f, one, {},
        { std::array<float, 3>{ 100.5f, 20.0f, 3.0f } });
    CHECK(byPoint.spawnId == 0 && byPoint.kept);

    // Two alive at the point: the lower spawn id wins the tie.
    std::vector<PrekillPoolCandidate> const pair{
        { 51, 10, 100.0f, 20.0f, 3.0f, true },
        { 50, 10, 100.0f, 20.0f, 3.0f, true } };
    CHECK(PrekillPoolStandIn(10, 100.0f, 20.0f, 3.0f, pair, {}, {}).spawnId == 50);
}

// The door rows a prekill opens: a gossip row's `door`, an `open` row's object and a `use_on` row's object, each at the
// state the plan's own wait_object row before the start reads (2 = the alternative open), and none of the objects a row at
// or after the start still uses.
static void PrekillPicksTheDoorRowsBeforeTheStart()
{
    ai::DungeonPlan plan;
    plan.name = "prekill-doors";
    plan.map = 429;
    auto add = [&plan](int leg, int seq, ai::PlanStepKind kind, unsigned entry, unsigned door = 0, unsigned param = 0,
        unsigned flags = 0, char const* label = "")
    {
        ai::PlanStep step;
        step.leg = std::uint8_t(leg);
        step.seq = std::uint16_t(seq);
        step.kind = kind;
        step.entry = entry;
        step.door = door;
        step.param = param;
        step.flags = flags;
        step.x = 10.0f * seq;
        step.y = -20.0f * seq;
        step.z = 3.0f;
        step.label = label;
        plan.steps.push_back(step);
    };
    add(1, 0, ai::PlanStepKind::Move, 0);
    add(1, 1, ai::PlanStepKind::Gossip, 14241, 176907, 1, 0, "Ironbark opens the Conservatory");
    add(1, 2, ai::PlanStepKind::WaitObject, 176907, 0, 1);
    add(1, 3, ai::PlanStepKind::Open, 124371);
    add(1, 4, ai::PlanStepKind::WaitObject, 124371, 0, 2);                    // the door wants the alternative open
    add(1, 5, ai::PlanStepKind::UseOn, 16398);
    add(1, 6, ai::PlanStepKind::WaitObject, 16397, 0, 2);                     // a door no opener row here names
    add(1, 7, ai::PlanStepKind::Hold, 170571, 0, 0, ai::kPlanFlagDoneObject, "the event's object");
    add(1, 8, ai::PlanStepKind::Open, 600);
    add(1, 9, ai::PlanStepKind::Gossip, 3849, 600, 1, 0, "the run's other opener");
    add(1, 10, ai::PlanStepKind::Loot, 700);
    add(1, 11, ai::PlanStepKind::Boss, 11492);

    // A start at 7: only the three opening rows before it, in plan order, and every object a later row uses is kept.
    PrekillDoors const doors = PrekillDoorsToOpen(plan, 7);
    CHECK(doors.rows.size() == 3);
    CHECK(doors.rows[0].entry == 176907 && doors.rows[0].state == 1 && doors.rows[0].kind == ai::PlanStepKind::Gossip);
    CHECK(doors.rows[0].leg == 1 && doors.rows[0].seq == 1);
    // The wait row names where the object stands: the gossip row's point is the NPC, which can be far from the door.
    CHECK(doors.rows[0].x == 20.0f && doors.rows[0].y == -40.0f && doors.rows[0].radius == ai::kPlanDoorSearchYd);
    CHECK(doors.rows[0].label == "Ironbark opens the Conservatory");
    CHECK(doors.rows[1].entry == 124371 && doors.rows[1].state == 2 && doors.rows[1].kind == ai::PlanStepKind::Open);
    CHECK(doors.rows[1].x == 40.0f && doors.rows[1].y == -80.0f && doors.rows[1].radius == ai::kPlanDoorSearchYd);
    // No wait row: the opener's own point and its own 5 yd object search.
    CHECK(doors.rows[2].entry == 16398 && doors.rows[2].state == 1 && doors.rows[2].kind == ai::PlanStepKind::UseOn);
    CHECK(doors.rows[2].x == 50.0f && doors.rows[2].y == -100.0f && doors.rows[2].radius == 5.0f);
    CHECK(doors.protectedEntries == (std::set<std::uint32_t>{ 170571, 600, 700 }));

    // A start at the first step opens nothing and keeps every object the plan uses.
    PrekillDoors const none = PrekillDoorsToOpen(plan, 0);
    CHECK(none.rows.empty());
    CHECK(none.protectedEntries == (std::set<std::uint32_t>{ 176907, 124371, 16398, 16397, 170571, 600, 700 }));

    // A start past the last step: every opener row is read, two rows of object 600 included (the executor opens it once).
    PrekillDoors const all = PrekillDoorsToOpen(plan, plan.steps.size());
    CHECK(all.rows.size() == 5 && all.protectedEntries.empty());
    CHECK(all.rows[3].entry == 600 && all.rows[4].entry == 600 && all.rows[4].state == 1);

    // A gossip row without a `door` opens nothing, and a wait_object row is never an opener of its own.
    ai::DungeonPlan other;
    other.name = "prekill-doors-none";
    ai::PlanStep gossip;
    gossip.kind = ai::PlanStepKind::Gossip;
    gossip.entry = 3849;
    ai::PlanStep wait;
    wait.kind = ai::PlanStepKind::WaitObject;
    wait.entry = 18895;
    wait.param = 1;
    other.steps = { gossip, wait };
    CHECK(PrekillDoorsToOpen(other, 2).rows.empty());
    CHECK(PrekillDoorsToOpen(other, 1).rows.empty());
    CHECK(PrekillDoorsToOpen(other, 1).protectedEntries == (std::set<std::uint32_t>{ 18895 }));

    // An open_proof row uses a statue whose use changes no state: it is no door row.
    ai::DungeonPlan proof;
    ai::PlanStep statue;
    statue.kind = ai::PlanStepKind::Open;
    statue.openProof = true;
    statue.entry = 148830;
    proof.steps = { statue };
    CHECK(PrekillDoorsToOpen(proof, 1).rows.empty());

    // The wait that decides the wanted state is the one AFTER the opener: a wait before it reads the state the opener
    // replaces and is not the plan's expectation.
    ai::DungeonPlan sequence;
    sequence.name = "prekill-doors-state";
    ai::PlanStep waitClosed;
    waitClosed.kind = ai::PlanStepKind::WaitObject;
    waitClosed.entry = 600;
    waitClosed.param = 0;
    waitClosed.x = 5.0f;
    ai::PlanStep open;
    open.kind = ai::PlanStepKind::Open;
    open.entry = 600;
    open.x = 10.0f;
    ai::PlanStep waitAlt;
    waitAlt.kind = ai::PlanStepKind::WaitObject;
    waitAlt.entry = 600;
    waitAlt.param = 2;
    waitAlt.x = 20.0f;
    sequence.steps = { waitClosed, open, waitAlt };
    PrekillDoors const state = PrekillDoorsToOpen(sequence, 3);
    CHECK(state.rows.size() == 1 && state.rows[0].entry == 600 && state.rows[0].state == 2);
    CHECK(state.rows[0].x == 20.0f && state.rows[0].radius == ai::kPlanDoorSearchYd);

    // A quest row's hand-in opens its own `door` to the state `object_state` names: a start past it opens the door there,
    // and a start before it keeps an earlier opener's row off the door the hand-in has to set.
    ai::DungeonPlan quests;
    quests.name = "prekill-doors-quest";
    ai::PlanStep questGossip;
    questGossip.kind = ai::PlanStepKind::Gossip;
    questGossip.entry = 3849;
    questGossip.door = 176000;
    ai::PlanStep turnIn;
    turnIn.kind = ai::PlanStepKind::Quest;
    turnIn.entry = 8880;
    turnIn.item = 4295;
    turnIn.param = 3;
    turnIn.door = 176001;
    turnIn.objectState = 2;
    turnIn.x = 30.0f;
    turnIn.y = -60.0f;
    turnIn.z = 5.0f;
    quests.steps = { questGossip, turnIn };
    PrekillDoors const afterQuest = PrekillDoorsToOpen(quests, 2);
    CHECK(afterQuest.rows.size() == 2 && afterQuest.protectedEntries.empty());
    CHECK(afterQuest.rows[1].entry == 176001 && afterQuest.rows[1].kind == ai::PlanStepKind::Quest);
    CHECK(afterQuest.rows[1].state == 2 && afterQuest.rows[1].x == 30.0f && afterQuest.rows[1].y == -60.0f);
    CHECK(afterQuest.rows[1].radius == ai::kQuestDoorSearchYd);
    // Before the start the quest row still uses its door: the earlier gossip row is kept off it.
    PrekillDoors const beforeQuest = PrekillDoorsToOpen(quests, 1);
    CHECK(beforeQuest.rows.size() == 1 && beforeQuest.rows[0].kind == ai::PlanStepKind::Gossip);
    CHECK(beforeQuest.protectedEntries == (std::set<std::uint32_t>{ 176001 }));
    // A quest row that wants the door closed opens nothing (the executor skips a state 0 row).
    quests.steps[1].objectState = 0;
    PrekillDoors const closedQuest = PrekillDoorsToOpen(quests, 2);
    CHECK(closedQuest.rows.size() == 2 && closedQuest.rows[1].state == 0);
}
// The spawns a prekill has to read before it selects: the rows before N it may kill (only the ones the check bound
// exactly) and the rows at or after N that protect them, read from the raw rows and their positions.
static void PrekillReadsTheSpawnsOfBothSides()
{
    ai::DungeonPlan const plan = PrekillLayout();
    std::vector<StepUnit> const rows{ Row(1, 1, 0, 11, 0, 0, 0, "pack"), Row(1, 1, 1, 11, 5, 0, 0, "pack"),
        Row(1, 1, 2, 44, 520, 0, 0, "pack"), Row(1, 3, 0, 22, 0, 0, 0, "pack"), Row(1, 4, 0, 33, 0, 0, 0, "boss") };
    Spawns const spawns{ { 11, { { 10, 0, 0, 0 }, { 12, 5, 0, 0 } } }, { 44, { { 40, 510, 0, 0 } } },
        { 22, { { 20, 0, 0, 0 } } }, { 33, { { 30, 0, 0, 0 } } } };
    SpawnLookup const lookup = Lookup(spawns);
    PlanCheck const check = MatchPlanUnits(rows, lookup);
    CHECK(At(check, 1, 1, 2).result == UnitResult::Near);   // 10 yd from the row: no target, so not read for a kill
    // The two earlier targets and the spawns of every later row; the row the check could only read as near is left out.
    CHECK(PrekillSpawnsToRead(plan, rows, check, lookup, 2) == (std::set<std::uint32_t>{ 10, 12, 20, 30 }));
    // With the start at the first step every row protects: the row list comes from the raw rows, not the check.
    CHECK(PrekillSpawnsToRead(plan, rows, check, lookup, 0) == (std::set<std::uint32_t>{ 10, 12, 20, 30 }));
}

// A plan boss step names its whole encounter (the step's own entry and its `entries`): a prekill kills it whole or not at
// all, because a kill of one creature runs its death scripts and a linked death (the Twin Emperors) would take another.
static void PrekillKeepsAnEncounterWhole()
{
    ai::DungeonPlan plan;
    plan.name = "prekill-encounter";
    plan.map = 33;
    auto addStep = [&plan](int leg, int seq, ai::PlanStepKind kind, unsigned entry, std::initializer_list<unsigned> entries)
    {
        ai::PlanStep step;
        step.leg = std::uint8_t(leg);
        step.seq = std::uint16_t(seq);
        step.kind = kind;
        step.entry = entry;
        for (unsigned e : entries)
            step.entries.push_back(e);
        plan.steps.push_back(step);
    };
    addStep(1, 1, ai::PlanStepKind::Pull, 0, {});
    addStep(1, 2, ai::PlanStepKind::Pull, 0, {});
    addStep(1, 3, ai::PlanStepKind::Boss, 50, { 51 });
    Spawns const spawns{ { 50, { { 300, 0, 0, 0 } } }, { 51, { { 301, 0, 0, 0 } } }, { 11, { { 10, 0, 0, 0 } } } };
    SpawnLookup const lookup = Lookup(spawns);
    // The candidate side asks the plan's boss list first (the command's IsBossEntry): 50 is a boss, 51 is only an entry of
    // its step, 11 is trash.
    std::set<std::uint32_t> const bosses{ 50 };
    EncounterLookup const encounterOf = [&plan, &bosses](std::uint32_t, std::uint32_t entry)
    {
        return bosses.count(entry) ? PrekillPlanRowEncounterKey(plan, entry) : std::uint64_t(0);
    };
    // a row of the boss step's own entry or of one of its entries names the same encounter; trash names none
    CHECK(PrekillPlanRowEncounterKey(plan, 50) == 3);
    CHECK(PrekillPlanRowEncounterKey(plan, 51) == 3);
    CHECK(PrekillPlanRowEncounterKey(plan, 11) == 0);
    // one creature before N, the other at or after N: neither is killed
    std::vector<StepUnit> const split{ Row(1, 1, 0, 50, 0, 0, 0, "boss"), Row(1, 3, 0, 51, 0, 0, 0, "boss") };
    PlanCheck const splitCheck = MatchPlanUnits(split, lookup);
    PrekillSelection const splitSel = SelectPrekillTargets(plan, split, splitCheck, lookup, encounterOf, 2);
    CHECK(splitSel.targets.empty() && splitSel.encounterLater == 1 && splitSel.kept.empty());
    // both before N: the boss is a target of the encounter; a row of one of its entries is a target of its own (the
    // encounter groups from the boss, and the add dies with it in the instance or by its own row here)
    std::vector<StepUnit> const both{ Row(1, 1, 0, 50, 0, 0, 0, "boss"), Row(1, 2, 0, 51, 0, 0, 0, "boss") };
    PlanCheck const bothCheck = MatchPlanUnits(both, lookup);
    PrekillSelection const bothSel = SelectPrekillTargets(plan, both, bothCheck, lookup, encounterOf, 3);
    CHECK(bothSel.targets.size() == 2 && bothSel.targets[0].encounter == 3 && bothSel.targets[1].encounter == 0);
    CHECK(bothSel.encounterLater == 0);
    // trash is unchanged
    std::vector<StepUnit> const trash{ Row(1, 1, 0, 11, 0, 0, 0, "pack") };
    PlanCheck const trashCheck = MatchPlanUnits(trash, lookup);
    PrekillSelection const trashSel = SelectPrekillTargets(plan, trash, trashCheck, lookup, encounterOf, 3);
    CHECK(trashSel.targets.size() == 1 && trashSel.targets[0].spawnId == 10 && trashSel.targets[0].encounter == 0);
}

// On a raid map every creature that is a boss is left alive and counted as `raid boss`: a raid's linked bosses sit in
// different rows (the Twin Emperors), so a row of one cannot keep the other and the plan's boss row (its own entry or one
// of its entries) decides. The trash before the start is still killed, and a 5-man keeps the per-encounter rule unchanged.
static void PrekillLeavesRaidBossesAlive()
{
    ai::DungeonPlan plan;
    plan.name = "prekill-raid";
    plan.map = 33;
    auto addStep = [&plan](int leg, int seq, ai::PlanStepKind kind, unsigned entry, std::initializer_list<unsigned> entries)
    {
        ai::PlanStep step;
        step.leg = std::uint8_t(leg);
        step.seq = std::uint16_t(seq);
        step.kind = kind;
        step.entry = entry;
        for (unsigned e : entries)
            step.entries.push_back(e);
        plan.steps.push_back(step);
    };
    addStep(1, 1, ai::PlanStepKind::Pull, 0, {});
    addStep(1, 2, ai::PlanStepKind::Boss, 50, { 51 });
    addStep(1, 3, ai::PlanStepKind::Pull, 0, {});
    Spawns const spawns{ { 11, { { 10, 0, 0, 0 } } }, { 50, { { 500, 0, 0, 0 } } }, { 51, { { 510, 0, 0, 0 } } } };
    SpawnLookup const lookup = Lookup(spawns);
    // the trash, the boss of its own row, and the other twin in a row of its own (it is named by the boss row's entries)
    std::vector<StepUnit> const rows{ Row(1, 1, 0, 11, 0, 0, 0, "pack"), Row(1, 2, 0, 50, 0, 0, 0, "boss"),
        Row(1, 3, 0, 51, 0, 0, 0, "boss") };
    PlanCheck const check = MatchPlanUnits(rows, lookup);
    EncounterLookup const encounterOf = [&plan](std::uint32_t, std::uint32_t entry) { return PrekillPlanRowEncounterKey(plan, entry); };
    // the raid's lookup, as the command builds it: the plan's boss row names 50 and, through its entries, 51
    BossLookup const bossOf = [&plan](std::uint32_t, std::uint32_t entry) { return PrekillPlanRowEncounterKey(plan, entry) != 0; };
    // a start at the twin's row: the boss row before it is not killed either, and its trash is
    PrekillSelection const raidSel = SelectPrekillTargets(plan, rows, check, lookup, encounterOf, 3, bossOf);
    CHECK(raidSel.targets.size() == 1 && raidSel.targets[0].spawnId == 10 && raidSel.targets[0].encounter == 0);
    CHECK(raidSel.raidBoss == 2 && raidSel.encounterLater == 0 && raidSel.notLoaded == 0 && raidSel.kept.empty());
    // the same rows with no boss lookup (a 5-man): the boss row is an encounter target of its step, killed whole
    PrekillSelection const dungeonSel = SelectPrekillTargets(plan, rows, check, lookup, encounterOf, 3);
    CHECK(dungeonSel.targets.size() == 3 && dungeonSel.targets[1].spawnId == 500 && dungeonSel.targets[1].encounter == 2);
    CHECK(dungeonSel.targets[2].spawnId == 510 && dungeonSel.targets[2].encounter == 2 && dungeonSel.raidBoss == 0);
    // a start right after the boss row: the raid leaves it alive as `raid boss`, and the 5-man keeps it as the encounter a
    // later row (the twin's pull row) names, so in neither is it killed and the trash is
    PrekillSelection const raidBossRowSel = SelectPrekillTargets(plan, rows, check, lookup, encounterOf, 2, bossOf);
    CHECK(raidBossRowSel.targets.size() == 1 && raidBossRowSel.targets[0].spawnId == 10 && raidBossRowSel.raidBoss == 1);
    PrekillSelection const dungeonBossRowSel = SelectPrekillTargets(plan, rows, check, lookup, encounterOf, 2);
    CHECK(dungeonBossRowSel.targets.size() == 1 && dungeonBossRowSel.targets[0].spawnId == 10);
    CHECK(dungeonBossRowSel.encounterLater == 1 && dungeonBossRowSel.raidBoss == 0);
}

// The cutoff is the start step's own index, as `.tb run start ... from step <N>` resolves it (a start inside a scripted
// event resolves to the step that starts it): a row of the step before it is killed, a row of that step is never.
static void PrekillStopsAtTheStartStep()
{
    ai::DungeonPlan plan;
    plan.name = "prekill-boundary";
    plan.map = 33;
    auto addStep = [&plan](int leg, int seq)
    {
        ai::PlanStep step;
        step.leg = std::uint8_t(leg);
        step.seq = std::uint16_t(seq);
        step.kind = ai::PlanStepKind::Pull;
        plan.steps.push_back(step);
    };
    addStep(1, 1);
    addStep(1, 2);
    addStep(1, 3);
    Spawns const spawns{ { 21, { { 100, 0, 0, 0 } } }, { 22, { { 200, 10, 0, 0 } } }, { 23, { { 300, 20, 0, 0 } } } };
    SpawnLookup const lookup = Lookup(spawns);
    std::vector<StepUnit> const rows{ Row(1, 1, 0, 21, 0, 0, 0, "pack"), Row(1, 2, 0, 22, 10, 0, 0, "pack"),
        Row(1, 3, 0, 23, 20, 0, 0, "pack") };
    PlanCheck const check = MatchPlanUnits(rows, lookup);
    EncounterLookup const encounterOf = [&plan](std::uint32_t, std::uint32_t entry) { return PrekillPlanRowEncounterKey(plan, entry); };
    // a start at index 2: the row of step 1 (the step before it) is a target, the row of step 2 (the start itself) never
    PrekillSelection const sel = SelectPrekillTargets(plan, rows, check, lookup, encounterOf, 2);
    CHECK(sel.targets.size() == 2 && sel.targets[0].spawnId == 100 && sel.targets[1].spawnId == 200);
    // a start at index 1: only step 0's row
    PrekillSelection const first = SelectPrekillTargets(plan, rows, check, lookup, encounterOf, 1);
    CHECK(first.targets.size() == 1 && first.targets[0].spawnId == 100);
    // a start at index 0 kills nothing: the start step is the first step
    CHECK(SelectPrekillTargets(plan, rows, check, lookup, encounterOf, 0).targets.empty());
}

// What a pull row before the start listed is dead in a real run by the start, whatever a later row lists (BRD group 46,
// LBRS 222-230 against 315-316); what is listed for the first time at or after the start stays, and so does a spawn that is
// back within a minute, or one only a boss or a move row listed before the start.
static void PrekillKillsWhatAnEarlierPullListed()
{
    ai::DungeonPlan const plan = PrekillLayout();   // pull (1,1), move (1,2), pull (1,3), boss (1,4)
    EncounterLookup const encounterOf = [](std::uint32_t, std::uint32_t) { return std::uint64_t(0); };
    Spawns const spawns{ { 11, { { 10, 1, 0, 0 } } }, { 22, { { 20, 50, 0, 0 } } }, { 33, { { 30, 90, 0, 0 } } } };
    SpawnLookup const lookup = Lookup(spawns);

    // The later row stands nearer the spawn, so the one-to-one check gives it the spawn and reads the earlier row Missing
    // or Near: the earlier pull still listed it.
    std::vector<StepUnit> const nearer{ Row(1, 1, 0, 11, 0, 0, 0, "pack"), Row(1, 3, 0, 11, 1, 0, 0, "pack"),
        Row(1, 3, 1, 22, 50, 0, 0, "pack") };
    PlanCheck const nearerCheck = MatchPlanUnits(nearer, lookup);
    CHECK(At(nearerCheck, 1, 1, 0).result == UnitResult::Missing);
    PrekillSelection const sel = SelectPrekillTargets(plan, nearer, nearerCheck, lookup, encounterOf, 2);
    CHECK(sel.targets.size() == 1 && sel.targets[0].spawnId == 10 && sel.notLoaded == 0);
    CHECK(sel.listedAgain == (std::set<std::uint32_t>{ 10 }));
    // Spawn 20 is listed for the first time at the start's side: kept alive, never a target.
    CHECK(sel.later.count(20) == 1 && sel.later.count(10) == 0);
    CHECK(PrekillSpawnsToRead(plan, nearer, nearerCheck, lookup, 2).count(10) == 1);

    // A spawn that is back within a minute is not dead at the start: a later listing keeps it, as before.
    RespawnerLookup const respawner = [](std::uint32_t spawnId) { return spawnId == 10; };
    std::vector<StepUnit> const twice{ Row(1, 1, 0, 11, 1, 0, 0, "pack"), Row(1, 3, 0, 11, 1, 0, 0, "pack") };
    PlanCheck const twiceCheck = MatchPlanUnits(twice, lookup);
    PrekillSelection const back = SelectPrekillTargets(plan, twice, twiceCheck, lookup, encounterOf, 2, {}, respawner);
    CHECK(back.targets.empty() && back.kept == (std::set<std::uint32_t>{ 10 }) && back.listedAgain.empty());
    CHECK(back.later.count(10) == 1);

    // A move row's unit is no pull's target: the later listing keeps it. A boss row before the start keeps it too: the rule
    // is the pull rows' alone.
    std::vector<StepUnit> const moved{ Row(1, 2, 0, 11, 1, 0, 0, "pack"), Row(1, 3, 0, 11, 1, 0, 0, "pack") };
    PlanCheck const movedCheck = MatchPlanUnits(moved, lookup);
    PrekillSelection const passed = SelectPrekillTargets(plan, moved, movedCheck, lookup, encounterOf, 2);
    CHECK(passed.targets.empty() && passed.listedAgain.empty() && passed.later.count(10) == 1);
    ai::DungeonPlan bossFirst = PrekillLayout();
    bossFirst.steps[0].kind = ai::PlanStepKind::Boss;
    PrekillSelection const boss = SelectPrekillTargets(bossFirst, twice, twiceCheck, lookup, encounterOf, 2);
    CHECK(boss.targets.empty() && boss.kept == (std::set<std::uint32_t>{ 10 }) && boss.listedAgain.empty());
}

// The kill loop's dungeon rule (PrekillEncounterClaims): an encounter is killed or skipped whole, decided by the first
// row of it that can decide it. A row whose creature the map could not read (not loaded, already dead) decides nothing
// and must not claim it, or the living twin of a dead one is skipped and left alive.
static void PrekillClaimsAnEncounterOnlyAfterARowDecidedIt()
{
    std::uint64_t const encounter = 0x1000000000000007ull;
    PrekillEncounterClaims claims(false);
    // row 1: the first twin is dead, so it claims nothing (the loop returns before Claim) ...
    CHECK(claims.Acts(encounter));
    // ... and row 2, the living twin, still acts: it kills the encounter whole and claims it
    CHECK(claims.Acts(encounter));
    claims.Claim(encounter);
    // a third row of the encounter is now left alone
    CHECK(!claims.Acts(encounter));
    CHECK(claims.Acts(encounter + 1));   // another encounter is untouched
    CHECK(claims.Acts(0));              // trash is every row's own
    // a raid never shares an encounter: every row acts, and a claim hides nothing
    PrekillEncounterClaims raid(true);
    CHECK(raid.Acts(encounter));
    raid.Claim(encounter);
    CHECK(raid.Acts(encounter));
}

// `.tb run prekill` refuses only while a run is active in the same instance: a prekill changes only its own instance, so a
// run in another instance is no conflict (two parties on one box). A run owns the instance it was bound to at its start
// even after its leader steps out (a paused run resumes there), and the instance its leader stands in now. A run whose
// leader is out of the world cannot say where it stands, so it blocks.
static void PrekillBlocksOnlyARunInTheSameInstance()
{
    // a run bound to another instance, its leader standing nowhere near: no block (prekill in instance 1 of map 33)
    CHECK(!PrekillBlockedByRun(false, true, 2, 0, 0, 33, 1));
    // a run bound elsewhere whose leader stands in another map whose instance id matches: no block either
    CHECK(!PrekillBlockedByRun(false, true, 2, 36, 1, 33, 1));
    // the run is bound to this instance, its leader out of the dungeon (in the world, on another map): the paused run
    // still owns it
    CHECK(PrekillBlockedByRun(false, true, 1, 0, 0, 33, 1));
    CHECK(PrekillBlockedByRun(false, true, 1, 33, 1, 33, 1));
    // the run is bound elsewhere but its leader stands in this instance now
    CHECK(PrekillBlockedByRun(false, true, 2, 33, 1, 33, 1));
    // a run with no bound instance blocks only through its leader's position
    CHECK(!PrekillBlockedByRun(false, true, 0, 0, 0, 33, 1));
    // a run whose leader is out of the world blocks: its position cannot be read; an ended run never does
    CHECK(PrekillBlockedByRun(false, false, 2, 0, 0, 33, 1));
    CHECK(!PrekillBlockedByRun(true, false, 1, 0, 0, 33, 1));
    CHECK(!PrekillBlockedByRun(true, true, 1, 33, 1, 33, 1));
}

static void MakePlans(ai::DungeonPlanTable& plans)
{
    CHECK(plans.AddPlan("rfc", 389));
    ai::PlanStep move;
    move.leg = 0;
    move.seq = 1;
    move.kind = ai::PlanStepKind::Move;
    CHECK(plans.AddStep("rfc", move) == ai::PlanStepRefusal::None);
    plans.Seal();
}

static RawUnitRow Raw(char const* plan, unsigned leg, unsigned seq, unsigned idx, unsigned entry, float x, char const* role)
{
    RawUnitRow r;
    r.plan = plan;
    r.leg = leg;
    r.seq = seq;
    r.idx = idx;
    r.entry = entry;
    r.x = x;
    r.role = role;
    return r;
}

static void StageRefusesBadRows()
{
    ai::DungeonPlanTable plans;
    MakePlans(plans);
    StagedUnits staged;
    StageUnitRows({ Raw("rfc", 0, 1, 0, 11318, 1, "pack"), Raw("rfc", 0, 1, 1, 11318, 2, "patrol") }, plans, staged);
    CHECK(staged.load.read && staged.load.rows == 2 && staged.load.kept == 2 && staged.load.refused == 0 && staged.store["rfc"].size() == 2);
    // each kind of bad row is refused and counted: the reload turns ANY refused row into `swapped=no`, so a subset can never be installed
    std::vector<RawUnitRow> bad{ Raw("nope", 0, 1, 0, 1, 1, "pack"), Raw("rfc", 0, 9, 0, 1, 1, "pack"), Raw("rfc", 0, 1, 0, 1, 1, "wat"),
        Raw("rfc", 0, 1, 0, 0, 1, "pack"), Raw("rfc", 0, 1, 0, 1, std::nanf(""), "pack"), Raw("rfc", 300, 1, 0, 1, 1, "pack"), Raw("rfc", 0, 1, 0, 1, 1, "pack") };
    StageUnitRows(bad, plans, staged);
    CHECK(staged.load.rows == 7 && staged.load.refused == 6 && staged.load.kept == 1 && staged.refusals.size() == 6);
    // only the first ten refusals are named
    std::vector<RawUnitRow> many(30, Raw("nope", 0, 1, 0, 1, 1, "pack"));
    StageUnitRows(many, plans, staged);
    CHECK(staged.load.refused == 30 && staged.refusals.size() == kMaxLoggedRefusals);
}

static void UnitRowsCompare()
{
    // A reload that changes nothing installs the rows already in place: `.tb run replan` compares the staged table with the installed one row
    // for row, so an empty answer is only for exactly these rows, in the store's (leg, seq, idx) order.
    std::vector<StepUnit> rows{ Row(0, 1, 0, 11318, 1, 2, 3, "pack"), Row(0, 1, 1, 11318, 4, 5, 6, "patrol") };
    CHECK(SameUnitRows(rows, rows));
    std::vector<StepUnit> same = rows;
    CHECK(SameUnitRows(rows, same));
    // one row dropped or added
    std::vector<StepUnit> shorter{ rows[0] };
    CHECK(!SameUnitRows(rows, shorter));
    CHECK(!SameUnitRows(shorter, rows));
    // one field of one row moved: the pack would be matched elsewhere
    std::vector<StepUnit> moved = rows;
    moved[0].x = 1.5f;
    CHECK(!SameUnitRows(rows, moved));
    moved = rows;
    moved[1].role = "pack";
    CHECK(!SameUnitRows(rows, moved));
    moved = rows;
    moved[1].entry = 11317;
    CHECK(!SameUnitRows(rows, moved));
    // the order is the store's: a swap of two rows is a different table read
    std::vector<StepUnit> swapped{ rows[1], rows[0] };
    CHECK(!SameUnitRows(rows, swapped));
    // two empty lists are the same (a plan with no unit rows)
    CHECK(SameUnitRows(std::vector<StepUnit>(), std::vector<StepUnit>()));
}

static void SqlNames()
{
    std::string table;
    std::set<std::string> cols;
    CHECK(TbSqlNames::SelectNames("SELECT `plan`, `leg` FROM `ai_dungeon_step_unit`", table, cols));
    CHECK(table == "ai_dungeon_step_unit" && cols == std::set<std::string>({ "plan", "leg" }));
    // the WHERE clause's columns are named too (a plan name in quotes is not)
    CHECK(TbSqlNames::SelectNames("SELECT `source` FROM `ai_dungeon_plan` WHERE `plan` = 'a`b\\'`c' AND `map` = 3", table, cols));
    CHECK(table == "ai_dungeon_plan" && cols == std::set<std::string>({ "source", "plan", "map" }));
    CHECK(TbSqlNames::SelectNames("SELECT COUNT(*) FROM `ai_dungeon_leg_need` WHERE `plan` = 'x'", table, cols));
    CHECK(table == "ai_dungeon_leg_need" && cols == std::set<std::string>({ "plan" }));
    // the fingerprint form: literals inside the select list are not columns
    CHECK(TbSqlNames::SelectNames("SELECT COUNT(*), CAST(COALESCE(SUM(CRC32(CONCAT_WS('|', COALESCE(CONCAT('v', `plan`), 'n')))), 0) AS UNSIGNED) FROM `t`", table, cols));
    CHECK(table == "t" && cols == std::set<std::string>({ "plan" }));
    // not the single-table form: refused
    CHECK(!TbSqlNames::SelectNames("DELETE FROM `t`", table, cols));
    CHECK(!TbSqlNames::SelectNames("SELECT 1", table, cols));
    CHECK(!TbSqlNames::SelectNames("SELECT `a` FROM `t", table, cols));
}

// Run 47 (#1265): two copied rows (leg 1 seq 256 and leg 7 seq 6) list the same five units and spawns. The one-to-one
// match keeps all five with leg 1 and leaves leg 7 at 0/5; SharedSpawnsOfStep hands leg 7 the same five spawns.
static void SharedSpawnsOfRun47()
{
    Spawns spawns{ { 8892, { { 9002, 8.0f, 0.0f, 0.0f } } },
                   { 8893, { { 9003, 0.0f, 0.0f, 0.0f }, { 9004, 2.0f, 0.0f, 0.0f } } },
                   { 8894, { { 9005, 6.0f, 0.0f, 0.0f } } },
                   { 8895, { { 9006, 4.0f, 0.0f, 0.0f } } } };
    auto stepRows = [](int leg, int seq)
    {
        return std::vector<StepUnit>{ Row(leg, seq, 0, 8893, 0.0f, 0.0f, 0.0f, "pack"),
            Row(leg, seq, 1, 8893, 2.0f, 0.0f, 0.0f, "pack"),
            Row(leg, seq, 2, 8895, 4.0f, 0.0f, 0.0f, "pack"),
            Row(leg, seq, 3, 8894, 6.0f, 0.0f, 0.0f, "pack"),
            Row(leg, seq, 4, 8892, 8.0f, 0.0f, 0.0f, "pack") };
    };
    std::vector<StepUnit> rows = stepRows(1, 256);
    std::vector<StepUnit> const later = stepRows(7, 6);
    rows.insert(rows.end(), later.begin(), later.end());
    SpawnLookup const lookup = Lookup(spawns);
    PlanCheck const check = MatchPlanUnits(rows, lookup);
    int earlyMatched = 0, laterMatched = 0;
    for (UnitCheck const& u : check.units)
    {
        if (u.leg == 1 && u.seq == 256 && u.result == UnitResult::Matched)
            ++earlyMatched;
        if (u.leg == 7 && u.seq == 6 && u.result != UnitResult::Missing)
            ++laterMatched;
    }
    CHECK(earlyMatched == 5 && laterMatched == 0);
    CHECK(MatchedSpawnsOfStep(check, 7, 6).empty());
    std::vector<StepPackSpawn> const shared = SharedSpawnsOfStep(check, rows, lookup, 7, 6);
    CHECK(shared.size() == 5);
    if (shared.size() == 5)
    {
        CHECK(shared[0].spawnId == 9003 && shared[0].entry == 8893 && shared[0].role == "pack");
        CHECK(shared[1].spawnId == 9004 && shared[1].entry == 8893);
        CHECK(shared[2].spawnId == 9006 && shared[2].entry == 8895);
        CHECK(shared[3].spawnId == 9005 && shared[3].entry == 8894);
        CHECK(shared[4].spawnId == 9002 && shared[4].entry == 8892);
        for (StepPackSpawn const& sp : shared)
            CHECK(sp.ownerLeg == 1 && sp.ownerSeq == 256);
    }
    CHECK(SharedSpawnsOfStep(check, rows, lookup, 1, 256).empty());
    CHECK(SharedSpawnsOfStep(check, rows, lookup, 9, 9).empty());
}

// A prekill treats the shared spawns as the run does: a row at or after the placed start protects them by position, so a
// prekill before that start never kills the pack a zero-match later row will pull again.
static void PrekillProtectsSharedSpawns()
{
    ai::DungeonPlan plan;
    plan.name = "run47-prekill";
    plan.map = 230;
    auto add = [&plan](int leg, int seq, ai::PlanStepKind kind)
    {
        ai::PlanStep s;
        s.leg = std::uint8_t(leg);
        s.seq = std::uint16_t(seq);
        s.kind = kind;
        plan.steps.push_back(s);
    };
    add(1, 256, ai::PlanStepKind::Pull);
    add(7, 5, ai::PlanStepKind::Move);
    add(7, 6, ai::PlanStepKind::Pull);
    Spawns spawns{ { 8893, { { 9003, 0.0f, 0.0f, 0.0f }, { 9004, 2.0f, 0.0f, 0.0f } } } };
    auto rowsOf = [](int leg, int seq)
    {
        return std::vector<StepUnit>{ Row(leg, seq, 0, 8893, 0.0f, 0.0f, 0.0f, "pack"), Row(leg, seq, 1, 8893, 2.0f, 0.0f, 0.0f, "pack") };
    };
    std::vector<StepUnit> rows = rowsOf(1, 256);
    std::vector<StepUnit> const later = rowsOf(7, 6);
    rows.insert(rows.end(), later.begin(), later.end());
    SpawnLookup const lookup = Lookup(spawns);
    PlanCheck const check = MatchPlanUnits(rows, lookup);
    std::set<std::uint32_t> const protectedSpawns = PrekillProtectedSpawns(plan, rows, lookup, 1);
    for (StepPackSpawn const& sp : SharedSpawnsOfStep(check, rows, lookup, 7, 6))
        CHECK(protectedSpawns.count(sp.spawnId) == 1);
    CHECK(SharedSpawnsOfStep(check, rows, lookup, 7, 6).size() == 2);
}

// SharedSpawnsOfStep hands a step spawns only when it matched none of its own: a partly matched step shares nothing,
// an owner in a later row shares nothing, and a spawn 6 yd off (past kMatchYd) shares nothing.
static void SharedSpawnsOnlyForZeroMatchEarlierOwnedNear()
{
    // A partly matched row (Scholomance 0/33): one own unit matched, one missing unit could share an earlier spawn.
    {
        Spawns spawns{ { 1, { { 10, 0.0f, 0.0f, 0.0f }, { 20, 100.0f, 0.0f, 0.0f } } } };
        std::vector<StepUnit> rows{ Row(0, 1, 0, 1, 0.0f, 0.0f, 0.0f, "pack"),
            Row(0, 33, 0, 1, 100.0f, 0.0f, 0.0f, "pack"),
            Row(0, 33, 1, 1, 0.2f, 0.0f, 0.0f, "pack") };
        SpawnLookup const lookup = Lookup(spawns);
        PlanCheck const check = MatchPlanUnits(rows, lookup);
        CHECK(At(check, 0, 33, 0).result == UnitResult::Matched && At(check, 0, 33, 1).result == UnitResult::Missing);
        CHECK(SharedSpawnsOfStep(check, rows, lookup, 0, 33).empty());
    }
    // An owner in a later row: the later row stands nearer the spawn so it binds it, but (2,1) is not smaller than (1,1).
    {
        Spawns spawns{ { 7, { { 40, 0.0f, 0.0f, 0.0f } } } };
        std::vector<StepUnit> rows{ Row(1, 1, 0, 7, 0.1f, 0.0f, 0.0f, "pack"),
            Row(2, 1, 0, 7, 0.0f, 0.0f, 0.0f, "pack") };
        SpawnLookup const lookup = Lookup(spawns);
        PlanCheck const check = MatchPlanUnits(rows, lookup);
        CHECK(At(check, 1, 1, 0).result == UnitResult::Missing && At(check, 2, 1, 0).spawnId == 40);
        CHECK(SharedSpawnsOfStep(check, rows, lookup, 1, 1).empty());
    }
    // A spawn 6 yd off the row: Near in the check, never a shared match.
    {
        Spawns spawns{ { 9, { { 50, 0.0f, 0.0f, 0.0f } } } };
        std::vector<StepUnit> rows{ Row(1, 1, 0, 9, 0.0f, 0.0f, 0.0f, "pack"),
            Row(1, 2, 0, 9, 0.0f, 6.0f, 0.0f, "pack") };
        SpawnLookup const lookup = Lookup(spawns);
        PlanCheck const check = MatchPlanUnits(rows, lookup);
        CHECK(At(check, 1, 2, 0).result == UnitResult::Missing);
        CHECK(SharedSpawnsOfStep(check, rows, lookup, 1, 2).empty());
    }
}

// The start's zero-match event texts: names both zero-match pulls with their owners, absent for a clean plan, ignores
// pulls without unit rows, and splits a long list under the event reason cap without cutting a name.
static void ZeroMatchStartEventTexts()
{
    ai::DungeonPlan plan;
    plan.name = "start-zero-match";
    plan.map = 33;
    auto addStepTo = [](ai::DungeonPlan& p, int leg, int seq, ai::PlanStepKind kind)
    {
        ai::PlanStep s;
        s.leg = std::uint8_t(leg);
        s.seq = std::uint16_t(seq);
        s.kind = kind;
        p.steps.push_back(s);
    };
    addStepTo(plan, 1, 1, ai::PlanStepKind::Move);
    addStepTo(plan, 1, 2, ai::PlanStepKind::Move);
    addStepTo(plan, 7, 6, ai::PlanStepKind::Pull);
    addStepTo(plan, 7, 9, ai::PlanStepKind::Pull);
    addStepTo(plan, 7, 10, ai::PlanStepKind::Pull);   // no unit rows: ignored
    std::vector<StepUnit> rows{ Row(1, 1, 0, 11, 0.0f, 0.0f, 0.0f, "pack"),
        Row(1, 2, 0, 12, 100.0f, 0.0f, 0.0f, "pack"),
        Row(7, 6, 0, 11, 0.0f, 0.0f, 0.0f, "pack"),
        Row(7, 9, 0, 12, 100.0f, 0.0f, 0.0f, "pack") };
    Spawns spawns{ { 11, { { 101, 0.0f, 0.0f, 0.0f } } }, { 12, { { 102, 100.0f, 0.0f, 0.0f } } } };
    SpawnLookup const lookup = Lookup(spawns);
    PlanCheck const check = MatchPlanUnits(rows, lookup);
    std::vector<std::string> const texts = ZeroMatchEventTexts(plan, rows, check, lookup);
    CHECK(texts.size() == 1);
    if (texts.size() == 1)
        CHECK(texts[0] == "2 pulls have no spawn of their own: 2 (7/6, spawns of 1/1), 3 (7/9, spawns of 1/2)");

    // A clean plan has no event.
    ai::DungeonPlan clean;
    clean.name = "clean";
    clean.map = 33;
    ai::PlanStep pull;
    pull.leg = 1;
    pull.seq = 1;
    pull.kind = ai::PlanStepKind::Pull;
    clean.steps.push_back(pull);
    std::vector<StepUnit> const cleanRows{ Row(1, 1, 0, 11, 0.0f, 0.0f, 0.0f, "pack") };
    PlanCheck const cleanCheck = MatchPlanUnits(cleanRows, lookup);
    CHECK(ZeroMatchEventTexts(clean, cleanRows, cleanCheck, lookup).empty());

    // Scholomance has 20 zero-match pulls: split under the event reason cap, never cut a name.
    ai::DungeonPlan many;
    many.name = "many";
    many.map = 33;
    addStepTo(many, 1, 1, ai::PlanStepKind::Move);
    for (int i = 0; i < 20; ++i)
        addStepTo(many, 7, 6 + i, ai::PlanStepKind::Pull);
    Spawns manySpawns{ { 21, { { 201, 0.0f, 0.0f, 0.0f } } } };
    SpawnLookup const manyLookup = Lookup(manySpawns);
    std::vector<StepUnit> manyRows{ Row(1, 1, 0, 21, 0.0f, 0.0f, 0.0f, "pack") };
    for (int i = 0; i < 20; ++i)
        manyRows.push_back(Row(7, 6 + i, 0, 21, 0.0f, 0.0f, 0.0f, "pack"));
    PlanCheck const manyCheck = MatchPlanUnits(manyRows, manyLookup);
    std::vector<std::string> const split = ZeroMatchEventTexts(many, manyRows, manyCheck, manyLookup);
    CHECK(split.size() > 1);
    std::string all;
    for (std::string const& text : split)
    {
        CHECK(text.size() <= 400);
        all += text;
        all += "\n";
    }
    for (int i = 1; i <= 20; ++i)
        CHECK(all.find(std::to_string(i) + " (7/") != std::string::npos);
}

// Codex 4 (#1265): each unit picks within the one-to-one match, not its own nearest. Two copied same-entry rows at x=0 and x=1
// against spawns at x=0 and x=3: both spawns are bound (the one-per-unit nearest pick took x=0 twice and lost x=3).
static void SharedSpawnsAreOneToOne()
{
    Spawns spawns{ { 5, { { 70, 0.0f, 0.0f, 0.0f }, { 71, 3.0f, 0.0f, 0.0f } } } };
    auto stepRows = [](int leg, int seq)
    {
        return std::vector<StepUnit>{ Row(leg, seq, 0, 5, 0.0f, 0.0f, 0.0f, "pack"), Row(leg, seq, 1, 5, 1.0f, 0.0f, 0.0f, "pack") };
    };
    std::vector<StepUnit> rows = stepRows(1, 1);
    std::vector<StepUnit> const later = stepRows(2, 1);
    rows.insert(rows.end(), later.begin(), later.end());
    SpawnLookup const lookup = Lookup(spawns);
    PlanCheck const check = MatchPlanUnits(rows, lookup);
    CHECK(At(check, 1, 1, 0).spawnId == 70 && At(check, 1, 1, 1).spawnId == 71);
    std::vector<StepPackSpawn> const shared = SharedSpawnsOfStep(check, rows, lookup, 2, 1);
    CHECK(shared.size() == 2);
    if (shared.size() == 2)
        CHECK(shared[0].spawnId == 70 && shared[1].spawnId == 71);
    // Three units, two spawns: the third has none left (a spawn serves one unit).
    std::vector<StepUnit> three = rows;
    three.push_back(Row(2, 1, 2, 5, 1.0f, 0.0f, 0.0f, "pack"));
    PlanCheck const checkThree = MatchPlanUnits(three, lookup);
    CHECK(SharedSpawnsOfStep(checkThree, three, lookup, 2, 1).size() == 2);
    // A patrol row on the spawn a pack row of its own step already took adds no spawn of its own.
    std::vector<StepUnit> withPatrol = rows;
    withPatrol.push_back(Row(2, 1, 2, 5, 0.1f, 0.0f, 0.0f, "patrol"));
    PlanCheck const checkPatrol = MatchPlanUnits(withPatrol, lookup);
    CHECK(SharedSpawnsOfStep(checkPatrol, withPatrol, lookup, 2, 1).size() == 2);
}

// The run's binding (#1265): every zero-match pull row owns the spawns it shares, once, from the plan check. A row with its own
// match, a row with no unit rows and a boss row own nothing; the same plan and check give the same binding (it is a value taken
// at the start, never read again from a key or a scan).
static void RepullBindingOfRun47()
{
    Spawns spawns{ { 8893, { { 9003, 0.0f, 0.0f, 0.0f }, { 9004, 2.0f, 0.0f, 0.0f } } } };
    auto rowsOf = [](int leg, int seq)
    {
        return std::vector<StepUnit>{ Row(leg, seq, 0, 8893, 0.0f, 0.0f, 0.0f, "pack"), Row(leg, seq, 1, 8893, 2.0f, 0.0f, 0.0f, "pack") };
    };
    std::vector<StepUnit> rows = rowsOf(1, 256);
    for (StepUnit const& u : rowsOf(7, 6))
        rows.push_back(u);
    for (StepUnit const& u : rowsOf(8, 1))   // a boss row listing the same spawns
        rows.push_back(u);
    ai::DungeonPlan plan;
    plan.name = "binding";
    plan.map = 230;
    auto add = [&plan](int leg, int seq, ai::PlanStepKind kind)
    {
        ai::PlanStep s;
        s.leg = std::uint8_t(leg);
        s.seq = std::uint16_t(seq);
        s.kind = kind;
        plan.steps.push_back(s);
    };
    add(1, 256, ai::PlanStepKind::Pull);
    add(7, 6, ai::PlanStepKind::Pull);
    add(7, 7, ai::PlanStepKind::Pull);    // no unit rows
    add(8, 1, ai::PlanStepKind::Boss);
    SpawnLookup const lookup = Lookup(spawns);
    PlanCheck const check = MatchPlanUnits(rows, lookup);
    RepullBinding const binding = RepullBindingOfPlan(plan, rows, check, lookup);
    CHECK(binding.size() == 1 && binding.count({ 7, 6 }) == 1);
    CHECK(binding.count({ 1, 256 }) == 0 && binding.count({ 7, 7 }) == 0 && binding.count({ 8, 1 }) == 0);
    // The ordinary readers: the owner keeps its matches, the sharing row owns the same spawns, others own nothing.
    CHECK(BoundSpawnsFrom(check, &binding, 1, 256).size() == 2);
    std::vector<StepPackSpawn> const owned = BoundSpawnsFrom(check, &binding, 7, 6);
    CHECK(owned.size() == 2 && owned[0].spawnId == 9003 && owned[1].spawnId == 9004);
    CHECK(BoundSpawnsFrom(check, &binding, 8, 1).empty() && BoundSpawnsFrom(check, &binding, 7, 7).empty());
    // Key off at the start: no binding, the sharing row owns nothing (as before the feature).
    CHECK(BoundSpawnsFrom(check, nullptr, 7, 6).empty() && BoundSpawnsFrom(check, nullptr, 1, 256).size() == 2);
    RepullBinding const none;
    CHECK(BoundSpawnsFrom(check, &none, 7, 6).empty());
    CHECK(RepullRowText(owned) == "owns 2 spawns pulled by leg 1 seq 256");
    // A partly matched row (A matched, B missing) is an ordinary row with its own match: no entry.
    Spawns partSpawns{ { 5, { { 70, 0.0f, 0.0f, 0.0f }, { 71, 40.0f, 0.0f, 0.0f } } } };
    std::vector<StepUnit> partRows{ Row(1, 1, 0, 5, 0.0f, 0.0f, 0.0f, "pack"), Row(2, 1, 0, 5, 40.0f, 0.0f, 0.0f, "pack"),
        Row(2, 1, 1, 5, 0.1f, 0.0f, 0.0f, "pack") };
    SpawnLookup const partLookup = Lookup(partSpawns);
    PlanCheck const partCheck = MatchPlanUnits(partRows, partLookup);
    ai::DungeonPlan partPlan;
    partPlan.name = "partial";
    partPlan.map = 1;
    ai::PlanStep p1, p2;
    p1.leg = 1; p1.seq = 1; p1.kind = ai::PlanStepKind::Pull;
    p2.leg = 2; p2.seq = 1; p2.kind = ai::PlanStepKind::Pull;
    partPlan.steps = { p1, p2 };
    CHECK(RepullBindingOfPlan(partPlan, partRows, partCheck, partLookup).empty());
}

// A plan reload during a run (#1265): the unit rows are replaced, the run takes its binding again from the new rows. A revised
// row that now has an own spawn is no sharing row any more; the old binding kept would own spawns the row no longer lists.
static void RepullBindingAfterReload()
{
    Spawns spawns{ { 8893, { { 9003, 0.0f, 0.0f, 0.0f } } }, { 8894, { { 9010, 60.0f, 0.0f, 0.0f } } } };
    SpawnLookup const lookup = Lookup(spawns);
    ai::DungeonPlan plan;
    plan.name = "reload";
    plan.map = 230;
    for (auto const& key : { std::make_pair(1, 1), std::make_pair(7, 6) })
    {
        ai::PlanStep s;
        s.leg = std::uint8_t(key.first);
        s.seq = std::uint16_t(key.second);
        s.kind = ai::PlanStepKind::Pull;
        plan.steps.push_back(s);
    }
    std::vector<StepUnit> before{ Row(1, 1, 0, 8893, 0.0f, 0.0f, 0.0f, "pack"), Row(7, 6, 0, 8893, 0.0f, 0.0f, 0.0f, "pack") };
    PlanCheck const checkBefore = MatchPlanUnits(before, lookup);
    RepullBinding const bound = RepullBindingOfPlan(plan, before, checkBefore, lookup);
    CHECK(bound.size() == 1 && bound.count({ 7, 6 }) == 1);
    // The revised row: the copy now names the other pack's unit (its own spawn).
    std::vector<StepUnit> revised{ Row(1, 1, 0, 8893, 0.0f, 0.0f, 0.0f, "pack"), Row(7, 6, 0, 8894, 60.0f, 0.0f, 0.0f, "pack") };
    PlanCheck const checkAfter = MatchPlanUnits(revised, lookup);
    CHECK(RepullBindingOfPlan(plan, revised, checkAfter, lookup).empty());
    CHECK(BoundSpawnsFrom(checkAfter, &bound, 7, 6).size() == 1 && BoundSpawnsFrom(checkAfter, &bound, 7, 6)[0].spawnId == 9010);   // a row with its own match owns that match, never the old binding
}

// h-test5-m-1223: Bruegal Ironknuckle's pooled-out spawn 20079090 read alive (no creature, no respawn time) while the
// other member of its pool was out.
static void APooledOutSpawnIsNotAlive()
{
    CHECK(!UnloadedSpawnAlive(false, true, false));  // pooled out
    CHECK(UnloadedSpawnAlive(false, true, true));    // the pool's member out, its grid not loaded
    CHECK(UnloadedSpawnAlive(false, false, false));  // no pool: as before
    CHECK(!UnloadedSpawnAlive(true, false, false));  // waiting to respawn
    CHECK(!UnloadedSpawnAlive(true, true, true));
}

int main()
{
    APooledOutSpawnIsNotAlive();
    MatcherOrder();
    PatrolTakesAFreeSpawn();
    PatrolNeverTakesAnotherMembersSpawn();
    PatrolOfAnotherStepOrEntryDoesNotShare();
    OptionalAndTally();
    MatchedSpawnsOfAStep();
    SharedSpawnsOfRun47();
    SharedSpawnsAreOneToOne();
    RepullBindingOfRun47();
    RepullBindingAfterReload();
    PrekillProtectsSharedSpawns();
    SharedSpawnsOnlyForZeroMatchEarlierOwnedNear();
    ZeroMatchStartEventTexts();
    CacheHoldsAcrossReloadAndEviction();
    PrekillSelectsOnlyTheListedEarlierRows();
    PrekillKillsWhatAnEarlierPullListed();
    PrekillLoadsTheGridsOfItsMissingTargets();
    PrekillFindsThePoolStandInAtTheSpot();
    PrekillPicksTheDoorRowsBeforeTheStart();
    PrekillReadsTheSpawnsOfBothSides();
    PrekillKeepsAnEncounterWhole();
    PrekillLeavesRaidBossesAlive();
    PrekillStopsAtTheStartStep();
    PrekillClaimsAnEncounterOnlyAfterARowDecidedIt();
    PrekillBlocksOnlyARunInTheSameInstance();
    StageRefusesBadRows();
    UnitRowsCompare();
    SqlNames();
    std::cout << "test_forever_plan_match: ok, " << g_checks << " checks passed\n";
    return 0;
}
