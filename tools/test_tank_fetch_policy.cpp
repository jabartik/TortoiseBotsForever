#include "../forever/src/host/run/TbRunFactsPure.h"
#include "../forever/src/host/run/TbRunOrdersPure.h"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace TortoiseBots::DungeonRun;
using ai::ApproachPoint;
namespace facts = TortoiseBots::run::facts;
namespace orders = TortoiseBots::run::orders;

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " << #x << '\n'; std::exit(1); } } while (false)

static const ApproachPoint stand{821.0f, -261.8f, -48.6f};
static const ApproachPoint corner{810.2f, -267.8f, -39.6f};
static const ApproachPoint upper{799.9f, -280.1f, -42.8f};

static bool SamePoint(const ApproachPoint& a, const ApproachPoint& b)
{
    return ai::PlanDistance(a.x, a.y, a.z, b.x, b.y, b.z) < 0.001f;
}

static void RampCases()
{
    std::vector<ApproachPoint> const ramp{stand, corner, upper};
    struct Case
    {
        bool seeCorner;
        bool seeUpper;
        float maxYd;
        const ApproachPoint* expected;
    };
    for (const Case& row : {Case{true, true, 45.0f, &corner}, Case{false, true, 45.0f, &upper},
             Case{false, true, 30.0f, nullptr}, Case{false, false, 45.0f, nullptr}})
    {
        std::vector<ApproachPoint> path;
        float length = 0.0f;
        bool const found = facts::TankFetchPrefix(ramp, row.maxYd, [&](const ApproachPoint& sample)
        {
            return (row.seeCorner && SamePoint(sample, corner)) || (row.seeUpper && SamePoint(sample, upper));
        }, path, length);
        CHECK(found == (row.expected != nullptr));
        if (!found)
            continue;
        CHECK(SamePoint(path.back(), *row.expected));
        CHECK(length > 0.0f && length <= row.maxYd);
        CHECK(!orders::BodyWalkRoutePackVeto(path, {}, kBodyPullIdleMarginYd));
        std::vector<orders::BodyWalkPack> const living{{815.6f, -264.8f, -44.1f, 1.0f, false}};
        CHECK(orders::BodyWalkRoutePackVeto(path, living, kBodyPullIdleMarginYd));
        TankFetchRoute route;
        route.out = path;
        route.home = {stand, {827.0f, -258.0f, -48.6f}};
        auto const back = ReverseTankFetchPath(route, path.back());
        CHECK(back.size() == path.size() + 1);
        CHECK(SamePoint(back.front(), path.back()));
        CHECK(SamePoint(back[back.size() - 2], stand));
        CHECK(SamePoint(back.back(), route.home.back()));
        CHECK(path.size() != 3 || SamePoint(back[1], corner));
    }
}

