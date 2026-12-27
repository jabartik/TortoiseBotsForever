#include "dungeon_run_raid_model.h"

#include <array>
#include <chrono>

using namespace raid_replay;

namespace
{
constexpr std::size_t kLegs = 6;
constexpr std::size_t kStepsPerLeg = 20;
constexpr std::size_t kSteps = kLegs * kStepsPerLeg;
constexpr std::size_t kPullsPerLeg = 5;
constexpr std::size_t kMaxPack = 8;
constexpr std::size_t kWipeStep = 60;
constexpr std::uint32_t kDoor = 900001, kChest = 900002, kItem = 900003;

enum class Case { Normal, Stragglers, Deaths, Wipe, LowMana };

struct ReplayCase
{
    Case scenario;
    const char* label;
    unsigned waitLimit;
};

// Set a case to kMeasure to print a proposed limit and preserve the output in the test runner.
constexpr unsigned kMeasure = 0;
constexpr ReplayCase kCases[] = {
    {Case::Normal, "normal route", 200},
    {Case::Stragglers, "two members 30 yards behind", 200},
    {Case::Deaths, "five deaths on different legs", 220},
    {Case::Wipe, "wipe at step 60 and walk back", 350},
    {Case::LowMana, "healers at 20 percent mana at every rest", 220},
};

struct Route
{
    DungeonPlan plan;
    std::vector<Enemy> enemies;
    std::size_t firstBoss = 0;
};

Route MakeRoute()
{
    Route route;
    float x = 0.0f;
    std::uint32_t entry = 910000;
    for (std::size_t leg = 0; leg < kLegs; ++leg)
    {
        auto const legNumber = static_cast<std::uint8_t>(leg + 1);
        route.plan.legs.push_back({legNumber, "Leg " + std::to_string(legNumber)});
        auto row = [&](PlanStepKind kind, float point) -> PlanStep&
        {
            PlanStep& s = route.plan.steps.emplace_back();
            s.kind = kind;
            s.leg = legNumber;
            s.seq = static_cast<std::uint16_t>((route.plan.steps.size() - 1) % kStepsPerLeg + 1);
            s.x = point;
            return s;
        };
        auto enemy = [&](PlanStep const& step, unsigned duration)
        {
            route.enemies.push_back({route.enemies.size() + 1, ++entry, route.plan.steps.size() - 1, step.x, duration});
            return entry;
        };
        if (leg == 1)
        {
            PlanStep& door = row(PlanStepKind::WaitObject, x);
            door.entry = kDoor;
            door.param = 1;
        }
        else if (leg == 3)
        {
            PlanStep& loot = row(PlanStepKind::Loot, x);
            loot.entry = kChest;
            loot.item = kItem;
        }
        else
            row(PlanStepKind::Move, x += 12.0f);

        for (std::size_t pull = 0; pull < kPullsPerLeg; ++pull)
        {
            row(PlanStepKind::Move, x += 12.0f);
            row(PlanStepKind::Move, x += 12.0f);
            PlanStep& pack = row(PlanStepKind::Pull, x + 18.0f);
            pack.radius = 25.0f;
            if (pull % 2 == 0)
                pack.flags = ai::kPlanFlagStandPull | ai::kPlanFlagStandPullNoWalk;
            // The first and last legs have the same pack sizes for the wait comparison.
            std::size_t const count = 3 + (leg % (kLegs - 1) + pull) % (kMaxPack - 2);
            for (std::size_t mob = 0; mob < count; ++mob)
                pack.entries.push_back(enemy(pack, 4));
        }
        row(PlanStepKind::Rest, x).flags = ai::kPlanFlagRestFull;
        row(PlanStepKind::Move, x += 12.0f);
        row(PlanStepKind::Move, x += 12.0f);
        PlanStep& boss = row(PlanStepKind::Boss, x + 18.0f);
        boss.radius = 25.0f;
        for (unsigned add = 0; add < 2; ++add)
            boss.entries.push_back(enemy(boss, 5));
        if (leg == 0)
            route.firstBoss = route.enemies.size();
        boss.entry = enemy(boss, 10);
        CHECK(route.plan.steps.size() == (leg + 1) * kStepsPerLeg);
    }
    for (PlanStep& step : route.plan.steps)
        CHECK(ai::NormalizePlanStep(step) == ai::PlanStepRefusal::None);
    return route;
}

class World : private WorldModel
{
public:
    World(Route route, std::size_t count, ReplayCase const& replay, ReplayConfig const& config)
        : WorldModel(std::move(route.plan), std::move(route.enemies), count, &config), test(replay),
        firstBoss(route.firstBoss) {}

