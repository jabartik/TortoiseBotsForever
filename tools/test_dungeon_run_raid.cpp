// Standalone route replay for DungeonRun::Tick. The map is a line and one tick is one simulated second.
#include "../runtime/DungeonRunPolicy.h"
#include "../forever/src/host/run/TbRunFactsPure.h"
#include "../forever/src/host/run/TbRunOrdersPure.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <optional>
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
namespace fx = TortoiseBots::run::facts;
namespace orders = TortoiseBots::run::orders;

namespace
{
enum Row : std::size_t { FirstWalk, Rest, Stand, StandPull, PlainPull, Boss, Loot, Exit };
enum class Case { Normal, Stragglers, PullDeaths, BossTankDeaths, LowMana };

constexpr std::uint32_t kStandEntry = 101;
constexpr std::uint32_t kPlainEntry = 102;
constexpr std::uint32_t kBossEntry = 103;
constexpr std::uint32_t kAddEntry = 104;
constexpr std::uint32_t kChestEntry = 105;
constexpr float kStandX = 36.0f;
constexpr float kWalkPerTick = 6.0f;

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

struct Member
{
    std::string id;
    float x = 0.0f;
    std::optional<float> goal;
    std::uint32_t mana = 100;
    bool tank = false, healer = false, alive = true, stuck = false, drinking = false;
};

struct Enemy
{
    std::uint64_t id;
    std::uint32_t entry;
    Row row;
    float x;
    unsigned duration;
    unsigned age = 0;
    std::size_t victim = 0;
    bool engaged = false;

    bool Dead() const { return age == duration; }
    bool Fighting() const { return engaged && !Dead(); }
};

class World
{
public:
    World(std::size_t count, Case scenario) : run(Start(&plan)), test(scenario), members(count),
        tankCount(count == 5 ? 1 : count == 20 ? 3 : 4)
    {
        std::size_t const healerCount = count == 5 ? 1 : 4;
        for (std::size_t i = 0; i < count; ++i)
        {
            members[i].id = "member" + std::to_string(i);
            members[i].tank = i < tankCount;
            members[i].healer = i >= tankCount && i < tankCount + healerCount;
        }
    }

    void Play(const char* label)
    {
        std::cout << members.size() << " members, " << label << std::endl;
        constexpr unsigned kLimit = 180;
        unsigned ticks = 0, elapsed = 0, waiting = 0;
        while (run.state == State::Running && ticks < kLimit)
        {
            ChangeWorld();
            Facts const f = Read();
            std::size_t const step = run.step;
            std::string const order = Tick(run, f);
            ++ticks;
            sawRegroup = sawRegroup || run.regroup;
            CHECK(run.autoRegroups == 0);
            if (step == Rest && run.step != step && test == Case::LowMana)
                CHECK(f.minHealerManaPct >= kFullRestLines.endHealerMana);
            Dispatch(order, step, f);
            if (run.state == State::Running)
            {
                bool const fighting = Fighting();
                float const leadX = members.front().x;
                Advance();
                ++elapsed;
                if (!fighting && members.front().x == leadX)
                    ++waiting;
            }
        }
        std::cout << "  " << elapsed * kTickMs << " ms total, " << waiting * kTickMs
                  << " ms outside lead movement and combat. " << run.note << std::endl;
        CHECK(run.state == State::Done && run.step == plan.steps.size());
        CHECK(pulls[0] == 1 && pulls[1] == 1 && pulls[2] == 1);
        CHECK(std::all_of(enemies.begin(), enemies.end(), [](Enemy const& e) { return e.Dead(); }));
        CHECK(looted && std::fabs(members.front().x - plan.steps[Exit].x) <= kArriveYd);
        CHECK(sawRegroup == (test == Case::PullDeaths || test == Case::BossTankDeaths));
        CHECK(test == Case::Normal || injected);
        if (members.size() > 5)
            CHECK(bossAddOrders > 0);
        if (test == Case::Stragglers)
            CHECK(members.back().stuck && std::fabs(members.back().x - members.front().x) > 60.0f);
        if (test == Case::LowMana)
            CHECK(restOrders > 0);
    }

private:
    bool Fighting() const
    {
        return std::any_of(enemies.begin(), enemies.end(), [](Enemy const& e) { return e.Fighting(); });
    }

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
        Facts f;
        Member const& lead = members.front();
        f.leadX = lead.x;
        f.leadAlive = lead.alive;
        f.leadIsTank = true;
        f.leadStaying = !lead.goal || lead.x == *lead.goal;
        f.leadMoving = !f.leadStaying;
        f.leadShotYd = 30.0f;
        f.carrier = lead.id;
        f.anchorPathRead = f.anchorReachable = true;
        f.anchorPathYd = std::fabs(run.anchorX - lead.x);
        f.seen = std::fabs(plan.steps[run.step].x - lead.x) <= kSeeYd;
        f.holdUnitsRead = true;
        f.engagedRead = true;