static void FightPointCases()
{
    RunTuning tuning = Tuning();
    tuning.tankFetchPath = true;
    SetTuning(tuning);
    ApproachPoint const fight{827.0f, -258.0f, -48.6f};
    ai::DungeonPlan plan;
    plan.steps.resize(3);
    plan.steps[0].kind = plan.steps[1].kind = ai::PlanStepKind::Move;
    plan.steps[2].kind = ai::PlanStepKind::Pull;
    plan.steps[2].flags = ai::kPlanFlagStandPull | ai::kPlanFlagStandPullNoWalk |
        ai::kPlanFlagStandPullFightBack | ai::kPlanFlagStandPullBody;
    plan.steps[0].x = fight.x;
    plan.steps[0].y = fight.y;
    plan.steps[0].z = fight.z;
    plan.steps[1].x = stand.x;
    plan.steps[1].y = stand.y;
    plan.steps[1].z = stand.z;
    Run run;
    run.state = State::Running;
    run.plan = &plan;
    run.step = 2;
    CHECK(StandPullBody(run, plan.steps[2]));
    Facts f;
    f.seen = f.leadAlive = f.leadIsTank = true;
    f.total = f.alive = 1;
    f.leadX = stand.x;
    f.leadY = stand.y;
    f.leadZ = stand.z;
    f.tankFetchBlocked = true;
    std::string order;
    CHECK(TankFetchTick(run, f, 1000, order) && order.empty() && !TankFetchActive(run));

    f.tankFetchBlocked = false;
    f.tankFetchPlain = 1;
    Run fallback = run;
    CHECK(!TankFetchTick(fallback, f, 1000, order));
    CHECK(fallback.state == State::Running && !fallback.standPullNoWalkAsked && fallback.bodyPullGuid == 1);
    CHECK(fallback.tankFetch.plain && !TankFetchCanRead(fallback, f));

    f.tankFetchPlain = 0;
    f.tankFetchRoute = {1, {stand, corner, upper}, {stand, {fight.x + 0.5f, fight.y, fight.z}}, 32.0f, fight};
    CHECK(TankFetchTick(run, f, 1000, order) && order == "tank-fetch-walk");
    CHECK(run.runEvents.size() == 1 && run.runEvents.front().why.find("32") != std::string::npos);

    Run shooting = run;
    Facts shot = f;
    shot.leadX = upper.x;
    shot.leadY = upper.y;
    shot.leadZ = upper.z;
    shot.leadShotYd = 30.0f;
    CHECK(TankFetchTick(shooting, shot, 1000, order) && order == "tank-fetch-shot");
    order.clear();
    shot.tankFetchAutoRepeat = true;
    CHECK(TankFetchTick(shooting, shot, 1000, order) && order.empty() && !shooting.tankFetch.returning);
    shot.tankFetchAutoRepeat = false;
    CHECK(TankFetchTick(shooting, shot, 1000, order) && order == "tank-fetch-walk" && shooting.tankFetch.returning);

    for (int emergency = 0; emergency < 3; ++emergency)
    {
        Run recalled = run;
        Facts trouble = shot;
        trouble.anyInCombat = emergency == 0;
        trouble.dead = emergency == 1 ? 1 : 0;
        if (emergency == 0)
            trouble.partyAttackers.emplace_back().guid = 2;
        if (emergency == 2)
            trouble.players.emplace_back().alive = false;
        order.clear();
        CHECK(TankFetchTick(recalled, trouble, 1000, order) && order == "tank-fetch-walk");
        CHECK(recalled.tankFetch.returning && !recalled.tankFetch.shot);
        trouble.leadX = fight.x;
        trouble.leadY = fight.y;
        trouble.leadZ = fight.z;
        order.clear();
        CHECK(!TankFetchTick(recalled, trouble, 1000, order) && order.empty());
        CHECK(!TankFetchActive(recalled) && !recalled.bodyPullGuid);
    }

    Run interruptedShot = run;
    Facts casting = shot;
    casting.leadCasting = casting.anyInCombat = true;
    interruptedShot.tankFetch.shot = true;
    CHECK(TankFetchTick(interruptedShot, casting, 1000, order) && order == "tank-fetch-walk");
    CHECK(interruptedShot.tankFetch.interrupted && interruptedShot.tankFetch.returning);

    f.anyInCombat = true;
    f.leadX = corner.x;
    f.leadY = corner.y;
    f.leadZ = corner.z;
    order.clear();
    auto& enemy = f.engagedUnits.emplace_back();
    enemy.guid = 1;
    enemy.hostile = enemy.attackable = enemy.victimLead = true;
    CHECK(TankFetchTick(run, f, 1000, order) && order == "tank-fetch-walk");
    CHECK(run.tankFetch.returning && SamePoint(run.tankFetch.walk.back(), f.tankFetchRoute.home.back()));

    f.leadX = fight.x;
    f.leadY = fight.y;
    f.leadZ = fight.z;
    enemy.x = fight.x + 13.0f;
    enemy.y = fight.y;
    enemy.z = fight.z;
    order.clear();
    CHECK(TankFetchTick(run, f, 1000, order) && order.empty() && TankFetchActive(run));
    enemy.x = fight.x + 12.0f;
    CHECK(!TankFetchTick(run, f, 1000, order) && run.standLeashArrived);
    CHECK(!TankFetchActive(run));
    SetTuning(RunTuning{});
}

static void FailedReturnCases()
{
    RunTuning const saved = Tuning();
    RunTuning tuning = saved;
    tuning.tankFetchPath = true;
    SetTuning(tuning);
    Run run;
    run.state = State::Running;
    run.tankFetch.route = {1, {stand, corner, upper}, {stand}, 32.0f, stand};
    Facts f;
    f.leadAlive = f.anyInCombat = f.leadHasAttacker = true;
    f.leadX = corner.x;
    f.leadY = corner.y;
    f.leadZ = corner.z;
    auto const checkReleased = [](const Run& failed, const char* why)
    {
        CHECK(failed.state == State::Paused && failed.note.find(why) != std::string::npos);
        CHECK(!TankFetchActive(failed) && !failed.tankFetch.route.target);
    };
    std::string order;

    Run rooted = run;
    CHECK(TankFetchTick(rooted, f, 1000, order) && order == "tank-fetch-walk" && rooted.tankFetch.returning);
    OrderRefused(rooted, order, "The bot cannot walk the checked path.", &f);
    checkReleased(rooted, "return walk was refused");

    Run knockedOff = run;
    Facts displaced = f;
    displaced.leadZ += 6.0f;
    order.clear();
    CHECK(TankFetchTick(knockedOff, displaced, 1000, order) && order.empty());
    checkReleased(knockedOff, "off its return path");

    Run ranged = run;
    CHECK(TankFetchTick(ranged, f, 1000, order) && order == "tank-fetch-walk");
    f.leadX = stand.x;
    f.leadY = stand.y;
    f.leadZ = stand.z;
    auto& enemy = f.engagedUnits.emplace_back();
    enemy.guid = 1;
    enemy.hostile = enemy.attackable = enemy.victimLead = true;
    enemy.x = stand.x + 13.0f;
    enemy.y = stand.y;
    enemy.z = stand.z;
    order.clear();
    CHECK(TankFetchTick(ranged, f, kBodyPullWalkMs - 1, order) && order.empty() && TankFetchActive(ranged));
    CHECK(TankFetchTick(ranged, f, 1, order) && order.empty());
    checkReleased(ranged, "enemy did not reach the fight point");

    Run paused = run;
    PausePlayer(paused, "paused by player");
    checkReleased(paused, "paused by player");

    EndRunEarly(run, "stopped");
    CHECK(run.state == State::Done && !TankFetchActive(run) && !run.tankFetch.route.target);
    SetTuning(saved);
}

