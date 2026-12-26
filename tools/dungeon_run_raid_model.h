#pragma once

#include "../runtime/DungeonRunPolicy.h"
#include "../ai/playerbot/policy/combat/AutoCcPolicy.h"
#include "../forever/src/host/run/TbRunFactsPure.h"
#include "../forever/src/host/run/TbRunOrdersPure.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        throw raid_replay::ReplayFailure{}; \
    } \
} while (0)

namespace raid_replay
{
using namespace TortoiseBots::DungeonRun;
using ai::DungeonPlan;
using ai::PlanStep;
using ai::PlanStepKind;
namespace fx = TortoiseBots::run::facts;
namespace orders = TortoiseBots::run::orders;

struct ReplayFailure {};

constexpr float kWalkPerTick = 6.0f;

struct ReplayConfig
{
    fx::Config facts;
    bool autoCcSet;
};

inline ReplayConfig ShippedConfig()
{
    // RunTuning's defaults already match the shipped templates for this route.
    std::unordered_map<std::string, std::string> values;
    for (const char* path : {"forever/conf/tortoisebots.conf.dist", "forever/conf/aiplayerbot.conf.dist"})
    {
        std::ifstream file(path);
        if (!file)
            std::cerr << "Cannot open " << path << '\n';
        CHECK(file);
        for (std::string line; std::getline(file, line); )
        {
            line = line.substr(0, line.find('#'));
            std::size_t const equal = line.find('=');
            std::string key;
            if (equal != std::string::npos && (std::istringstream(line.substr(0, equal)) >> key))
                values[key] = line.substr(equal + 1);
        }
    }
    auto read = [&](auto& value, std::string const& key)
    {
        auto const it = values.find(key);
        if (it != values.end())
        {
            std::istringstream field(it->second);
            std::string extra;
            if ((field >> value) && !(field >> extra))
                return;
        }
        std::cerr << "Missing or invalid shipped setting " << key << '\n';
        throw ReplayFailure{};
    };
    auto readRun = [&](auto& value, const char* suffix)
    {
        read(value, std::string("AiPlayerbot.DungeonRun") + suffix);
    };

    ReplayConfig config{};
    fx::Config& c = config.facts;
    read(c.restCapExtend, "TortoiseBots.Run.RestCapExtend");
    read(c.questSteps, "TortoiseBots.Run.QuestSteps");
    read(c.lootAheadOnDeath, "TortoiseBots.Run.LootAheadOnDeath");
    read(c.wipeReturnOwnStand, "TortoiseBots.Run.WipeReturnOwnStand");
    read(c.lootAheadInCombat, "TortoiseBots.Run.LootAheadInCombat");
    read(c.standPullShotAbortYd, "TortoiseBots.Run.StandPullShotAbortYd");
    read(c.moveReachYd, "AiPlayerbot.ReactDistance");
    read(c.followYd, "AiPlayerbot.RaidFollowDistance");
    readRun(c.linkedDeath, "LinkedDeath");
    readRun(c.fightForward, "FightForward");
    readRun(c.lightRest, "LightRest");
    readRun(c.reviveRouteReturn, "ReviveRouteReturn");
    readRun(c.routeReturnStallSec, "RouteReturnStallSec");
    readRun(c.routeReturnFarYd, "RouteReturnFarYd");
    readRun(c.routeReturnFightCeilingSec, "RouteReturnFightCeilingSec");
    readRun(c.walkBackAfterWonFight, "WalkBackAfterWonFight");
    readRun(c.retreatAt2Dead, "RetreatAt2Dead");
    readRun(c.losPull, "LosPull");
    readRun(c.packClearMarginYd, "PackClearMarginYd");
    readRun(c.packClearRepulls, "PackClearRepulls");
    readRun(c.nearWipeStop, "NearWipeStop");
    readRun(c.nearWipeStopMinutes, "NearWipeStopMinutes");
    readRun(c.nearWipeStopParty, "NearWipeStopParty");
    readRun(c.stragglerPull, "StragglerPull");
    readRun(c.respawnNest, "RespawnNest");
    readRun(c.pullStand, "PullStand");
    readRun(c.standClearance, "StandClearance");
    readRun(c.standDiscipline, "StandDiscipline");
    readRun(c.standPullLosPause, "StandPullLosPause");
    readRun(c.standPullLeash, "StandPullLeash");
    readRun(c.standPullPlainFallback, "StandPullPlainFallback");
    readRun(c.walkBackRescue, "WalkBackRescue");
    readRun(c.aggroEstimate, "AggroEstimate");
    readRun(c.aggroCeiling, "AggroCeiling");
    readRun(c.aggroWalkRing, "AggroWalkRing");
    readRun(c.stallGuards, "StallGuards");
    readRun(c.resumeLiveGate, "ResumeLiveGate");
    config.autoCcSet = values.count("AiPlayerbot.DungeonRunAutoCc") != 0;
    c.autoCc = true;
    if (config.autoCcSet)
        readRun(c.autoCc, "AutoCc");
    readRun(c.autoCcAbove, "AutoCcAbove");
    readRun(c.lowKillFirstPct, "LowKillFirstPct");
    readRun(c.autoCcRisky, "AutoCcRisky");
    readRun(c.swim, "Swim");
    readRun(c.pullHealerMana, "PullHealerMana");
    readRun(c.pullHealerManaAfterDeath, "PullHealerManaAfterDeath");
    readRun(c.pullHealerWaitSec, "PullHealerWaitSec");
    readRun(c.pullHealerFloor, "PullHealerFloor");
    readRun(c.fightWalkerWaitSec, "FightWalkerWaitSec");
    readRun(c.returnWalkBackYd, "ReturnWalkBackYd");
    readRun(c.returnWalkBackIdleSec, "ReturnWalkBackIdleSec");
    readRun(c.returnWalkBackTries, "ReturnWalkBackTries");
    return config;
}

inline unsigned LimitFrom(unsigned ticks)
{
    return std::max(ticks + 3, (115 * ticks + 99) / 100);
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
    std::size_t row;
    float x;
    unsigned duration;
    unsigned age = 0;
    std::size_t victim = 0;
    bool engaged = false;
    bool hiddenUntilEngaged = false;

    bool Dead() const { return age == duration; }
    bool Fighting() const { return engaged && !Dead(); }
};

class WorldModel
{
protected:
    WorldModel(DungeonPlan route, std::vector<Enemy> foes, std::size_t count, ReplayConfig const* config)
        : plan(std::move(route)), run(Start(&plan)), shipped(config), members(count),
        tankCount(count == 5 ? 1 : count == 20 ? 3 : 4), enemies(std::move(foes))
    {
        std::size_t const healerCount = count == 5 ? 1 : 4;
        for (std::size_t i = 0; i < count; ++i)
        {
            members[i].id = "member" + std::to_string(i);
            members[i].tank = i < tankCount;
            members[i].healer = i >= tankCount && i < tankCount + healerCount;
        }
    }

