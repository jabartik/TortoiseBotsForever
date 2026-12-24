// The boss plan's pure rules (forever/src/host/TbBossPlanPure.h): the stored text, which order wins, the target, the crowd control and
// the tank's spot. Build and run from the module root:
//   g++ -std=c++17 -O1 -Wall -Wextra -I. -Iforever/src -Iai forever/tools/test_boss_plan.cpp -o /tmp/x && /tmp/x
#include "host/TbBossPlanPure.h"

#include <cstdio>

using namespace TortoiseBots::bossplan;
namespace cc = ai::CcPermissions;

static int checks = 0, failures = 0;
#define CHECK(condition) do { ++checks; if (!(condition)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, #condition); } } while (0)

static Candidate Unit(std::uint32_t entry, bool boss, float distance, int priority = kNoPriority)
{
    Candidate c;
    c.entry = entry;
    c.boss = boss;
    c.attackable = true;
    c.distance = distance;
    c.priority = priority;
    return c;
}

static Plan With(KillOrder kill, std::vector<std::uint32_t> order = {})
{
    Plan plan;
    plan.kill = kill;
    plan.order = std::move(order);
    return plan;
}

static void StoredText()
{
    Plan plan = ParsePlan("kill=adds;aoe=none;fear=never;cc=never;spot=1.50,-2.25,3.00");
    CHECK(plan.kill == KillOrder::AddsFirst && plan.noAoe && plan.noFear && plan.noCc);
    CHECK(plan.spot.set && plan.spot.x == 1.5f && plan.spot.y == -2.25f && plan.spot.z == 3.0f);
    CHECK(PlanText(plan) == "kill=adds;aoe=none;fear=never;cc=never;spot=1.50,-2.25,3.00");
    CHECK(PlanText(ParsePlan("kill=custom;order=636,639")) == "kill=custom;order=636,639");
    CHECK(ParsePlan("").Empty() && PlanText(Plan()).empty());
    // Unknown parts are skipped, the known ones stay.
    Plan const newer = ParsePlan("dance=polka;kill=boss;aoe=some;fear;=;;cc=never");
    CHECK(newer.kill == KillOrder::BossFirst && !newer.noAoe && !newer.noFear && newer.noCc);
    CHECK(ParsePlan("kill=sideways").Empty());
    CHECK(ParsePlan("kill=custom").Empty() && ParsePlan("kill=custom;order=x,0,-3").Empty());
    CHECK(ParsePlan("kill=adds;order=1,2").order.empty());
    CHECK((ParsePlan("order=5,x,5,7;kill=custom").order == std::vector<std::uint32_t>{ 5, 7 }));
    CHECK(!ParsePlan("spot=1,2").spot.set && !ParsePlan("spot=1,2,nan").spot.set && !ParsePlan("spot=1,2,9e9").spot.set);
    CHECK(!ParsePlan("spot=1,2,").spot.set && !ParsePlan("spot=1,2,3x").spot.set);
    std::string longOrder = "kill=custom;order=1";
    for (int i = 2; i < 40; ++i)
        longOrder += "," + std::to_string(i);
    CHECK(ParsePlan(longOrder).order.size() == kMaxOrderEntries);
    // The longest plan fits the column.
    Plan longest = With(KillOrder::Custom);
    for (std::uint32_t i = 0; i < kMaxOrderEntries; ++i)
        longest.order.push_back(999999000 + i);
    longest.noAoe = longest.noFear = longest.noCc = true;
    longest.spot = { true, -19999.99f, -19999.99f, -19999.99f };
    CHECK(PlanText(longest).size() < 255);
}