    bool Play() try
    {
        std::cout << test.label << ", " << members.size() << " members, shipped settings" << std::endl;
        constexpr unsigned tickLimit = 4000;
        for (unsigned tick = 0; tick < tickLimit && run.state == State::Running; ++tick)
        {
            std::size_t const step = run.step;
            std::size_t const leg = step / kStepsPerLeg;
            ChangeWorld(step);
            Facts const f = Read();
            CHECK(f.total == members.size() && f.alive + f.dead == f.total && f.members.size() == f.alive);
            if (test.scenario == Case::Stragglers)
                CHECK(f.members[f.alive - 2].yd == 30.0f && f.members.back().yd == 30.0f);
            std::string const order = Tick(run, f);
            ++elapsed[leg];
            CheckRecords(f);
            if (run.state == State::Paused)
                break;
            Dispatch(order, step, f);
            if (run.step != step)
            {
                CHECK(step == finished && run.step == step + 1);
                CheckFinishedStep(step, f);
                ++finished;
            }
            if (run.state == State::Running)
                waiting[leg] += Advance();
        }
        PrintCounts();
        CHECK(run.state == State::Done && finished == kSteps);
        CHECK(std::all_of(enemies.begin(), enemies.end(), [](Enemy const& e) { return e.Dead(); }));
        CHECK(doorPassed && looted && std::all_of(gathered.begin(), gathered.end(), [](bool saw) { return saw; }));
        CHECK(test.scenario != Case::Deaths || deaths == 5);
        CHECK(test.scenario != Case::Wipe || (wiped && returned && returnWalks > 0));
        CHECK(test.scenario != Case::LowMana || (manaDrops == kLegs && restOrders >= kLegs));
        CHECK(5 * waiting.back() <= 6 * waiting.front());
        unsigned const peakWait = *std::max_element(waiting.begin(), waiting.end());
        if (test.waitLimit == kMeasure)
        {
            std::cerr << "  Set the wait limit to " << LimitFrom(peakWait) << " ticks.\n";
            return false;
        }
        CHECK(peakWait <= test.waitLimit);
        return true;
    }
    catch (ReplayFailure const&)
    {
        PrintCounts();
        return false;
    }

private:
    void ChangeWorld(std::size_t step)
    {
        PlanStep const& row = plan.steps[step];
        if (test.scenario == Case::Deaths && row.seq == 10 && row.leg != 5 && deathStep != step && Fighting())
        {
            members[members.size() - 1 - deaths].alive = false;
            deathStep = step;
            ++deaths;
        }
        if (row.kind == PlanStepKind::WaitObject && enemies[firstBoss].Dead())
            ++doorTicks;
        if (step != entered)
        {
            entered = step;
            if (row.seq == 4)
            {
                Member& healer = members[tankCount];
                healer.x = members.front().x - 42.0f;
                healer.goal.reset();
            }
            if (test.scenario == Case::LowMana && row.kind == PlanStepKind::Rest)
            {
                for (Member& m : members)
                    if (m.healer)
                        m.mana = 20;
                ++manaDrops;
            }
            if (test.scenario == Case::Wipe && step + 1 == kWipeStep)
            {
                // The wipe occurs before the boss pull, so the return can be checked without a second order to an enemy.
                for (Member& m : members)
                    m.alive = false;
                wiped = true;
            }
        }
        if (test.scenario == Case::Stragglers)
            for (auto it = members.end() - 2; it != members.end(); ++it)
                it->x = members.front().x - 30.0f;
    }

