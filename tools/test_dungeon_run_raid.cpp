// Standalone route replay for DungeonRun::Tick. The map is a line and one tick is one simulated second.
#include "dungeon_run_raid_model.h"

#include <array>

using namespace raid_replay;

namespace
{
enum Row : std::size_t { FirstWalk, Rest, Stand, StandPull, PlainPull, Boss, Loot, Exit };
enum class Case { Normal, Stragglers, PullDeaths, BossTankDeaths, LowMana };

struct TickLimits
{
    unsigned waitingLimit, elapsedLimit;
};

// An unmeasured case fails so the test runner preserves its timing output.
constexpr TickLimits kMeasure{0, 0};
struct ReplayCase
{
    Case scenario;
    std::size_t size;
    const char* label;
    TickLimits policyLimits, shippedLimits;
};

constexpr ReplayCase kCases[] = {
    {Case::Normal, 5, "normal route", {15, 55}, {15, 55}},
    {Case::Normal, 20, "normal route", {15, 55}, {15, 55}},
    {Case::Normal, 40, "normal route", {15, 55}, {15, 55}},
    {Case::Stragglers, 40, "three behind, one never arrives", {26, 66}, {26, 66}},
    {Case::PullDeaths, 40, "four dead after a pull, two healers alive", {21, 61}, {21, 61}},
    {Case::BossTankDeaths, 40, "two tanks dead at the boss", {18, 58}, {18, 58}},
    {Case::LowMana, 40, "healers at 20 percent mana before rest", {23, 64}, {23, 64}},
};

constexpr std::uint32_t kStandEntry = 101;
constexpr std::uint32_t kPlainEntry = 102;
constexpr std::uint32_t kBossEntry = 103;
constexpr std::uint32_t kAddEntry = 104;
constexpr std::uint32_t kChestEntry = 105;
constexpr float kStandX = 36.0f;

DungeonPlan Route()
{
    DungeonPlan plan;
    plan.steps.resize(Exit + 1);
    auto row = [&](Row index, PlanStepKind kind, float x) -> PlanStep&
    {
        PlanStep& s = plan.steps[index];
        s.kind = kind;
        s.seq = index + 1;
        s.x = x;
        return s;
    };
    row(FirstWalk, PlanStepKind::Move, 24.0f);
    row(Rest, PlanStepKind::Rest, 24.0f).flags = ai::kPlanFlagRestFull;
    row(Stand, PlanStepKind::Move, kStandX);
    PlanStep& standPull = row(StandPull, PlanStepKind::Pull, 54.0f);
    standPull.entries = {kStandEntry};
    standPull.flags = ai::kPlanFlagStandPull | ai::kPlanFlagStandPullNoWalk;
    row(PlainPull, PlanStepKind::Pull, 60.0f).entries = {kPlainEntry};
    PlanStep& boss = row(Boss, PlanStepKind::Boss, 62.0f);
    boss.entry = kBossEntry;
    boss.entries = {kAddEntry};
    row(Loot, PlanStepKind::Loot, kStandX).entry = kChestEntry;
    row(Exit, PlanStepKind::Move, 60.0f);
    for (PlanStep& s : plan.steps)
        CHECK(ai::NormalizePlanStep(s) == ai::PlanStepRefusal::None);
    return plan;
}

class World : private WorldModel
{
public:
    World(std::size_t count, Case scenario, ReplayConfig const* config)
        : WorldModel(Route(), {
            {1, kStandEntry, StandPull, 54.0f, 5},
            {2, kPlainEntry, PlainPull, 60.0f, 6},
            {3, kBossEntry, Boss, 62.0f, 14},
            {4, kAddEntry, Boss, 62.0f, 5, 0, 0, false, true},
            {5, kAddEntry, Boss, 62.0f, 8, 0, 0, false, true},
            {6, kAddEntry, Boss, 62.0f, 11, 0, 0, false, true},
        }, count, config), test(scenario) {}