// Putting each setting back to its default by itself leaves the others; the last one leaves an empty plan, which is no plan.
static void Resets()
{
    Plan plan = ParsePlan("kill=custom;order=3,4;aoe=none;fear=never;cc=never;spot=1,2,3");
    plan.kill = KillOrder::Default;
    CHECK(PlanText(plan) == "aoe=none;fear=never;cc=never;spot=1.00,2.00,3.00" && !plan.Empty());
    plan.noAoe = false;
    CHECK(PlanText(plan) == "fear=never;cc=never;spot=1.00,2.00,3.00" && !plan.Empty());
    plan.noFear = false;
    CHECK(PlanText(plan) == "cc=never;spot=1.00,2.00,3.00" && !plan.Empty());
    plan.noCc = false;
    CHECK(PlanText(plan) == "spot=1.00,2.00,3.00" && !plan.Empty());
    plan.spot = Spot();
    CHECK(PlanText(plan).empty() && plan.Empty());
}

static void Precedence()
{
    TargetFacts all;
    all.hardRule = all.playerAttack = all.playerMark = all.planKillOrder = all.runOrder = true;
    CHECK(DecideTargetSource(all) == TargetSource::HardRule);
    all.hardRule = false;
    CHECK(DecideTargetSource(all) == TargetSource::PlayerOrder);
    all.playerAttack = false;
    CHECK(DecideTargetSource(all) == TargetSource::PlayerOrder);
    all.markYieldsToTank = true;    // the skull gives way to the tank's fight, and the plan is next
    CHECK(DecideTargetSource(all) == TargetSource::Plan);
    all.playerMark = all.markYieldsToTank = false;
    CHECK(DecideTargetSource(all) == TargetSource::Plan);
    all.planKillOrder = false;
    CHECK(DecideTargetSource(all) == TargetSource::RunOrder);
    all.runOrder = false;
    CHECK(DecideTargetSource(all) == TargetSource::Default);
    TargetFacts order;
    order.playerAttack = order.markYieldsToTank = order.playerMark = order.planKillOrder = true;
    CHECK(DecideTargetSource(order) == TargetSource::PlayerOrder);
}

static void Targets()
{
    Candidate const boss = Unit(639, true, 5.0f);
    std::vector<Candidate> fight = { boss, Unit(636, false, 20.0f, 1), Unit(700, false, 10.0f) };
    CHECK(PickPlanTarget(Plan(), fight) == -1);
    CHECK(PickPlanTarget(With(KillOrder::BossFirst), fight) == 0);
    CHECK(PickPlanTarget(With(KillOrder::AddsFirst), fight) == 1);      // the default rows' priority orders the adds
    CHECK(PickPlanTarget(With(KillOrder::AddsFirst), { boss }) == -1);  // no add up: the default pick, which is the boss's tank

    // An add that cannot be taken now, for each reason, leaves the next one.
    for (int reason = 0; reason < 3; ++reason)
    {
        std::vector<Candidate> held = fight;
        held[1].attackable = reason != 0;
        held[1].crowdControlled = reason == 1;
        held[1].distance = reason == 2 ? kAddRangeYd + 1.0f : 20.0f;
        CHECK(PickPlanTarget(With(KillOrder::AddsFirst), held) == 2);
    }
    // A boss that cannot be attacked leaves the default pick instead of an idle bot.
    std::vector<Candidate> hidden = fight;
    hidden[0].attackable = false;
    CHECK(PickPlanTarget(With(KillOrder::BossFirst), hidden) == -1);
    hidden[0].attackable = true;
    hidden[0].distance = kBossRangeYd + 1.0f;
    CHECK(PickPlanTarget(With(KillOrder::BossFirst), hidden) == -1);

    // Custom: the player's order, the boss at its own place, an unlisted add after the listed ones.
    std::vector<Candidate> adds = { boss, Unit(11, false, 5.0f, 1), Unit(12, false, 30.0f, 2), Unit(13, false, 1.0f) };
    CHECK(PickPlanTarget(With(KillOrder::Custom, { 12, 11, 639 }), adds) == 2);
    CHECK(PickPlanTarget(With(KillOrder::Custom, { 11, 12, 639 }), adds) == 1);
    CHECK(PickPlanTarget(With(KillOrder::Custom, { 639, 12 }), adds) == 0);
    CHECK(PickPlanTarget(With(KillOrder::Custom, { 12, 639, 11 }), { boss, adds[1], adds[3] }) == 0);
    CHECK(PickPlanTarget(With(KillOrder::Custom, { 12 }), { boss, adds[3] }) == 1);
    CHECK(PickPlanTarget(With(KillOrder::Custom, { 12 }), { boss }) == 0);

    // Same rank: the one on a healer, then the bot's own target, then the nearer one.
    std::vector<Candidate> same = { Unit(5, false, 9.0f), Unit(5, false, 3.0f), Unit(5, false, 20.0f), Unit(5, false, 30.0f) };
    CHECK(PickPlanTarget(With(KillOrder::AddsFirst), same) == 1);
    same[2].current = true;
    CHECK(PickPlanTarget(With(KillOrder::AddsFirst), same) == 2);
    same[3].onHealer = true;
    CHECK(PickPlanTarget(With(KillOrder::AddsFirst), same) == 3);
}