    Facts Read() const
    {
        Facts f = WorldModel::Read();
        PlanStep const& row = plan.steps[run.step];
        float const toPoint = FactStep(run)->x - f.leadX;
        f.seen = std::fabs(toPoint) <= kSeeYd;
        f.approachRead = f.approachKnown = true;
        f.approachX = f.leadX + std::clamp(toPoint, -36.0f, 36.0f);
        if (run.rescueScanWanted || run.lootStepScanWanted)
        {
            f.rescueRead = true;
            f.rescueReadX = run.rescueScanX;
            f.rescueReadGate = run.rescueScanGate;
            for (Enemy const& e : enemies)
                if (!e.Dead() && std::fabs(e.x - f.rescueReadX) <= kRescueScanYd)
                    f.rescueReach.push_back({e.entry, e.id, false, e.x, 0.0f, 0.0f, 8.0f});
        }
        f.stepFightRead = !run.stepOwnFought.empty();
        f.ownFightRead = !run.ownFightGuids.empty();
        for (Enemy const& e : enemies)
        {
            if (e.row != run.step || !e.engaged)
                continue;
            OwnUnitFact own;
            own.guid = e.id;
            own.entry = e.entry;
            own.x = e.x;
            own.hostile = own.attackable = true;
            own.health = 100 - 100 * e.age / e.duration;
            own.state = e.Dead() ? OwnUnitState::Dead : OwnUnitState::Alive;
            if (run.stepOwnFought.count(e.id))
                f.stepFightUnits.push_back(own);
            if (run.ownFightGuids.count(e.id))
                f.ownFightUnits.push_back(own);
            if (e.entry == row.entry && row.kind == PlanStepKind::Boss && e.Dead())
            {
                f.bossDeadNearSpot = true;
                f.bossCorpseGuid = e.id;
                f.bossCorpseX = e.x;
            }
        }
        if (row.kind == PlanStepKind::Boss)
            f.bossReadAlive = !f.bossDeadNearSpot;
        if (row.kind == PlanStepKind::WaitObject && f.seen)
            f.objectState = doorTicks > 1 ? 1 : 0;
        if (row.kind == PlanStepKind::Loot)
        {
            f.lootObjectAtPoint = !looted;
            f.taskReply = looted ? 1 : 0;
            f.carrierHasItem = f.partyHasItem = looted;
            if (looted)
                f.itemHolder = f.carrier;
        }
        return f;
    }

    void Dispatch(std::string const& order, std::size_t step, Facts const& f)
    {
        if (order.empty())
            return;
        orders::Parsed const p = Parse(order, step);
        if (plan.steps[step].seq == 4 && run.phase == Phase::Gather && IsGatherOrder(run, order))
            gathered[step / kStepsPerLeg] = true;
        if (p.verb == orders::Verb::Move && run.walkBack)
            ++returnWalks;
        if (DispatchCommon(p, f))
            return;
        PlanStep const& row = plan.steps[step];
        switch (p.verb)
        {
            case orders::Verb::Pull:
            case orders::Verb::Pullback:
            {
                Recipient(f.carrier);
                Enemy& e = Target(p.handle);
                CHECK(e.row == step && !e.engaged && f.dead == 0);
                if (wiped && step + 1 == kWipeStep)
                    CHECK(returned && returnWalks > 0 && std::fabs(f.leadX - plan.steps[step - 1].x) <= kArriveYd);
                if (row.flags & ai::kPlanFlagStandPull)
                {
                    CHECK(p.verb == orders::Verb::Pullback);
                    CHECK(std::fabs(f.leadX - plan.steps[step - 1].x) <= kArriveYd);
                }
                e.engaged = true;
                e.x = f.leadX;
                break;
            }
            case orders::Verb::Attack:
            {
                Member& m = Recipient(p.bot.empty() ? f.carrier : p.bot);
                Enemy& e = Target(p.handle);
                CHECK(e.Fighting());
                if (m.tank)
                    e.victim = static_cast<std::size_t>(&m - members.data());
                break;
            }
            case orders::Verb::Loot:
                Recipient(p.task.bot);
                CHECK(row.kind == PlanStepKind::Loot && p.task.spec.entry == kChest && p.task.itemId == kItem);
                CHECK(!looted && f.dead == 0);
                looted = true;
                break;
            case orders::Verb::ReviveParty:
                CHECK(f.dead > 0);
                if (wiped && !returned)
                {
                    // The raid's members release and resurrect together at the entrance.
                    for (Member& m : members)
                    {
                        m.alive = true;
                        m.x = 0.0f;
                        m.goal.reset();
                    }
                    returned = true;
                }
                break;
            default:
                std::cerr << "  Unexpected order " << order << '\n';
                CHECK(false);
        }
    }