        bool const fighting = Fighting();
        std::vector<fx::PartyEntry> party;
        party.reserve(members.size());
        for (Member const& m : members)
        {
            fx::PartyEntry e;
            e.name = m.id;
            e.present = Present(m);
            e.alive = m.alive;
            e.isLead = &m == &lead;
            e.tank = m.tank;
            e.healer = m.healer;
            e.dps = !m.tank && !m.healer;
            e.usesMana = e.canResurrect = m.healer;
            e.manaPct = m.mana;
            e.eating = m.drinking;
            e.fact.name = m.id;
            e.fact.x = m.x;
            e.fact.yd = std::fabs(m.x - lead.x);
            e.fact.core = m.tank || m.healer;
            e.fact.tank = m.tank;
            e.fact.healer = m.healer;
            e.fact.manaPct = m.mana;
            e.fact.resting = m.drinking;
            e.inCombat = e.fact.inCombat = fighting && e.fact.yd <= kGuardYd;
            party.push_back(e);
        }
        fx::RollUpParty(f, party);
        if (members.size() > 5)
        {
            fx::RollUpRaid(f, party, fx::Config{});
            // Enable the same policy-only boss guard as RaidBossGuardFacts.
            f.raid.bossRules = true;
            for (std::size_t i = 1; i < tankCount; ++i)
                if (party[i].present && members[i].alive && party[i].fact.yd <= kGuardYd)
                    f.raid.offTanksAlive.push_back(members[i].id);
            f.raid.bossOffTanksAlive = f.raid.offTanksAlive;
        }

        for (Enemy const& e : enemies)
        {
            if (e.Dead())
                continue;
            UnitFact u;
            u.guid = e.id;
            u.entry = e.entry;
            u.x = e.x;
            u.distLead = std::fabs(e.x - lead.x);
            u.losLead = true;
            u.health = 100 - 100 * e.age / e.duration;
            u.maxHealth = 100;
            if (e.Fighting())
            {
                Member const& victim = Victim(e);
                u.engaged = u.hitsParty = u.reachesTarget = u.hitting = u.partyHits = true;
                u.victimName = victim.id;
                u.victimTank = victim.tank;
                u.victimHealer = victim.healer;
                f.engagedUnits.push_back(u);
                f.partyAttackers.push_back(u);
                if (&victim == &lead && !f.leadHasAttacker)
                {
                    f.leadHasAttacker = true;
                    f.leadAttacker = u;
                }
            }
            if (run.step == e.row && (e.entry != kAddEntry || e.engaged))
                f.units.push_back(u);
        }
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

    Member const& Victim(Enemy const& e) const
    {
        if (members[e.victim].alive)
            return members[e.victim];
        return *std::find_if(members.begin(), members.end(), [](Member const& m) { return m.alive && m.healer; });
    }

    Member& Recipient(const std::string& id)
    {
        auto const it = std::find_if(members.begin(), members.end(), [&](Member const& m) { return m.id == id; });
        CHECK(it != members.end() && Present(*it) && it->alive);
        return *it;
    }

    bool Present(Member const& m) const
    {
        // One of the two members who caught up is absent for one boss-fight read.
        return test != Case::Stragglers || &m != &members[members.size() - 2] || enemies[2].age != 1;
    }

    Enemy& Target(std::uint64_t id)
    {
        auto const it = std::find_if(enemies.begin(), enemies.end(), [&](Enemy const& e) { return e.id == id; });
        CHECK(it != enemies.end() && !it->Dead());
        return *it;
    }