    bool Play(ReplayCase const& replay) try
    {
        std::string const label = std::string(replay.label) + ", " + std::to_string(members.size()) +
            " members, " + (shipped ? "shipped settings" : "policy defaults");
        std::cout << label << std::endl;
        constexpr unsigned kLimit = 180;
        unsigned ticks = 0, elapsed = 0, waiting = 0;
        while (run.state == State::Running && ticks < kLimit)
        {
            ChangeWorld();
            Facts const f = Read();
            std::size_t const step = run.step;
            std::string const order = Tick(run, f);
            ++ticks;
            CHECK(f.total == members.size() && f.alive + f.dead == f.total && f.members.size() == f.alive);
            sawRegroup = sawRegroup || run.regroup;
            CHECK(run.autoRegroups == 0);
            if (step == Rest && run.step != step && test == Case::LowMana)
                CHECK(f.minHealerManaPct >= kFullRestLines.endHealerMana);
            Dispatch(order, step, f);
            if (run.state == State::Running)
            {
                waiting += Advance();
                ++elapsed;
            }
        }
        std::cout << "  " << elapsed << " elapsed ticks, " << waiting
                  << " waiting ticks outside lead movement and combat. " << run.note << std::endl;
        CHECK(run.state == State::Done && run.step == plan.steps.size());
        CHECK(pulls[0] == 1 && pulls[1] == 1 && pulls[2] == 1);
        CHECK(std::all_of(enemies.begin(), enemies.end(), [](Enemy const& e) { return e.Dead(); }));
        CHECK(looted && std::fabs(members.front().x - plan.steps[Exit].x) <= kArriveYd);
        CHECK(sawRegroup == (test == Case::PullDeaths || test == Case::BossTankDeaths));
        CHECK(test == Case::Normal || injected);
        if (members.size() > 5)
            CHECK((bossAddOrders > 0) == !shipped);
        if (test == Case::Stragglers)
            CHECK(members.back().stuck && std::fabs(members.back().x - members.front().x) > 60.0f);
        if (test == Case::LowMana)
            CHECK(restOrders > 0);

        TickLimits const limits = shipped ? replay.shippedLimits : replay.policyLimits;
        if (limits.waitingLimit == kMeasure.waitingLimit || limits.elapsedLimit == kMeasure.elapsedLimit)
        {
            std::cerr << label << ": timing bounds missing. Measured waiting " << waiting << ", elapsed " << elapsed
                      << " ticks. Set bounds to {" << LimitFrom(waiting) << ", " << LimitFrom(elapsed) << "}.\n";
            return false;
        }
        if (waiting > limits.waitingLimit || elapsed > limits.elapsedLimit)
        {
            std::cerr << label << ": waiting " << waiting << " ticks (bound " << limits.waitingLimit
                      << "), elapsed " << elapsed << " ticks (bound " << limits.elapsedLimit << ").\n";
            return false;
        }
        return true;
    }
    catch (ReplayFailure const&)
    {
        std::cerr << "  Replay failed at tick " << run.tickNo << ", current row "
                  << std::min(run.step + 1, plan.steps.size()) << ". " << run.note << '\n';
        return false;
    }

private:
    void ChangeWorld()
    {
        if (injected)
            return;
        if (test == Case::Stragglers && run.step == StandPull)
        {
            for (auto it = members.end() - 3; it != members.end(); ++it)
                it->x = members.front().x - 60.0f;
            members.back().stuck = true;
        }
        else if (test == Case::PullDeaths && enemies[1].Dead())
        {
            for (std::size_t i : {tankCount, tankCount + 1, members.size() - 2, members.size() - 1})
                members[i].alive = false;
        }
        else if (test == Case::BossTankDeaths && enemies[2].age == 2)
        {
            members[1].alive = members[2].alive = false;
        }
        else if (test == Case::LowMana && run.step == Rest)
        {
            for (Member& m : members)
                if (m.healer)
                    m.mana = 20;
        }
        else
            return;
        injected = true;
    }

    Facts Read() const
    {
        Facts f = WorldModel::Read();
        if (run.step == Boss)
        {
            f.bossReadAlive = !enemies[2].Dead();
            f.bossDeadNearSpot = enemies[2].Dead();
        }
        if (run.step == Loot)
        {
            f.lootObjectAtPoint = !looted;
            f.taskReply = looted ? 1 : 0;
        }
        return f;
    }

    bool Present(Member const& m) const override
    {
        // One of the two members who caught up is absent for one boss-fight read.
        return test != Case::Stragglers || &m != &members[members.size() - 2] || enemies[2].age != 1;
    }

    void Dispatch(const std::string& order, std::size_t step, Facts const& f)
    {
        CHECK(run.ghostRescues.empty());
        if (order.empty())
            return;
        orders::Parsed const p = Parse(order, step);
        if (DispatchCommon(p, f))
            return;

        switch (p.verb)
        {
            case orders::Verb::Pull:
            case orders::Verb::Pullback:
            {
                Recipient(f.carrier);
                Enemy& e = Target(p.handle);
                CHECK(e.row == step && e.entry != kAddEntry && f.dead == 0);
                if (step == StandPull)
                {
                    CHECK(p.verb == orders::Verb::Pullback && std::fabs(f.leadX - kStandX) <= kArriveYd);
                    if (test == Case::Stragglers)
                        CHECK(f.maxMemberYd >= 60.0f);
                }
                if (test == Case::LowMana)
                    CHECK(f.minHealerManaPct >= kFullRestLines.endHealerMana);
                ++pulls[step - StandPull];
                for (Enemy& foe : enemies)
                    if (foe.row == step)
                    {
                        foe.engaged = true;
                        foe.x = f.leadX;
                        foe.victim = foe.entry == kAddEntry ? tankCount : 0;
                    }
                break;
            }
            case orders::Verb::Attack:
            {
                Member& m = Recipient(p.bot.empty() ? f.carrier : p.bot);
                Enemy& e = Target(p.handle);
                CHECK(e.Fighting());
                if (m.tank)
                    e.victim = static_cast<std::size_t>(&m - members.data());
                if (e.entry == kAddEntry && m.tank && m.id != f.carrier)
                    ++bossAddOrders;
                break;
            }
            case orders::Verb::Loot:
                Recipient(p.task.bot);
                CHECK(step == Loot && p.task.spec.entry == kChestEntry && !looted && enemies[2].Dead() && f.dead == 0);
                looted = true;
                break;
            default:
                std::cerr << "  unexpected order " << order << " at row " << step + 1 << '\n';
                CHECK(false);
        }
    }

    Case test;
    std::array<unsigned, 3> pulls{};
    unsigned bossAddOrders = 0;
    bool injected = false, sawRegroup = false, looted = false;
};

bool ReplayAll(ReplayConfig const* config)
{
    bool passed = true;
    for (ReplayCase const& replay : kCases)
    {
        try
        {
            if (!World(replay.size, replay.scenario, config).Play(replay))
                passed = false;
        }
        catch (ReplayFailure const&)
        {
            passed = false;
        }
    }
    return passed;
}
} // namespace

int main() try
{
    bool const policyPassed = ReplayAll(nullptr);
    ReplayConfig const shipped = ShippedConfig();
    bool const shippedPassed = ReplayAll(&shipped);
    return policyPassed && shippedPassed ? 0 : 1;
}
catch (ReplayFailure const&)
{
    return 1;
}