static void CrowdControl()
{
    Plan plan;
    CHECK(PlanDeniedCc(plan, false) == 0);
    plan.noFear = true;
    CHECK(PlanDeniedCc(plan, false) == cc::kFear);
    plan.noCc = true;
    CHECK(PlanDeniedCc(plan, false) == cc::kAll);
    plan.noFear = false;
    CHECK((PlanDeniedCc(plan, false) & cc::kFear) == 0 && (PlanDeniedCc(plan, false) & cc::kSheep) != 0);
    CHECK(PlanDeniedCc(plan, true) == 0);
}

static void Fights()
{
    CHECK(FightKey(533, 16063) == 16064 && FightKey(533, 16064) == 16064 && MultiFightOf(533, 16062));
    for (MapBoss const& boss : kMoreBosses)
        CHECK(boss.map != 0 && boss.entry != 0);
    // ForeverCore 0.1.44 gave the raid stand-ins their live ids: old and new ids are the same fight under the same key.
    CHECK(FightKey(3052, 259905) == 8387023 && FightKey(3052, 259906) == 8387023 && FightKey(3052, 8387024) == 8387023);
    CHECK(FightKey(2981, 250082) == 8387011 && FightKey(2981, 250085) == 8387011 && FightKey(2981, 8387013) == 8387011);
    CHECK(FightKey(2981, 250081) == 263564 && FightKey(2981, 250080) == 263564 && FightKey(2981, 261790) == 263564);
    // Sylvestris and Stormwraith are one fight with alternating protection (the core's own script): no kill order.
    CHECK(MultiFightOf(2981, 250071) && FightKey(2981, 250071) == 257638 && FightKey(2981, 8387004) == 257638);
    // A plan stored under a renumbered boss moves to the live id, on a core that has the new creature and not the old one.
    auto live = [](std::uint32_t entry) { return entry < 8387000; };
    auto standIns = [](std::uint32_t entry) { return entry >= 8387000; };
    CHECK(CurrentKey(3052, 8387025, live) == 259911 && CurrentKey(3052, 8387026, live) == 259912);
    CHECK(CurrentKey(3052, 8387025, standIns) == 8387025 && CurrentKey(3052, 259911, live) == 259911);
    CHECK(CurrentKey(2981, 8387015, live) == 250079 && CurrentKey(3052, 8387027, live) == 259913);
    CHECK(CurrentKey(2981, 8387004, live) == 257638 && CurrentKey(36, 639, live) == 639);
    // A stored row goes where the fight looks it up, on either core: a fight member's own row under the fight's key.
    for (std::uint32_t stored : { 257638u, 8387004u, 250071u })
        CHECK(CurrentKey(2981, stored, live) == FightKey(2981, stored) && CurrentKey(2981, stored, standIns) == 257638);
    CHECK(CurrentKey(3052, 8387024, standIns) == 8387023 && CurrentKey(3052, 8387025, standIns) == FightKey(3052, 8387025));
    CHECK(CurrentKey(3052, 8387023, live) == 8387023);      // the pair keeps its first id as the key
    CHECK(FightKey(36, 639) == 639 && !MultiFightOf(36, 639) && !MultiFightOf(533, 0) && !MultiFightOf(36, 16063));
}