    bool Fighting() const
    {
        return std::any_of(enemies.begin(), enemies.end(), [](Enemy const& e) { return e.Fighting(); });
    }

    Facts Read() const
    {
        Facts f;
        // These runs are already bound as parties or raids by the fixture.
        bool const raid = members.size() > 5;
        if (shipped)
        {
            fx::ApplyConfig(f, shipped->facts);
            f.autoCc = ai::autocc::AutoCcKeyOn(f.autoCc, shipped->autoCcSet, true, raid);
            f.autoCcRisky = f.autoCc && shipped->facts.autoCcRisky;
            f.lowKillFirstPct = fx::LowKillFirstPct(f.lowKillFirstPct, raid);
        }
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
            if (shipped)
                e.fact.healerSight = e.isLead || raid || e.healer;
            e.inCombat = e.fact.inCombat = fighting && e.fact.yd <= kGuardYd;
            party.push_back(e);
        }
        fx::RollUpParty(f, party);
        if (raid)
        {
            fx::RollUpRaid(f, party, shipped ? shipped->facts : fx::Config{});
            if (!shipped)
            {
                // Enable the same policy-only boss guard as RaidBossGuardFacts.
                f.raid.bossRules = true;
                for (std::size_t i = 1; i < tankCount; ++i)
                    if (party[i].present && members[i].alive && party[i].fact.yd <= kGuardYd)
                        f.raid.offTanksAlive.push_back(members[i].id);
                f.raid.bossOffTanksAlive = f.raid.offTanksAlive;
            }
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
            if (run.step == e.row && (!e.hiddenUntilEngaged || e.engaged))
                f.units.push_back(u);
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

    virtual bool Present(Member const&) const { return true; }

    Enemy& Target(std::uint64_t id)
    {
        auto const it = std::find_if(enemies.begin(), enemies.end(), [&](Enemy const& e) { return e.id == id; });
        CHECK(it != enemies.end() && !it->Dead());
        return *it;
    }

    static orders::Parsed Parse(std::string const& order, std::size_t step)
    {
        CHECK(order.find_first_of("\r\n;") == std::string::npos);
        orders::Parsed p;
        std::string code, message;
        bool const parsed = orders::ParseOrder(order, p, code, message);
        if (!parsed)
            std::cerr << "  invalid order " << order << " at row " << step + 1 << '\n';
        CHECK(parsed);
        return p;
    }

    bool DispatchCommon(orders::Parsed const& p, Facts const& f)
    {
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
                return true;
            case orders::Verb::Walk:
                Recipient(p.bot).goal = p.x;
                return true;
            case orders::Verb::Follow:
                group([](Member& m) { m.goal.reset(); });
                return true;
            case orders::Verb::Summon:
                Recipient(p.bot).goal.reset();
                return true;
            case orders::Verb::Rest:
                ++restOrders;
                group([](Member& m) { m.drinking = m.healer && m.mana < 100; });
                return true;
            case orders::Verb::Focus:
                Target(p.handle);
                return true;
            default:
                return false;
        }
    }

    bool Advance()
    {
        bool const fighting = Fighting();
        float const leadX = members.front().x;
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
        if (fighting)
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
        return !fighting && members.front().x == leadX;
    }

    DungeonPlan plan;
    Run run;
    ReplayConfig const* shipped;
    std::vector<Member> members;
    std::size_t tankCount;
    std::vector<Enemy> enemies;
    unsigned restOrders = 0, raiseTicks = 0;
};
} // namespace raid_replay