    void CheckFinishedStep(std::size_t step, Facts const& f)
    {
        PlanStep const& row = plan.steps[step];
        CHECK(std::all_of(enemies.begin(), enemies.end(), [step](Enemy const& e) { return e.row != step || e.Dead(); }));
        if (row.kind == PlanStepKind::Move)
            CHECK(std::fabs(f.leadX - row.x) <= kArriveYd);
        if (row.kind == PlanStepKind::WaitObject)
        {
            CHECK(f.objectState == 1 && enemies[firstBoss].Dead());
            doorPassed = true;
        }
        if (row.kind == PlanStepKind::Loot)
            CHECK(looted && f.partyHasItem);
        if (row.kind == PlanStepKind::Rest && test.scenario == Case::LowMana)
            CHECK(f.minHealerManaPct >= kFullRestLines.endHealerMana);
    }

    void CheckRecords(Facts const& f)
    {
        CHECK(run.gateTrail.size() <= kGateTrailCap);
        CHECK(run.passedLeftAlive.size() <= kMaxPassedLeftAlive);
        CHECK(run.rescueAskLog.size() <= kRescueScanBudget);
        CHECK(run.fightShape.units.size() <= kFightShapeUnits);
        CHECK(run.holdSweepGuids.size() <= kHoldSweepGuidCap);
        CHECK(run.runDeathMs.size() <= TortoiseBots::RaidLayout::WipeDeadThreshold(f.total, true, kRunDeaths));
        CHECK(run.nearWipeMarks.size() <= f.nearWipeStopCount);
        CHECK(run.lastSpot.size() <= members.size() && run.diedAtMs.size() <= members.size());
        CHECK(run.passed.size() <= kMaxPack && run.pullTries.size() <= kMaxPack && run.stepFightLast.size() <= kMaxPack);
        CHECK(run.stepOwnFought.size() <= kMaxPack && run.ownFightGuids.size() <= kMaxPack);
        CHECK(run.notCleared.empty() && run.unreachable.empty() && run.missing.empty());

        // The host drains these event queues every tick.
        TakeRunEvents(run);
        TakeLinkedEvents(run);
        TakeWipeReturnRefusals(run);
        CHECK(run.runEvents.empty() && run.linkedEvents.empty() && run.wipeReturnRefusals.empty());

        // These records are limited here by the bosses and items in the fixture.
        bossRecords = std::max(bossRecords, run.bossStepsDown.size());
        corpseRecords = std::max(corpseRecords, run.corpses.size());
        itemRecords = std::max(itemRecords, run.heldItems.size());
        CHECK(bossRecords <= kLegs && corpseRecords <= kLegs && itemRecords <= 1);
    }

    void PrintCounts() const
    {
        for (std::size_t leg = 0; leg < kLegs; ++leg)
            std::cout << "  Leg " << leg + 1 << ": " << elapsed[leg] << " elapsed, "
                      << waiting[leg] << " waiting ticks\n";
        std::cout << "  Peak retained boss steps " << bossRecords << ", boss corpses " << corpseRecords
                  << ", held items " << itemRecords << '\n'
                  << "  Finished " << finished << " steps. ";
        if (run.state == State::Paused)
            std::cout << "Paused at step " << run.step + 1 << ": ";
        std::cout << run.note << std::endl;
    }

    ReplayCase const& test;
    std::size_t const firstBoss;
    std::size_t entered = kSteps, deathStep = kSteps, finished = 0;
    std::size_t bossRecords = 0, corpseRecords = 0, itemRecords = 0;
    unsigned deaths = 0, manaDrops = 0, returnWalks = 0, doorTicks = 0;
    std::array<unsigned, kLegs> elapsed{}, waiting{};
    std::array<bool, kLegs> gathered{};
    bool doorPassed = false, looted = false, wiped = false, returned = false;
};
} // namespace

int main() try
{
    auto const start = std::chrono::steady_clock::now();
    ReplayConfig const shipped = ShippedConfig();
    bool passed = true;
    for (std::size_t size : {20u, 40u})
        for (ReplayCase const& replay : kCases)
            if (!World(MakeRoute(), size, replay, shipped).Play())
                passed = false;
    auto const elapsed = std::chrono::steady_clock::now() - start;
    std::cout << "Long raid replays took " << std::chrono::duration<double>(elapsed).count() << " seconds\n";
    CHECK(elapsed < std::chrono::seconds(20));
    return passed ? 0 : 1;
}
catch (ReplayFailure const&)
{
    return 1;
}