// Stored plans against the two cores: the older one has the stand-ins, the newer one the live ids.
static void CarryingOver()
{
    auto live = [](std::uint32_t entry) { return entry < 8387000; };
    auto standIns = [](std::uint32_t entry) { return entry >= 8387000; };
    Plan own;
    own.noAoe = true;
    Plan stormwraith;
    stormwraith.noFear = true;

    // Both Sylvestris and Stormwraith rows: one fight, and the row already under its key wins, on either core.
    std::map<std::uint32_t, Plan> const both = { { 257638, own }, { 8387004, stormwraith } };
    for (Carried const& carried : { CarryOver(2981, both, standIns), CarryOver(2981, both, live) })
    {
        CHECK(carried.plans.size() == 1 && carried.plans.at(257638).noAoe && !carried.plans.at(257638).noFear);
        CHECK(carried.write.empty() && carried.drop == std::vector<std::uint32_t>{ 8387004 });
    }
    // Stormwraith's alone, under the old or the live id, moves to where the fight looks.
    for (std::uint32_t stored : { 8387004u, 250071u })
    {
        Carried const alone = CarryOver(2981, { { stored, stormwraith } }, live);
        CHECK(alone.plans.at(FightKey(2981, 250071)).noFear && alone.write == std::vector<std::uint32_t>{ 257638 });
        CHECK(alone.drop == std::vector<std::uint32_t>{ stored });
    }

    // A renumbered boss in a saved custom order keeps its place among the adds.
    Plan custom;
    custom.kill = KillOrder::Custom;
    custom.order = { 11, 8387025, 12 };
    Carried const moved = CarryOver(3052, { { 8387025, custom } }, live);
    CHECK(moved.plans.at(259911).order == (std::vector<std::uint32_t>{ 11, 259911, 12 }));
    CHECK(moved.write == std::vector<std::uint32_t>{ 259911 } && moved.drop == std::vector<std::uint32_t>{ 8387025 });
    CHECK(PickPlanTarget(moved.plans.at(259911), { Unit(12, false, 5.0f), Unit(259911, true, 5.0f) }) == 1);
    CHECK(CarryOver(3052, { { 8387025, custom } }, standIns).plans.at(8387025).order == custom.order);
    // Already under today's key with an old id in its order: the same row is written again, and only once.
    Carried const inPlace = CarryOver(3052, { { 259911, custom } }, live);
    CHECK(inPlace.write == std::vector<std::uint32_t>{ 259911 } && inPlace.drop.empty());
    Carried const again = CarryOver(3052, inPlace.plans, live);
    CHECK(again.write.empty() && again.drop.empty());
}

static void Spots()
{
    SpotRequest request;
    request.insideInstance = request.walkable = true;
    CHECK(JudgeSpot(request) == SpotRefusal::None);
    request.walkable = false;
    CHECK(JudgeSpot(request) == SpotRefusal::NoRoute);
    request.walkable = true;
    request.hazard = true;
    CHECK(JudgeSpot(request) == SpotRefusal::Hazard);
    request.insideInstance = false;
    CHECK(JudgeSpot(request) == SpotRefusal::NotInside);
    request.rowsPlaceTank = true;
    CHECK(JudgeSpot(request) == SpotRefusal::RowsPlaceTank);
}