static std::string Decision(Run& run, const Facts& facts)
{
    std::ostringstream bytes;
    for (int tick = 0; tick < 4; ++tick)
    {
        bytes << Tick(run, facts) << '\n' << run.note << '\n' << int(run.state) << ' ' << int(run.phase) << ' '
              << run.bodyScanGuid << ' ' << run.bodyWalkGuid << ' ' << run.standPullNoWalkAsked << '\n';
        for (const auto& event : run.runEvents)
            bytes << event.name << ' ' << event.why << '\n';
        run.runEvents.clear();
    }
    return bytes.str();
}

static void ShippedDecisions()
{
    std::ifstream rows("tools/fixtures/tank_fetch_body_rows.tsv");
    CHECK(rows);
    std::string name;
    unsigned leg, seq;
    std::size_t tested = 0;
    while (rows >> name >> leg >> seq)
    {
        ai::DungeonPlan plan;
        plan.steps.resize(3);
        auto& fight = plan.steps[0];
        auto& fire = plan.steps[1];
        auto& pull = plan.steps[2];
        fight.kind = fire.kind = ai::PlanStepKind::Move;
        pull.kind = ai::PlanStepKind::Pull;
        fight.leg = fire.leg = pull.leg = leg;
        rows >> pull.flags >> pull.param >> pull.entry >> pull.radius;
        for (auto& step : plan.steps)
            rows >> step.x >> step.y >> step.z;
        CHECK(rows);
        CHECK(pull.flags & ai::kPlanFlagStandPullBody);
        Run oldRun;
        oldRun.state = State::Running;
        oldRun.plan = &plan;
        oldRun.step = 2;
        Facts f;
        f.seen = f.leadAlive = f.leadIsTank = f.pullStand = true;
        f.leadShotYd = 35.0f;
        f.carrier = "tank";
        f.total = f.alive = 1;
        f.leadX = fire.x;
        f.leadY = fire.y;
        f.leadZ = fire.z;
        auto& u = f.units.emplace_back();
        u.guid = 1;
        u.entry = pull.entry;
        u.hostile = u.attackable = u.losStandKnown = true;
        u.x = pull.x;
        u.y = pull.y;
        u.z = pull.z;
        u.distLead = ai::PlanDistance(u.x, u.y, u.z, fire.x, fire.y, fire.z);
        unsigned const shippedFlags = pull.flags;
        for (unsigned flags : {shippedFlags, shippedFlags | ai::kPlanFlagStandPull})
        {
            pull.flags = flags;
            for (bool stepOff : {false, true})
            {
                u.stepOffKnown = stepOff;
                u.stepOffX = fire.x + 4.0f;
                u.stepOffY = fire.y;
                u.stepOffZ = fire.z;
                Run legacy = oldRun;
                Run keyOff = oldRun;
                std::string const expected = Decision(legacy, f);
                Facts withFetch = f;
                withFetch.tankFetchRoute = {1, {stand, corner}, {stand, upper}, 16.0f, upper};
                withFetch.tankFetchPlain = 1;
                withFetch.tankFetchBlocked = true;
                CHECK(Decision(keyOff, withFetch) == expected);
            }
        }
        ++tested;
    }
    CHECK(tested > 0 && rows.eof());
}

int main()
{
    RunTuning const saved = Tuning();
    SetTuning(RunTuning{});
    RampCases();
    FightPointCases();
    FailedReturnCases();
    ShippedDecisions();
    SetTuning(saved);
    std::cout << "Tank fetch route and disabled decisions passed\n";
}