    void Dispatch(const std::string& order, std::size_t step, Facts const& f)
    {
        // Tick has one order slot. A group order can reach each living member once.
        CHECK(run.ghostRescues.empty());
        if (order.empty())
            return;
        CHECK(order.find_first_of("\r\n;") == std::string::npos);
        orders::Parsed p;
        std::string code, message;
        bool const parsed = orders::ParseOrder(order, p, code, message);
        if (!parsed)
            std::cerr << "  invalid order " << order << " at row " << step + 1 << '\n';
        CHECK(parsed);
        auto group = [&](auto act)
        {
            std::size_t recipients = 0;
            for (Member& m : members)
                if (Present(m) && m.alive)
                {
                    act(m);
                    ++recipients;
                }
            CHECK(recipients == f.alive && recipients <= TortoiseBots::RaidLayout::kMaxMembers);
        };

        switch (p.verb)
        {
            case orders::Verb::Move:
                Recipient(f.carrier).goal = p.x;
                group([&](Member& m)
                {
                    if (m.id != f.carrier)
                        m.goal.reset();
                });
                break;
            case orders::Verb::Walk:
                Recipient(p.bot).goal = p.x;
                break;
            case orders::Verb::Follow:
                group([](Member& m) { m.goal.reset(); });
                break;
            case orders::Verb::Summon:
                Recipient(p.bot).goal.reset();
                break;
            case orders::Verb::Rest:
                ++restOrders;
                group([](Member& m) { m.drinking = m.healer && m.mana < 100; });
                break;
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
            case orders::Verb::Focus:
                Target(p.handle);
                break;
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

    void Advance()
    {
        for (Member& m : members)
            if (m.alive && !m.stuck)
            {
                float const goal = m.goal.value_or(members.front().x);
                m.x += std::clamp(goal - m.x, -kWalkPerTick, kWalkPerTick);
                if (m.drinking)
                {
                    m.mana = std::min(100u, m.mana + 10);
                    m.drinking = m.mana < 100;
                }
            }
        if (Fighting())
        {
            for (Enemy& e : enemies)
                if (e.Fighting())
                    ++e.age;
        }
        else if (std::any_of(members.begin(), members.end(), [](Member const& m) { return !m.alive; }))
        {
            // Each living healer can finish one resurrection every three quiet seconds.
            if (++raiseTicks % 3 == 0)
                for (Member const& healer : members)
                    if (healer.alive && healer.healer)
                    {
                        auto const dead = std::find_if(members.begin(), members.end(),
                            [](Member const& m) { return !m.alive; });
                        if (dead != members.end())
                            dead->alive = true;
                    }
        }
    }

    DungeonPlan plan = Route();
    Run run;
    Case test;
    std::vector<Member> members;
    std::size_t tankCount;
    std::array<Enemy, 6> enemies{{
        {1, kStandEntry, StandPull, 54.0f, 5}, {2, kPlainEntry, PlainPull, 60.0f, 6},
        {3, kBossEntry, Boss, 62.0f, 14}, {4, kAddEntry, Boss, 62.0f, 5},
        {5, kAddEntry, Boss, 62.0f, 8}, {6, kAddEntry, Boss, 62.0f, 11},
    }};
    std::array<unsigned, 3> pulls{};
    unsigned restOrders = 0, bossAddOrders = 0, raiseTicks = 0;
    bool injected = false, sawRegroup = false, looted = false;
};
} // namespace

int main()
{
    // FightStepEnd and TaskStep clear the fights and loot, and NextStep finishes after the last walk.
    for (std::size_t size : {5u, 20u, 40u})
        World(size, Case::Normal).Play("normal route");

    // PartyGathered accepts 37 of 40 with every core member near. StandPullMembersOut bounds the wait at the stand.
    World(40, Case::Stragglers).Play("three behind, one never arrives");

    // WipeLevel allows four deaths with half the healers alive. WaitForFallen holds the route for their recovery.
    World(40, Case::PullDeaths).Play("four dead after a pull, two healers alive");

    // WipeLevel allows two dead tanks while other tanks stand. RaidGuardTick uses the living off-tanks during the fight.
    World(40, Case::BossTankDeaths).Play("two tanks dead at the boss");

    // NeedsRest and Rested make a full rest wait for the healer mana line before the route goes on.
    World(40, Case::LowMana).Play("healers at 20 percent mana before rest");
}