static void TankWalk()
{
    SpotState state;
    SpotFacts facts;
    facts.boss = 7;
    facts.bossOnBot = facts.bossInMelee = true;
    facts.toSpot = 30.0f;
    facts.bossOnBot = false;
    CHECK(StepTankSpot(state, facts, 1000) == SpotStep::Yield);     // another tank holds it
    facts.bossOnBot = true;
    facts.survival = true;
    CHECK(StepTankSpot(state, facts, 1100) == SpotStep::Yield);     // out of the blast first
    facts.survival = false;
    CHECK(StepTankSpot(state, facts, 1200) == SpotStep::Walk);
    facts.toSpot = 4.0f;
    CHECK(StepTankSpot(state, facts, 2000) == SpotStep::Walk);      // all the way
    facts.toSpot = 1.0f;
    facts.bossInMelee = false;
    CHECK(StepTankSpot(state, facts, 2500) == SpotStep::Wait);
    facts.bossInMelee = true;
    CHECK(StepTankSpot(state, facts, 3000) == SpotStep::Yield);     // the boss came: fight here
    facts.toSpot = 5.0f;
    CHECK(StepTankSpot(state, facts, 3500) == SpotStep::Yield);     // a few steps are no reason to walk
    facts.toSpot = 8.0f;
    CHECK(StepTankSpot(state, facts, 4000) == SpotStep::Walk);
    // A boss that stands and casts: the tank goes back to it, and tries again later.
    facts.toSpot = 1.0f;
    facts.bossInMelee = false;
    CHECK(StepTankSpot(state, facts, 5000) == SpotStep::Wait);
    CHECK(StepTankSpot(state, facts, 5000 + kSpotWaitMs - 1) == SpotStep::Wait);
    CHECK(StepTankSpot(state, facts, 5000 + kSpotWaitMs) == SpotStep::Yield);
    facts.toSpot = 25.0f;
    CHECK(StepTankSpot(state, facts, 12000) == SpotStep::Yield);
    CHECK(StepTankSpot(state, facts, 5000 + kSpotWaitMs + kSpotRetryMs) == SpotStep::Walk);
    // The second time it stays away the tank stops trying for this fight.
    SpotState caster;
    SpotFacts away = facts;
    std::uint32_t now = 1000;
    for (int turn = 0; turn < kSpotTries; ++turn)
    {
        away.toSpot = 25.0f;
        CHECK(StepTankSpot(caster, away, now) == SpotStep::Walk);
        away.toSpot = 1.0f;
        CHECK(StepTankSpot(caster, away, now + 10) == SpotStep::Wait);
        CHECK(StepTankSpot(caster, away, now + 10 + kSpotWaitMs) == SpotStep::Yield);
        now += 10 + kSpotWaitMs + kSpotRetryMs;
    }
    away.toSpot = 25.0f;
    CHECK(StepTankSpot(caster, away, now) == SpotStep::Yield && StepTankSpot(caster, away, now + 10 * kSpotRetryMs) == SpotStep::Yield);
    away.planVersion = 3;
    CHECK(StepTankSpot(caster, away, now) == SpotStep::Walk);
    // A walk that ended a little short is good enough; one still under way goes on to the spot.
    SpotState shortWalk;
    SpotFacts near = facts;
    CHECK(StepTankSpot(shortWalk, near, 100) == SpotStep::Walk);
    near.toSpot = 2.5f;
    CHECK(StepTankSpot(shortWalk, near, 200) == SpotStep::Walk);
    near.standing = near.bossInMelee = true;
    CHECK(StepTankSpot(shortWalk, near, 300) == SpotStep::Yield && !shortWalk.walking);
    // A stuck walk ends, and a changed plan starts over at once.
    CHECK(StepTankSpot(state, facts, 5000 + kSpotWaitMs + kSpotRetryMs + kSpotWalkMs + 1) == SpotStep::Yield);
    facts.planVersion = 2;
    CHECK(StepTankSpot(state, facts, 5000 + kSpotWaitMs + kSpotRetryMs + kSpotWalkMs + 50) == SpotStep::Walk);
}

int main()
{
    StoredText();
    Resets();
    Precedence();
    Targets();
    CrowdControl();
    Fights();
    CarryingOver();
    Spots();
    TankWalk();
    std::printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "ok", checks, failures);
    return failures ? 1 : 0;
}
