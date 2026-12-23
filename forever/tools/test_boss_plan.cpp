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
    CHECK(CurrentKey(3052, 8387025, live).key == 259911 && CurrentKey(3052, 8387026, live).key == 259912);
    CHECK(CurrentKey(3052, 8387025, standIns).key == 8387025 && CurrentKey(3052, 8387025, standIns).rank == 0);
    CHECK(CurrentKey(3052, 259911, live).key == 259911 && CurrentKey(3052, 259911, live).rank == 0);
    CHECK(CurrentKey(2981, 8387015, live).key == 250079 && CurrentKey(3052, 8387027, live).key == 259913);
    // Stormwraith alone and the pair name one fight: the pair's own row wins, then a live id, then a stand-in.
    CHECK(CurrentKey(2981, 257638, live).rank < CurrentKey(2981, 250071, live).rank);
    CHECK(CurrentKey(2981, 250071, live).rank < CurrentKey(2981, 8387004, live).rank);
    CHECK(CurrentKey(2981, 8387004, live).key == 257638 && CurrentKey(36, 639, live).key == 639);
    CHECK(FightKey(36, 639) == 639 && !MultiFightOf(36, 639) && !MultiFightOf(533, 0) && !MultiFightOf(36, 16063));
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
    Spots();
    TankWalk();
    std::printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "ok", checks, failures);
    return failures ? 1 : 0;
}
