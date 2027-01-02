// Standalone check of the Wailing Caverns plan on the run leader (the WC slice; forever/docs/RUN-WC-NOTES.md): no game types, no server.
//   python3 forever/tools/wc_plan_rows.py --tsv /tmp/wc_rows.tsv
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_run_wc.cpp -o /tmp/test_run_wc
//   /tmp/test_run_wc /tmp/wc_rows.tsv
//
// It loads the plan rows the module ships (ai_dungeon_plan/leg/step/step_unit, as the table loader reads them), runs the REAL run leader
// (DungeonRun::Tick of runtime/DungeonRunPolicy.h) over every step with the glue's own pure half (TbRunFactsPure.h) and a scripted world,
// and checks:
//   * every row is accepted by the plan table (no refusal), and the boss rows are exactly the required ones: Kresh, the four Fanglords'
//     keepers, Skum, Verdan and Mutanus (Lady Anacondra has no boss row: she is a pool boss killed inside a pack, see the notes);
//   * the run walks the whole plan to `Done`, from the entrance to Verdan, back down the ramp, the Disciple's gossip, the escort waves and
//     Mutanus: pulls, boss steps, the gossip order, the holds (units and instance data) each end where they should;
//   * the event's own facts are read where the policy expects them (instance data, the wave units, the corpse count) and stay the default
//     elsewhere.
#include "forever/src/host/run/TbRunFactsPure.h"
#include "forever/src/host/run/TbRunTasksPure.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace TortoiseBots;
using namespace TortoiseBots::DungeonRun;
namespace fx = TortoiseBots::run::facts;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

namespace
{
// The plan as a test sees it: the step rows (leg, seq, kind, entry, point, radius, item, param, flags, timeout, entries) and the unit rows.
struct Row
{
    std::uint8_t leg = 0;
    std::uint16_t seq = 0;
    std::string kind;
    std::uint32_t entry = 0;
    float x = 0, y = 0, z = 0, radius = 0;
    std::uint32_t item = 0, param = 0, flags = 0, timeout = 0;
    std::vector<std::uint32_t> entries;
};

bool LoadRows(char const* path, ai::DungeonPlanTable& table, std::vector<Row>& rows, int& unitRows,
    std::map<std::pair<int, int>, std::vector<Row>>& unitsByStep)
{
    std::ifstream in(path);
    if (!in)
        return false;
    table.AddPlan("wailing_caverns", 43);
    std::string line;
    int lastLeg = -1;
    while (std::getline(in, line))
    {
        std::vector<std::string> f;
        std::stringstream ss(line);
        std::string cell;
        while (std::getline(ss, cell, '\t'))
            f.push_back(cell);
        if (f[0] == "P")
        {
            // The plan row: map, cc_priority, cc_always, kill_first (the same lists the loader reads).
            while (f.size() < 5)
                f.push_back("");
            if (!table.SetUnits("wailing_caverns", f.size() > 2 ? f[2] : "", f.size() > 3 ? f[3] : "",
                    f.size() > 4 ? f[4] : "", ""))
                return false;
            continue;
        }
        if (f.size() < 9)
            continue;
        if (f[0] == "U")
        {
            ++unitRows;
            Row u;
            u.leg = std::uint8_t(std::stoi(f[1]));
            u.seq = std::uint16_t(std::stoi(f[2]));
            u.entry = std::uint32_t(std::stoul(f[4]));
            u.x = std::stof(f[5]); u.y = std::stof(f[6]); u.z = std::stof(f[7]);
            unitsByStep[{int(u.leg), int(u.seq)}].push_back(u);
            continue;
        }
        if (f.size() < 14)
            continue;
        Row r;
        r.leg = std::uint8_t(std::stoi(f[0]));
        r.seq = std::uint16_t(std::stoi(f[2]));
        r.kind = f[3];
        r.entry = std::uint32_t(std::stoul(f[4]));
        r.x = std::stof(f[5]); r.y = std::stof(f[6]); r.z = std::stof(f[7]);
        r.radius = std::stof(f[8]);
        r.item = std::uint32_t(std::stoul(f[9]));
        r.param = std::uint32_t(std::stoul(f[10]));
        r.flags = std::uint32_t(std::stoul(f[11]));
        r.timeout = std::uint32_t(std::stoul(f[12]));
        if (f[13] != "-")
        {
            std::stringstream es(f[13]);
            std::string e;
            while (std::getline(es, e, ','))
                if (!e.empty())
                    r.entries.push_back(std::uint32_t(std::stoul(e)));
        }
        if (r.seq == 0 && int(r.leg) != lastLeg)
        {
            table.AddLeg("wailing_caverns", r.leg, f[1]);
            lastLeg = int(r.leg);
        }
        PlanStep step;
        step.leg = r.leg;
        step.seq = r.seq;
        ai::ParsePlanStepRowKind(r.kind, step.kind, step.exactLaunch, step.openProof);
        step.entry = r.entry;
        step.x = r.x; step.y = r.y; step.z = r.z;
        step.radius = r.radius;
        step.item = r.item; step.param = r.param; step.flags = r.flags;
        step.timeoutS = std::uint16_t(r.timeout);
        step.entries = r.entries;
        if (table.AddStep("wailing_caverns", step) != ai::PlanStepRefusal::None)
            return false;
        rows.push_back(r);
    }
    table.Seal();
    return !rows.empty();
}

struct Mob
{
    std::uint64_t handle = 0;
    std::uint32_t entry = 0;
    float x = 0, y = 0, z = 0;
    bool alive = true;
    bool boss = false;
    bool engaged = false;   // in a fight with a victim (a hold's wave unit: the escort NPC, or a party bot)
    std::uint64_t victim = 0; // ... and that victim's handle (the escort NPC's: the wave is on him)
};

// The scripted world: one plan step at a time. The lead walks to its point, pulls and boss steps fight their pack for a few ticks, a hold's
// wave appears and dies, a gossip answers after two ticks, and the instance data step its holds wait on moves when a hold starts.
class World : public fx::StepWorld
{
public:
    float x = 0, y = 0, z = 0;                  // the lead
    std::size_t stepIndex = std::size_t(-1);
    PlanStep const* step = nullptr;
    std::vector<Mob> mobs;
    std::uint64_t nextHandle = 5000;
    int fightTicks = 0;
    bool walking = false;
    float tx = 0, ty = 0, tz = 0;                // the move order's target
    std::map<std::uint32_t, long long> data;    // instance data by id
    // The creature templates the world knows by entry (the read's name lookup): the Disciple of Naralex's own there.
    std::map<std::uint32_t, std::string> names{ { 3678, "Disciple of Naralex" } };
    int gossipTick = -1;                        // ticks since the gossip order
    int holdsDone = 0, holdsSeen = 0;
    int unitsHolds = 0, dataHolds = 0;
    std::set<std::string> notKnown;
    long long lastEventData = -1;
    std::size_t unitsHoldReads = 0;

    void Prepare(Run const& r)
    {
        step = Current(r);
        stepIndex = r.step;
        if (!step || stepIndex == holdsStep)
            return;
        holdsStep = stepIndex;
        mobs.clear();
        fightTicks = 0;
        walking = false;
        if (step->kind == PlanStepKind::Pull || step->kind == PlanStepKind::Boss)
        {
            std::vector<std::uint32_t> entries = step->entries;
            if (step->kind == PlanStepKind::Boss && step->entry)
                entries.insert(entries.begin(), step->entry);
            int n = 0;
            for (std::uint32_t e : entries)
            {
                if (n >= 6)
                    break;
                Mob m;
                m.handle = nextHandle++;
                m.entry = e;
                m.x = step->x + float(n) * 2.0f;
                m.y = step->y;
                m.z = step->z;
                m.boss = step->kind == PlanStepKind::Boss && e == step->entry;
                mobs.push_back(m);
                ++n;
            }
            return;
        }
        if (step->kind == PlanStepKind::Hold && !(step->flags & (ai::kPlanFlagDoneData | ai::kPlanFlagDoneObject)))
        {
            ++unitsHolds;
            for (std::uint32_t e : step->entries)
            {
                Mob m;
                m.handle = nextHandle++;
                m.entry = e;
                m.x = step->x + 1.0f;
                m.y = step->y + 1.0f;
                m.z = step->z;
                mobs.push_back(m);
            }
            return;
        }
        if (step->kind == PlanStepKind::Hold && (step->flags & ai::kPlanFlagDoneData))
            ++dataHolds;
    }

    std::size_t holdsStep = std::size_t(-1);

    // ---- StepWorld ----
    fx::PathObs PathFromLead(float px, float py, float pz) override
    {
        fx::PathObs p;
        p.valid = true;
        p.points = { PathPoint{ x, y, z }, PathPoint{ (x + px) / 2, (y + py) / 2, (z + pz) / 2 }, PathPoint{ px, py, pz } };
        p.endX = px; p.endY = py; p.endZ = pz;
        p.lengthYd = std::sqrt((px - x) * (px - x) + (py - y) * (py - y) + (pz - z) * (pz - z));
        return p;
    }
    bool LeadSees(float, float, float) override { return true; }
    std::vector<fx::CreatureObs> CreaturesOfEntry(std::uint32_t entry, float range) override
    {
        std::vector<fx::CreatureObs> out;
        for (Mob const& m : mobs)
        {
            if (m.entry != entry || Dist2(x, y, m.x, m.y) > range)
                continue;
            fx::CreatureObs c;
            c.handle = m.handle;
            c.entry = m.entry;
            c.alive = m.alive;
            c.x = m.x; c.y = m.y; c.z = m.z;
            c.distLead = Dist2(x, y, m.x, m.y);
            c.hasSpawn = true; c.spawnX = m.x; c.spawnY = m.y; c.spawnZ = m.z;
            c.hostile = true; c.attackable = true; c.normalRank = !m.boss; c.level = 20; c.healthPct = 100.0f;
            c.engaged = m.engaged;
            c.victim = m.victim;
            out.push_back(c);
        }
        return out;
    }
    bool OwnBoss(ai::PlanStep const&, fx::OwnBossObs& out) override
    {
        if (mobs.empty() || !mobs[0].boss)
            return false;
        out.known = true;
        out.loaded = true;
        out.alive = mobs[0].alive;
        out.entry = mobs[0].entry;
        out.handle = mobs[0].handle;
        out.x = mobs[0].x; out.y = mobs[0].y; out.z = mobs[0].z;
        out.rowX = step ? step->x : 0; out.rowY = step ? step->y : 0;
        return true;
    }
    bool BossSpawns(ai::PlanStep const&, std::vector<fx::BossSpawnObs>& out) override
    {
        for (Mob const& m : mobs)
            if (m.boss)
            {
                fx::BossSpawnObs o;
                o.handle = m.handle; o.isOwn = true; o.loaded = true; o.alive = m.alive; o.entry = m.entry;
                o.x = m.x; o.y = m.y; o.z = m.z;
                out.push_back(o);
            }
        return !out.empty();
    }
    void HopCandidates(float, float, float, float, std::vector<fx::HopObs>&) override {}
    void CreatureAttackers(std::uint64_t handle, std::vector<fx::CreatureObs>& out) override
    {
        for (Mob const& m : mobs)
        {
            if (!m.alive || m.victim != handle)
                continue;
            bool have = false;
            for (fx::CreatureObs const& seen : out)
                have = have || seen.handle == m.handle;
            if (have)
                continue;
            fx::CreatureObs c;
            c.handle = m.handle;
            c.entry = m.entry;
            c.alive = true;
            c.x = m.x; c.y = m.y; c.z = m.z;
            c.distLead = Dist2(x, y, m.x, m.y);
            c.hasSpawn = true; c.spawnX = m.x; c.spawnY = m.y; c.spawnZ = m.z;
            c.hostile = true; c.attackable = true; c.normalRank = !m.boss; c.level = 20; c.healthPct = 100.0f;
            c.engaged = m.engaged;
            c.victim = m.victim;
            out.push_back(c);
        }
    }
    std::string EntryName(std::uint32_t entry) override
    {
        auto const it = names.find(entry);
        return it == names.end() ? std::string() : it->second;
    }
    bool GroundUnder(fx::CreatureObs const&, float, float&) override { return false; }
    void HostilesNear(float, std::vector<fx::ForwardObs>&) override {}
    fx::ObjectObs ObjectAt(ai::PlanStep const&) override { return fx::ObjectObs(); }
    void ClearHostiles(float, std::vector<fx::ClearObs>&) override {}
    bool InstanceData(std::uint32_t id, long long& out) override
    {
        auto it = data.find(id);
        if (it == data.end())
        {
            notKnown.insert("eventData");
            return false;
        }
        out = it->second;
        lastEventData = out;
        return true;
    }
    bool TaskBags(ai::PlanStep const& step, fx::TaskView& out) override
    {
        char const* names[5] = { "Mtank", "Mpriest", "Mdpsa", "Mdpsb", "Mdpsc" };
        for (int i = 0; i < 5; ++i)
        {
            fx::BagObs b;
            b.fact.name = names[i];
            b.fact.guid = 900 + i;
            if (step.kind == ai::PlanStepKind::Gossip && i == 0 && gossipTick >= 0)
            {
                out.taskCarrierKey = b.fact.guid;
                out.reply = gossipTick >= 2 ? 1 : 0;
                out.replyText = gossipTick >= 2 ? "Let the event begin!" : "";
                out.busyKeys.push_back(b.fact.guid);
            }
            out.bags.push_back(b);
        }
        return true;
    }
    void RetireTask() override {}
    void NotKnown(char const* field) override { notKnown.insert(field); }

    static float Dist2(float ax, float ay, float bx, float by) { return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }
};

struct Result
{
    std::size_t step = 0;
    State state = State::Running;
    int ticks = 0;
    bool done = false;
    std::map<std::string, int> orders;
    std::vector<std::string> allOrders;
    std::set<std::uint32_t> bossesKilled;
};

Result Walk(ai::DungeonPlan const* plan, int maxTicks)
{
    World w;
    Run r = Start(plan);
    DungeonRun::MoveProbeCache probe;
    Result res;
    // The four Fanglords are dead by the time the party comes back (the event's gate), and the Disciple's state moves as the event goes.
    w.data[4] = 0;      // CWC_TYPE_DISCIPLE: not started
    w.data[5] = 0;      // CWC_TYPE_MUTANUS
    int dataTick = 0;
    for (int tick = 0; tick < maxTicks && !res.done; ++tick)
    {
        w.Prepare(r);
        // The event's start NPC walks his road alive through the whole escort (kPlanFlagEscortNpc), its walk legs too: a
        // units hold of the escort ends only while he is read alive, and the run's own read follows him there. On a walk
        // leg it stands beside the lead, as the scripted escorter does on his road.
        if (w.step && EscortEventOn(r))
        {
            std::size_t at = w.mobs.size();
            for (std::size_t i = 0; i < w.mobs.size(); ++i)
                if (w.mobs[i].entry == 3678)
                {
                    at = i;
                    break;
                }
            if (at == w.mobs.size())
            {
                Mob d;
                d.handle = w.nextHandle++;
                d.entry = 3678;
                d.x = w.x + 2.0f;
                d.y = w.y;
                d.z = w.z;
                w.mobs.push_back(d);
                at = w.mobs.size() - 1;
            }
            Mob& d = w.mobs[at];
            if (w.step->kind == PlanStepKind::Move || w.step->kind == PlanStepKind::MoveDirect)
            {
                // The scripted escort walks his road: on a walk leg he steps toward the row's point, and the party
                // follows him there (the run's anchor beats the row's point, so the party never walks ahead of him).
                float const dx = w.step->x - d.x, dy = w.step->y - d.y;
                float const dist = std::sqrt(dx * dx + dy * dy);
                if (dist > 1.0f)
                {
                    float const st = std::min(10.0f, dist);
                    d.x += dx / dist * st;
                    d.y += dy / dist * st;
                    d.z = w.z;
                }
            }
            else if (w.step->kind == PlanStepKind::Hold)
            {
                d.x = w.step->x + 2.0f; d.y = w.step->y; d.z = w.step->z;
            }
            else if (std::fabs(d.x - (w.x + 2.0f)) > 0.01f || std::fabs(d.y - w.y) > 0.01f)
            {
                d.x = w.x + 2.0f; d.y = w.y; d.z = w.z;
            }
        }
        // The script's own progress, as the instance would show it.
        if (w.step)
        {
            PlanStepKind const kind = w.step->kind;
            if (kind == PlanStepKind::Hold && (w.step->flags & ai::kPlanFlagDoneData))
            {
                if (++dataTick >= 2)
                    w.data[w.step->entry] = static_cast<long long>(w.step->param);
            }
            else
                dataTick = 0;
            if (kind == PlanStepKind::Boss && w.step->entry == 3654 && !w.mobs.empty() && !w.mobs[0].alive)
            {
                w.data[5] = 3;      // Mutanus DONE
                w.data[4] = 3;      // the Disciple's event over
            }
        }
        Facts f;
        fx::Config cfg;
        fx::ApplyConfig(f, cfg);
        char const* names[5] = { "Mtank", "Mpriest", "Mdpsa", "Mdpsb", "Mdpsc" };
        std::vector<fx::PartyEntry> party;
        for (int i = 0; i < 5; ++i)
        {
            fx::PartyEntry e;
            e.name = names[i];
            e.isLead = i == 0;
            e.present = e.alive = true;
            e.healer = i == 1;
            e.dps = i >= 2;
            e.usesMana = i < 2;
            MemberFact& m = e.fact;
            m.name = e.name;
            m.yd = i == 0 ? 0.0f : 2.0f;
            m.x = w.x + m.yd; m.y = w.y; m.z = w.z;
            m.tank = i == 0; m.healer = i == 1; m.core = i < 2; m.level = 22;
            m.healerSight = true;               // the walk harness's party stands together: the healer sees the tank
            m.actedMs = 0xFFFFFFFFu;
            party.push_back(e);
        }
        fx::RollUpParty(f, party);
        fx::LeadObs lo;
        lo.x = w.x; lo.y = w.y; lo.z = w.z;
        lo.name = "Mtank";
        lo.ground.mmapLoaded = true; lo.ground.mapFloorZ = w.z;
        lo.guardRead = true;
        lo.isTank = true; lo.staying = w.fightTicks > 0 && !w.walking;
        lo.resting = r.phase == Phase::Rest;
        lo.iconsRead = true;
        if (w.fightTicks > 0)
        {
            lo.stayKnown = true; lo.stayX = w.x; lo.stayY = w.y; lo.stayZ = w.z;
            lo.hit = true; lo.hasAttacker = true;
            lo.attacker.guid = 1000; lo.attacker.entry = w.mobs.empty() ? 3636 : w.mobs[0].entry; lo.attacker.hitting = true;
            lo.reaching = w.fightTicks == 4; lo.reachAggro = 1;
            lo.moveFailReason = "none";
        }
        f.pointLiquid = [](float, float, float) { return false; };
        fx::ReadLeadFacts(f, lo);
        if (w.fightTicks > 0)
        {
            std::vector<fx::EngagedObs> engaged;
            for (Mob const& m : w.mobs)
                if (m.alive)
                {
                    fx::EngagedObs e;
                    e.handle = m.handle; e.entry = m.entry; e.x = m.x; e.y = m.y; e.z = m.z;
                    e.distLead = World::Dist2(w.x, w.y, m.x, m.y);
                    e.partyHits = true; e.hitsParty = true;
                    engaged.push_back(e);
                }
            std::vector<OwnUnitFact> own;
            for (std::uint64_t h : r.ownFightGuids)
            {
                OwnUnitFact o;
                o.guid = h;
                o.state = OwnUnitState::Alive;
                for (Mob const& m : w.mobs)
                    if (m.handle == h)
                        o.state = m.alive ? OwnUnitState::Alive : OwnUnitState::Dead;
                own.push_back(o);
            }
            fx::ReadFightFacts(f, r.plan, engaged, &own, nullptr);
        }
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        fx::ReadStepFacts(f, r, lead, probe, w);
        if (w.step && w.step->kind == PlanStepKind::Hold && !(w.step->flags & (ai::kPlanFlagDoneData | ai::kPlanFlagDoneObject)))
            if (!f.units.empty() || f.eventDown)
                ++w.unitsHoldReads;

        std::string order = Tick(r, f, kTickMs);
        if (!order.empty())
        {
            ++res.orders[order.substr(0, order.find(' '))];
            res.allOrders.push_back(order);
            std::istringstream os(order);
            std::string verb;
            os >> verb;
            if (verb == "move")
            {
                os >> w.tx >> w.ty >> w.tz;
                w.walking = true;
            }
            else if (verb == "pull" || verb == "pullback")
                w.fightTicks = 4;
            else if (verb == "gossip")
                w.gossipTick = 0;
        }
        if (w.gossipTick >= 0)
            ++w.gossipTick;
        if (w.walking)
        {
            float const dx = w.tx - w.x, dy = w.ty - w.y, dz = w.tz - w.z;
            float const d = std::sqrt(dx * dx + dy * dy);
            if (d > 0.5f)
            {
                float const st = std::min(14.0f, d);
                w.x += dx / d * st;
                w.y += dy / d * st;
                w.z += dz / std::max(1.0f, d) * st;
            }
            else
                w.walking = false;
        }
        // A fight: the pack takes a few ticks, then dies (the boss with it).
        if (w.fightTicks > 0)
        {
            --w.fightTicks;
            if (w.fightTicks == 0)
                for (Mob& m : w.mobs)
                    if (m.entry != 3678)          // the Disciple is not one of the packs the run fights (kPlanFlagEscortNpc)
                    {
                        m.alive = false;
                        if (m.boss && m.entry)
                            res.bossesKilled.insert(m.entry);
                    }
        }
        // A units hold: the wave is fought and dies while it is held.
        if (w.step && w.step->kind == PlanStepKind::Hold && !(w.step->flags & (ai::kPlanFlagDoneData | ai::kPlanFlagDoneObject)))
            if (r.step == w.stepIndex && ++w.fightTicks >= 6)
            {
                for (Mob& m : w.mobs)
                    if (m.entry != 3678)          // the wave dies; the Disciple walks his road alive (kPlanFlagEscortNpc)
                        m.alive = false;
            }
        if (r.step != w.stepIndex)
            w.fightTicks = 0;
        res.step = r.step;
        res.state = r.state;
        res.ticks = tick;
        res.done = r.state == State::Done;
    }
    return res;
}

void TestPlanShape(ai::DungeonPlan const* plan, int unitRows)
{
    CHECK(unitRows > 150);
    std::set<std::uint32_t> bosses;
    int pulls = 0, holds = 0, gossip = 0, exact = 0;
    for (PlanStep const& s : plan->steps)
    {
        CHECK(s.leg < plan->legs.size());
        switch (s.kind)
        {
            case PlanStepKind::Boss: bosses.insert(s.entry); break;
            case PlanStepKind::Pull: ++pulls; CHECK(!s.entries.empty()); CHECK(s.radius > 0.0f); break;
            case PlanStepKind::Hold: ++holds; break;
            case PlanStepKind::Gossip: ++gossip; CHECK(s.entry == 3678); CHECK(s.param >= 1 && s.param <= 15); break;
            case PlanStepKind::MoveDirect: CHECK(s.exactLaunch); ++exact; break;
            default: break;
        }
    }
    CHECK(plan->steps.size() == 302);
    CHECK(pulls == 87);
    CHECK(holds == 5);
    CHECK(gossip == 1);
    CHECK(exact == 2);          // the lift up to Serpentis's part, and the hop down on the way back
    // The required bosses, per the data (the notes): Kresh, Cobrahn, Pythas, Skum, Serpentis, Verdan, Mutanus.
    std::set<std::uint32_t> const want{ 3653, 3669, 3670, 3674, 3673, 5775, 3654 };
    CHECK(bosses == want);
    CHECK(bosses.count(3671) == 0);     // Lady Anacondra: a pool boss inside a pack, kill_first 3671
    CHECK(std::find(plan->killFirst.begin(), plan->killFirst.end(), 3671u) != plan->killFirst.end());
    // Live run 5: the Druids of the Fang (3840) are the kill-first units, ahead of Anacondra, and are never in the CC list
    // (a kill_first unit is not crowd-controlled, so a cc_priority entry for it would be dead). Live run 6: the leg-5 camp
    // (leg 5 seq 6, 3840,5048,5755) killed the party twice even with the Druid first, so the camp's own Adder and Viper
    // follow it in the order (TestLeg5CampKillFirstOrder).
    // Live run 8: the Deviate Shambler camps (5761; leg 6 seq 11 and leg 8 seq 2) join the list behind the leg-5 units
    // (TestShamblerCampsKillFirstOrder).
    std::vector<std::uint32_t> const wantKillFirst{ 3840, 3671, 5048, 5755, 5761 };
    CHECK(plan->killFirst == wantKillFirst);
    CHECK(std::find(plan->ccPriority.begin(), plan->ccPriority.end(), 3840u) == plan->ccPriority.end());
}

void TestWalk(ai::DungeonPlan const* plan)
{
    Result const res = Walk(plan, 40000);

    CHECK(res.done);
    CHECK(res.orders.count("move") && res.orders.at("move") > 150);
    CHECK(res.orders.count("pullback") && res.orders.at("pullback") >= 80);
    // The bosses the run pulled and killed: all seven, Mutanus last.
    CHECK(res.bossesKilled.count(3653) && res.bossesKilled.count(3669) && res.bossesKilled.count(3670) &&
          res.bossesKilled.count(3674) && res.bossesKilled.count(3673) && res.bossesKilled.count(5775));
    CHECK(res.bossesKilled.count(3654));
    // The gossip order the policy sends, once, to the Disciple and the lead bot.
    int gossipOrders = 0;
    for (std::string const& o : res.allOrders)
        if (o.rfind("gossip 3678 Mtank ", 0) == 0)
            ++gossipOrders;
    CHECK(gossipOrders == 1);
}

void TestUnitsHoldFacts(ai::DungeonPlan const* plan)
{
    // The 3636 hold of the escort: the wave is listed while it lives, and the policy ends the hold when it is dead.
    World w;
    Run r = Start(plan);
    std::size_t step = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 && plan->steps[i].entries[0] == 3636)
            step = i;
    CHECK(step != 0);
    // Drive to that step the fast way: the policy's step is set by Start(plan, step) in the RFC test's terms; here the hold is read directly.
    Run at = Start(plan, step);
    w.Prepare(at);
    w.x = plan->steps[step].x;
    w.y = plan->steps[step].y;
    w.z = plan->steps[step].z;
    Facts f;
    fx::Config cfg;
    fx::ApplyConfig(f, cfg);
    fx::LeadView lead;
    lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43;
    DungeonRun::MoveProbeCache probe;
    fx::ReadStepFacts(f, at, lead, probe, w);
    CHECK(f.units.size() == 1 && f.units[0].entry == 3636);
    CHECK(f.eventDown == 0);
    w.mobs[0].alive = false;
    Facts g;
    fx::ApplyConfig(g, cfg);
    fx::ReadStepFacts(g, at, lead, probe, w);
    CHECK(g.units.empty() && g.eventDown == 1);
}


// The party facts of the walk harness (the lead and four bots), the same shape Walk builds. `inCombat`: the glue's guard
// block is a fight read; out of combat the lead's tank role still reaches the rules on its own.
void BuildPartyFacts(Facts& f, World const& w, bool inCombat = false)
{
    fx::Config cfg;
    fx::ApplyConfig(f, cfg);
    char const* names[5] = { "Mtank", "Mpriest", "Mdpsa", "Mdpsb", "Mdpsc" };
    std::vector<fx::PartyEntry> party;
    for (int i = 0; i < 5; ++i)
    {
        fx::PartyEntry e;
        e.name = names[i];
        e.isLead = i == 0;
        e.present = e.alive = true;
        e.healer = i == 1;
        e.dps = i >= 2;
        e.usesMana = i < 2;
        MemberFact& m = e.fact;
        m.name = e.name;
        m.yd = i == 0 ? 0.0f : 2.0f;
        m.x = w.x + m.yd; m.y = w.y; m.z = w.z;
        m.tank = i == 0; m.healer = i == 1; m.ranged = (i == 1 || i == 2); m.core = i < 2; m.level = 22;
        m.healerSight = true;                     // the party stands together: the healer sees the tank (the pull's healer gate, run 9)
        m.actedMs = 0xFFFFFFFFu;
        party.push_back(e);
    }
    fx::RollUpParty(f, party);
    fx::LeadObs lo;
    lo.x = w.x; lo.y = w.y; lo.z = w.z;
    lo.name = "Mtank";
    lo.ground.mmapLoaded = true; lo.ground.mapFloorZ = w.z;
    // The lead's guard block is the glue's fight read (ReadFacts: only with a party member in combat); the role is a
    // plain read and reaches the rules either way, so an out-of-combat escort follow names the lead.
    lo.guardRead = inCombat;
    lo.isTank = true; lo.staying = false; lo.iconsRead = true;
    f.pointLiquid = [](float, float, float) { return false; };
    fx::ReadLeadFacts(f, lo);
}

Facts ReadAt(ai::DungeonPlan const* plan, std::size_t step, World& w, Run& at)
{
    at = Start(plan, step);
    w.Prepare(at);
    w.x = plan->steps[step].x;
    w.y = plan->steps[step].y;
    w.z = plan->steps[step].z;
    Facts f;
    BuildPartyFacts(f, w);
    fx::LeadView lead;
    lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
    DungeonRun::MoveProbeCache probe;
    fx::ReadStepFacts(f, at, lead, probe, w);
    return f;
}

// The real unit rows of a plan pull row (positions from the spawns): the facts list them where they stand.
void TestRealUnitRows(ai::DungeonPlan const* plan, std::map<std::pair<int, int>, std::vector<Row>> const& unitsByStep)
{
    int checked = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
    {
        PlanStep const& s = plan->steps[i];
        if (s.kind != PlanStepKind::Pull)
            continue;
        auto it = unitsByStep.find({int(s.leg), int(s.seq)});
        if (it == unitsByStep.end() || it->second.empty())
            continue;
        World w;
        Run at = Start(plan, i);
        Facts f = ReadAt(plan, i, w, at);          // prepares the step and seeds its scripted mobs
        w.mobs.clear();                             // now the plan's own unit rows, at their spawn positions
        for (Row const& u : it->second)
        {
            Mob m;
            m.handle = 7000 + std::uint64_t(w.mobs.size());
            m.entry = u.entry;
            m.x = u.x; m.y = u.y; m.z = u.z;
            w.mobs.push_back(m);
        }
        f = Facts();
        BuildPartyFacts(f, w);
        {
            fx::LeadView lead2;
            lead2.x = w.x; lead2.y = w.y; lead2.z = w.z; lead2.alive = true; lead2.mapId = 43; lead2.name = "Mtank";
            DungeonRun::MoveProbeCache probe2;
            fx::ReadStepFacts(f, at, lead2, probe2, w);
        }
        for (Row const& u : it->second)
        {
            // A member outside the pull's own radius is a Left/patroller read (the pull still finds it by entry and radius); the check's
            // reach is 15 yd, wider than the pull. The rows within the radius are the units the facts must list where they stand.
            float const d3 = std::sqrt((u.x - s.x) * (u.x - s.x) + (u.y - s.y) * (u.y - s.y) + (u.z - s.z) * (u.z - s.z));
            if (d3 > s.radius)
                continue;
            bool found = false;
            for (UnitFact const& have : f.units)
                found = found || (have.entry == u.entry && std::fabs(have.x - u.x) < 0.01f && std::fabs(have.y - u.y) < 0.01f &&
                                  std::fabs(have.z - u.z) < 0.01f);
            for (UnitFact const& have : f.patrollers)
                found = found || (have.entry == u.entry && std::fabs(have.x - u.x) < 0.01f && std::fabs(have.y - u.y) < 0.01f);
            CHECK(found);
        }
        ++checked;
    }
    CHECK(checked >= 10);
}

// A hold unit east of the spot lays the ranged row west of it (the side the event comes from): x and y are read into the hold's UnitFact.
void TestHoldStandsSide(ai::DungeonPlan const* plan)
{
    std::size_t step = 0;
    bool found = false;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 && plan->steps[i].entries[0] == 3636)
        {
            step = i;
            found = true;
            break;
        }
    CHECK(found);
    World w;
    Run at;
    Facts f = ReadAt(plan, step, w, at);
    CHECK(f.units.size() == 1);
    CHECK(std::fabs(f.units[0].x - (plan->steps[step].x + 1.0f)) < 0.01f);
    CHECK(std::fabs(f.units[0].y - (plan->steps[step].y + 1.0f)) < 0.01f);
    // A wave unit east of the spot: the ranged row stands west of it.
    w.mobs[0].x = plan->steps[step].x + 12.0f;
    w.mobs[0].y = plan->steps[step].y;
    Facts g = ReadAt(plan, step, w, at);
    std::vector<HoldStand> stands = HoldStands(at, g, plan->steps[step]);
    CHECK(!stands.empty());
    for (HoldStand const& st : stands)
    {
        CHECK(st.x < plan->steps[step].x);
        CHECK(std::fabs(st.x - plan->steps[step].x) <= kHoldGatherYd);
    }
}

// A dead or gone Disciple in an escort hold stops the event with its name (no wait for the hold's timeout), and the run goes back to the gossip once.
void TestEscortNpcGone(ai::DungeonPlan const* plan)
{
    std::size_t step = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && (plan->steps[i].flags & ai::kPlanFlagEscortNpc))
        {
            step = i;
            break;
        }
    CHECK(step != 0);
    World w;
    w.mobs.clear();                 // the Disciple (3678) is not there: the start NPC is gone
    Run at;
    Facts f = ReadAt(plan, step, w, at);
    CHECK(f.eventNpcRead && !f.eventNpcAlive);
    for (int t = 0; t < 13 && at.state == State::Running; ++t)
    {
        Tick(at, f, 1000);
        Facts next;
        BuildPartyFacts(next, w);
        fx::LeadView lead2;
        lead2.x = w.x; lead2.y = w.y; lead2.z = w.z; lead2.alive = true; lead2.mapId = 43; lead2.name = "Mtank";
        DungeonRun::MoveProbeCache probe2;
        fx::ReadStepFacts(next, at, lead2, probe2, w);
        f = next;
    }
    CHECK(at.state == State::Paused);
    CHECK(at.note.find("Disciple of Naralex") != std::string::npos);
    // Back to the gossip that starts the event (the one re-arm): a respawned Disciple can be talked to again.
    std::size_t const back = at.step;
    CHECK(plan->steps[back].kind == PlanStepKind::Gossip);

    // A gossip that did not start the escort: the Disciple is alive, still at his stand, and no wave came. The first escort hold says so
    // after kEscortStartMs and goes back to the gossip.
    World w2;
    Run at2;
    Facts f2 = ReadAt(plan, step, w2, at2);
    w2.mobs.clear();
    Mob still;
    still.handle = 7300;
    still.entry = 3678;
    still.x = -134.965f; still.y = 125.402f; still.z = -78.094f;
    w2.mobs.push_back(still);
    Facts r2 = Facts();
    BuildPartyFacts(r2, w2);
    {
        fx::LeadView l2;
        l2.x = w2.x; l2.y = w2.y; l2.z = w2.z; l2.alive = true; l2.mapId = 43; l2.name = "Mtank";
        DungeonRun::MoveProbeCache pr2;
        fx::ReadStepFacts(r2, at2, l2, pr2, w2);
    }
    CHECK(r2.eventNpcRead && r2.eventNpcAlive);
    for (int t = 0; t < 32 && at2.state == State::Running; ++t)
    {
        Tick(at2, r2, 1000);
        Facts n2 = Facts();
        BuildPartyFacts(n2, w2);
        fx::LeadView l3;
        l3.x = w2.x; l3.y = w2.y; l3.z = w2.z; l3.alive = true; l3.mapId = 43; l3.name = "Mtank";
        DungeonRun::MoveProbeCache pr3;
        fx::ReadStepFacts(n2, at2, l3, pr3, w2);
        r2 = n2;
    }
    CHECK(at2.state == State::Paused);
    CHECK(at2.note.find("did not leave his stand") != std::string::npos);
    CHECK(plan->steps[at2.step].kind == PlanStepKind::Gossip);

    // A later escort hold (the Viper wave at stop 15) finds the same gossip across the holds between it and the gossip: a dead Disciple in
    // its read range stops the event there (the back-search is EventGossipStartStep, not the hold-stopping EventStartStep).
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 && plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    World w3;
    Run at3;
    ReadAt(plan, vipers, w3, at3);
    w3.mobs.clear();
    Mob dead;
    dead.handle = 7400;
    dead.entry = 3678;
    dead.alive = false;
    dead.x = -60.0f; dead.y = 250.0f; dead.z = -90.0f;
    w3.mobs.push_back(dead);
    Facts r3 = Facts();
    BuildPartyFacts(r3, w3);
    {
        fx::LeadView l4;
        l4.x = w3.x; l4.y = w3.y; l4.z = w3.z; l4.alive = true; l4.mapId = 43; l4.name = "Mtank";
        DungeonRun::MoveProbeCache pr4;
        fx::ReadStepFacts(r3, at3, l4, pr4, w3);
    }
    CHECK(r3.eventNpcRead && !r3.eventNpcAlive);
    for (int t = 0; t < 12 && at3.state == State::Running; ++t)
        Tick(at3, r3, 1000);
    CHECK(at3.state == State::Paused);
    CHECK(at3.note.find("dead or gone") != std::string::npos);
    CHECK(plan->steps[at3.step].kind == PlanStepKind::Gossip);
}

// N1: a Disciple who dies mid-fight. The summons vanish on the tick he dies, so the hold must not take "every unit of it is dead" for
// the event's success: its own 10 s gone timer names him, and the last hold goes back to the gossip instead of walking on into Mutanus.
void TestDiscipleDiesMidFight(ai::DungeonPlan const* plan)
{
    std::vector<std::size_t> holds;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && (plan->steps[i].flags & ai::kPlanFlagEscortNpc))
            holds.push_back(i);
    CHECK(holds.size() == 4);
    if (holds.size() != 4)
        return;

    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    auto arm = [](World& w, ai::DungeonPlan const* plan, std::size_t hold, bool waveAlive, bool discipleAlive) {
        w.mobs.clear();
        Mob disciple;
        disciple.entry = 3678;
        disciple.x = -134.965f; disciple.y = 125.402f; disciple.z = -78.094f;
        disciple.alive = discipleAlive;
        w.mobs.push_back(disciple);
        if (!plan->steps[hold].entries.empty())
        {
            Mob wave;
            wave.entry = plan->steps[hold].entries.front();
            wave.x = w.x + 1.0f; wave.y = w.y + 1.0f; wave.z = w.z;
            wave.alive = waveAlive;
            w.mobs.push_back(wave);
        }
    };

    // Holds 1-3: the wave dies while the Disciple lives. The hold ends on that tick, as it always did.
    for (std::size_t h = 0; h + 1 < holds.size(); ++h)
    {
        World w;
        Run at;
        Facts f = ReadAt(plan, holds[h], w, at);
        arm(w, plan, holds[h], true, true);
        Tick(at, readNow(w, at), 1000);
        arm(w, plan, holds[h], false, true);
        Tick(at, readNow(w, at), 1000);
        CHECK(at.step == holds[h] + 1);
        CHECK(at.state == State::Running);
        CHECK(at.eventNpcGoneMs == 0);
    }

    // The Disciple dies on the tick his wave dies: the run's own read is a corpse, and that tick names him and goes back
    // to the gossip (the hold never gets to take "every unit of it is dead" for the event's success, and no 10 s wait
    // stands between the party and the event's end).
    {
        World w;
        Run at;
        Facts f = ReadAt(plan, holds[0], w, at);
        arm(w, plan, holds[0], true, true);
        Tick(at, readNow(w, at), 1000);
        CHECK(at.step == holds[0]);
        arm(w, plan, holds[0], false, false);
        Tick(at, readNow(w, at), 1000);
        CHECK(at.state == State::Paused);
        CHECK(plan->steps[at.step].kind == PlanStepKind::Gossip);
        CHECK(at.note.find("Disciple of Naralex") != std::string::npos);
        CHECK(at.note.find("dead or gone") != std::string::npos);
    }

    // The last hold (the Ectoplasm wave before Mutanus): the same death must go back to the gossip, never on to the Mutanus boss step
    // that would wait its 300 s and pause "not found".
    {
        World w;
        Run at;
        Facts f = ReadAt(plan, holds.back(), w, at);
        arm(w, plan, holds.back(), true, true);
        Tick(at, readNow(w, at), 1000);
        arm(w, plan, holds.back(), false, false);
        Tick(at, readNow(w, at), 1000);
        CHECK(at.state == State::Paused);
        CHECK(at.step != holds.back() + 1);     // not the Mutanus boss step
        CHECK(plan->steps[at.step].kind == PlanStepKind::Gossip);
        CHECK(at.note.find("Disciple of Naralex") != std::string::npos);
        CHECK(at.note.find("not found") == std::string::npos);
    }
}

// An escort wave unit that is already fighting (the Disciple, or a pet) is pulled at once; the old "does not come" wait
// still holds a unit that is not fighting (Wailing Caverns live: at step 283 the three Vipers were read awake at
// 15:17:28 and the event stopped "dead or gone" at 15:17:49 -- the tank was never sent, and the Disciple died before
// kHoldIdlePullMs ran out).
void TestEscortWavePulledAtOnce(ai::DungeonPlan const* plan)
{
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 &&
            plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    auto arm = [](World& w, ai::DungeonPlan const* p, std::size_t hold, bool engaged) {
        w.mobs.clear();
        Mob disciple;
        disciple.handle = 7600;
        disciple.entry = 3678;
        // At the stop the wave comes to: the party holds there with him (an NPC who walks off the point is followed).
        disciple.x = p->steps[hold].x + 2.0f;
        disciple.y = p->steps[hold].y;
        disciple.z = p->steps[hold].z;
        w.mobs.push_back(disciple);
        for (int i = 0; i < 3; ++i)
        {
            Mob wave;
            wave.handle = 7601 + std::uint64_t(i);
            wave.entry = 5755;
            wave.x = p->steps[hold].x + 1.0f + float(i);
            wave.y = p->steps[hold].y + 1.0f;
            wave.z = p->steps[hold].z;
            wave.engaged = engaged;
            w.mobs.push_back(wave);
        }
    };
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    auto isPull = [](std::string const& order) {
        return order.rfind("pull", 0) == 0 || order.rfind("pullback", 0) == 0;
    };

    // Not in a fight: the wave is waited for (the old idle rule).
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        arm(w, plan, vipers, false);
        bool pulled = false;
        for (int t = 0; t < 9 && !pulled; ++t)
            pulled = isPull(Tick(at, readNow(w, at), 1000));
        CHECK(!pulled);
        CHECK(at.state == State::Running);
    }
    // In a fight: pulled on the first tick, not 10 s later.
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        arm(w, plan, vipers, true);
        bool pulled = false;
        for (int t = 0; t < 3 && !pulled; ++t)
            pulled = isPull(Tick(at, readNow(w, at), 1000));
        CHECK(pulled);
    }
}

// An escort hold follows its NPC: a Disciple 40 yd past the stop takes the anchor (the lead walks to a point short of him
// and stops inside the follow's reach), and when he walks on the lead follows again, with the anchor on him. Between the
// walks no move goes out (bounded re-orders), and the party's places on the old point are let go.
void TestEscortFollowsNpc(ai::DungeonPlan const* plan)
{
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 &&
            plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    PlanStep const& hold = plan->steps[vipers];
    World w;
    Run at;
    ReadAt(plan, vipers, w, at);
    w.mobs.clear();
    Mob disciple;
    disciple.handle = 7700;
    disciple.entry = 3678;
    disciple.x = hold.x;
    disciple.y = hold.y + 40.0f;
    disciple.z = hold.z;
    w.mobs.push_back(disciple);
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    auto applyMove = [](World& w, std::string const& order) {
        std::istringstream os(order);
        std::string verb;
        float tx = 0, ty = 0, tz = 0;
        if (!(os >> verb >> tx >> ty >> tz) || verb != "move")
            return false;
        float const dx = tx - w.x, dy = ty - w.y, dz = tz - w.z;
        float const d = std::sqrt(dx * dx + dy * dy);
        if (d > 0.5f)
        {
            float const st = std::min(14.0f, d);
            w.x += dx / d * st;
            w.y += dy / d * st;
            w.z += dz / std::max(1.0f, d) * st;
        }
        return true;
    };
    auto toNpc = [&]() {
        return std::sqrt((w.x - w.mobs[0].x) * (w.x - w.mobs[0].x) + (w.y - w.mobs[0].y) * (w.y - w.mobs[0].y) +
            (w.z - w.mobs[0].z) * (w.z - w.mobs[0].z));
    };
    auto walkToNpc = [&]() {
        int moves = 0;
        for (int t = 0; t < 40; ++t)
        {
            std::string const order = Tick(at, readNow(w, at), 1000);
            if (order.rfind("move ", 0) == 0)
            {
                ++moves;
                applyMove(w, order);
            }
            else if (at.phase == Phase::Walk)
            {
                // The walk's order already stands: the bot carries on toward its own point.
                char point[64];
                std::snprintf(point, sizeof point, "move %.1f %.1f %.1f", at.walkX, at.walkY, at.walkZ);
                applyMove(w, point);
            }
            float const toPoint = std::sqrt((w.x - at.walkX) * (w.x - at.walkX) + (w.y - at.walkY) * (w.y - at.walkY));
            if (at.phase == Phase::Walk && toPoint <= DungeonRun::kArriveYd)
                break;
        }
        Tick(at, readNow(w, at), 1000);   // the tick the walk arrives on: the anchor goes to the walk's point
        return moves;
    };

    // 40 yd ahead: the first order walks toward him, not to the plan's point.
    std::string const first = Tick(at, readNow(w, at), 1000);
    CHECK(first.rfind("move ", 0) == 0);
    applyMove(w, first);
    int const restMoves = walkToNpc();
    CHECK(restMoves >= 0 && restMoves <= 4);            // 40 yd at 14 yd a tick, on a point short of him
    CHECK(toNpc() <= DungeonRun::kEscortFollowYd + 0.01f);
    CHECK(at.holdArrived);
    CHECK(ai::PlanDistance(at.anchorX, at.anchorY, at.anchorZ, w.mobs[0].x, w.mobs[0].y, w.mobs[0].z) <=
        DungeonRun::kEscortFollowYd);
    CHECK(at.holdStands.empty());                       // the old point's places are let go: the party follows the lead
    // Standing in reach: no move goes out (a follow, not a chase).
    int quiet = 0;
    for (int t = 0; t < 5; ++t)
        quiet += Tick(at, readNow(w, at), 1000).empty() ? 1 : 0;
    CHECK(quiet == 5);

    // He walks on, 3 yd a tick for 20 s: the lead follows and the anchor stays on him, with a move per stretch walked, not
    // one per tick.
    int followMoves = 0;
    for (int t = 0; t < 20; ++t)
    {
        w.mobs[0].y += 3.0f;
        std::string const order = Tick(at, readNow(w, at), 1000);
        if (order.rfind("move ", 0) == 0)
        {
            ++followMoves;
            applyMove(w, order);
        }
        else if (toNpc() > DungeonRun::kEscortFollowYd)
            followMoves += walkToNpc();
    }
    if (toNpc() > DungeonRun::kEscortFollowYd)
        followMoves += walkToNpc();
    CHECK(followMoves >= 1 && followMoves <= 8);        // 60 yd walked: a handful of moves, never one per tick
    CHECK(toNpc() <= DungeonRun::kEscortFollowYd + 0.01f);
    // The anchor is with him, not on the plan's point (it is set on the arrival of each catch-up walk; between them it stands
    // on the last one).
    CHECK(ai::PlanDistance(at.anchorX, at.anchorY, at.anchorZ, hold.x, hold.y, hold.z) > DungeonRun::kEscortFollowYd);
    // The follow took the party past the point's own window: the hold is still read and held on the NPC there (its facts are
    // read before that gate), not sent back to the point.
    {
        Facts far = readNow(w, at);
        CHECK(!far.seen);
        CHECK(far.eventNpcRead && far.eventNpcAlive);
        std::string const order = Tick(at, far, 1000);
        CHECK(order.rfind("move ", 0) != 0);            // no walk back to the point: it stands in reach of the NPC
    }
}

// The follow owns only the ticks it issues a move on: a tick without one falls through to the guard, so a mob on the
// healer is ordered while the lead walks after the NPC (the follow's note alone used to hold the tick, and with it the
// guard, the healer guard and kill_first, for up to the old 20 s follow cap).
void TestEscortFollowYieldsUnorderedTicks(ai::DungeonPlan const* plan)
{
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 &&
            plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    PlanStep const& hold = plan->steps[vipers];
    World w;
    Run at;
    ReadAt(plan, vipers, w, at);
    w.mobs.clear();
    Mob disciple;
    disciple.handle = 7701;
    disciple.entry = 3678;
    disciple.x = hold.x;
    disciple.y = hold.y + 40.0f;
    disciple.z = hold.z;
    w.mobs.push_back(disciple);
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    auto inFight = [](Facts& f) {
        f.anyInCombat = true;
        f.leadInCombat = true;
        f.engagedRead = true;
        f.leadIsTank = true;
        f.leadStaying = true;
        for (MemberFact& m : f.members)
            m.inCombat = true;
    };
    // The Disciple walks on 40 yd ahead (the escort's anchor left the point), the party at its spot in a fight.
    at.eventStarted = true;
    w.x = hold.x;
    w.y = hold.y - 15.0f;
    w.z = hold.z;
    Facts f = readNow(w, at);
    inFight(f);
    CHECK(Tick(at, f, 1000).rfind("move ", 0) == 0);
    CHECK(at.escortWalkOn);
    // 1 s on, the follow has no move of its own (a resend is kEscortWalkResendMs away): the mob on the healer gets the
    // guard's order this tick.
    Facts g = readNow(w, at);
    inFight(g);
    UnitFact pack;
    pack.guid = 7702;
    pack.entry = 5755;
    pack.distLead = 5.0f;
    pack.hostile = true;
    pack.attackable = true;
    pack.engaged = true;
    pack.partyHits = true;
    pack.hitsParty = true;
    pack.hitting = true;
    pack.victimHealer = true;
    g.engagedUnits.push_back(pack);
    g.partyAttackers.push_back(pack);
    CHECK(Tick(at, g, 1000) == "attack 7702 Mtank");
    CHECK(at.escortWalkOn);                     // the follow is still on: another order's tick is not a stop
}

// The escort is followed on the event's walk legs too, out of combat, not only at its holds: a Disciple 60 yd ahead of a
// move row takes the lead after him, and the row's point is not walked back to while he is ahead (the party stops inside
// the follow's reach of him).
void TestEscortFollowsOnTheWalk(ai::DungeonPlan const* plan)
{
    std::size_t road = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].leg == 29 && plan->steps[i].kind == PlanStepKind::Move)
        {
            road = i;
            break;
        }
    CHECK(road != 0);
    World w;
    Run at;
    ReadAt(plan, road, w, at);
    w.mobs.clear();
    Mob disciple;
    disciple.handle = 8001;
    disciple.entry = 3678;
    disciple.x = w.x;
    disciple.y = w.y + 60.0f;
    disciple.z = w.z;
    w.mobs.push_back(disciple);
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    auto toNpc = [&]() {
        return std::sqrt((w.x - w.mobs[0].x) * (w.x - w.mobs[0].x) + (w.y - w.mobs[0].y) * (w.y - w.mobs[0].y) +
            (w.z - w.mobs[0].z) * (w.z - w.mobs[0].z));
    };
    float tx = 0.0f, ty = 0.0f, tz = 0.0f;
    bool walking = false;
    auto takeMove = [&](std::string const& order) {
        std::istringstream os(order);
        std::string verb;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        if (!(os >> verb >> x >> y >> z) || verb != "move")
            return false;
        tx = x; ty = y; tz = z;
        walking = true;
        return true;
    };
    auto walkOn = [&]() {
        if (!walking)
            return;
        float const dx = tx - w.x, dy = ty - w.y, dz = tz - w.z;
        float const d = std::sqrt(dx * dx + dy * dy);
        if (d > 0.5f)
        {
            float const st = std::min(14.0f, d);
            w.x += dx / d * st;
            w.y += dy / d * st;
            w.z += dz / std::max(1.0f, d) * st;
        }
        else
            walking = false;
    };
    Facts f = readNow(w, at);
    CHECK(f.eventNpcRead && f.eventNpcAlive);
    std::string const first = Tick(at, f, 1000);
    CHECK(first.rfind("move ", 0) == 0);
    CHECK(takeMove(first));
    int moves = 1;
    for (int t = 0; t < 20 && toNpc() > DungeonRun::kEscortFollowYd; ++t)
    {
        walkOn();
        std::string const order = Tick(at, readNow(w, at), 1000);
        if (takeMove(order))
            ++moves;
    }
    CHECK(toNpc() <= DungeonRun::kEscortFollowYd + 0.01f);
    CHECK(moves >= 1 && moves <= 3);            // one walk's point: the NPC stands still, so nothing is re-sent
    CHECK(at.state == State::Running);          // the walk legs go on after the catch-up

    // An accepted move that makes no progress (the tank blocked, the NPC standing at a waypoint): the follow re-sends
    // its point a bounded number of times, then gives the step's own walk back instead of reporting "following" forever
    // while the plan's walk waits on it.
    {
        World w2;
        Run at2;
        ReadAt(plan, road, w2, at2);
        w2.mobs.clear();
        Mob npc;
        npc.handle = 8002;
        npc.entry = 3678;
        npc.x = w2.x;
        npc.y = w2.y + 60.0f;
        npc.z = w2.z;
        w2.mobs.push_back(npc);
        std::string const order = Tick(at2, readNow(w2, at2), 1000);
        CHECK(order.rfind("move ", 0) == 0);
        int sent = 1;
        int t = 0;
        for (; t < 40 && at2.state == State::Running && at2.escortWalkOn; ++t)
        {
            std::string const again = Tick(at2, readNow(w2, at2), 1000);
            if (again.rfind("move ", 0) == 0)
                ++sent;
        }
        CHECK(sent >= 2);                       // the stall re-sent the point before giving up
        CHECK(t < 40 && !at2.escortWalkOn);     // the follow let go: its own walk goes on, it is not "following" forever
        CHECK(at2.state == State::Running);
    }

    // The plan repeats a point (leg 28's last move and its wave hold stand on the same spot): a Disciple who walked on
    // still reads as past the row, so catching him does not take the tank back to the old waypoint.
    {
        std::size_t dup = 0;
        for (std::size_t i = 0; i + 1 < plan->steps.size(); ++i)
            if (plan->steps[i].kind == PlanStepKind::Move && plan->steps[i + 1].kind == PlanStepKind::Hold &&
                (plan->steps[i + 1].flags & ai::kPlanFlagEscortNpc) &&
                ai::PlanDistance(plan->steps[i].x, plan->steps[i].y, plan->steps[i].z, plan->steps[i + 1].x,
                                 plan->steps[i + 1].y, plan->steps[i + 1].z) <= DungeonRun::kEscortStopYd)
            {
                dup = i;
                break;
            }
        CHECK(dup != 0);
        std::size_t nxt = dup + 1;
        while (nxt < plan->steps.size() &&
               ai::PlanDistance(plan->steps[nxt].x, plan->steps[nxt].y, plan->steps[nxt].z, plan->steps[dup].x,
                                plan->steps[dup].y, plan->steps[dup].z) <= DungeonRun::kEscortStopYd)
            ++nxt;
        CHECK(nxt < plan->steps.size());
        float const dx = plan->steps[nxt].x - plan->steps[dup].x;
        float const dy = plan->steps[nxt].y - plan->steps[dup].y;
        float const d = std::sqrt(dx * dx + dy * dy);
        World w2;
        Run at2;
        ReadAt(plan, dup, w2, at2);
        w2.mobs.clear();
        Mob npc;
        npc.handle = 8021;
        npc.entry = 3678;
        npc.x = plan->steps[nxt].x + dx / d * 10.0f;
        npc.y = plan->steps[nxt].y + dy / d * 10.0f;
        npc.z = plan->steps[nxt].z;
        w2.mobs.push_back(npc);
        w2.x = plan->steps[nxt].x;
        w2.y = plan->steps[nxt].y;
        w2.z = plan->steps[nxt].z;
        Facts g = readNow(w2, at2);
        CHECK(g.eventNpcRead && g.eventNpcAlive);
        Tick(at2, g, 1000);
        CHECK(at2.step > dup);                  // the repeated point is no reason to walk back
        CHECK(at2.state == State::Running);
    }

    // A moving escort and a lead that does not move: routine retargets must not erase the stall clock, or the follow
    // would hold the step forever while the NPC walks on.
    {
        World w2;
        Run at2;
        ReadAt(plan, road, w2, at2);
        w2.mobs.clear();
        Mob npc;
        npc.handle = 8022;
        npc.entry = 3678;
        npc.x = w2.x;
        npc.y = w2.y + 60.0f;
        npc.z = w2.z;
        w2.mobs.push_back(npc);
        Tick(at2, readNow(w2, at2), 1000);      // the follow starts
        CHECK(at2.escortWalkOn);
        int t = 0;
        for (; t < 40 && at2.state == State::Running && at2.escortWalkOn; ++t)
        {
            w2.mobs[0].y += 3.0f;               // the escort walks on, the lead does not
            Tick(at2, readNow(w2, at2), 1000);
        }
        CHECK(t < 40 && !at2.escortWalkOn);
        CHECK(at2.state == State::Running);
    }
}

// The escort anchor beats the plan's move points while the event is on: a row that stands beyond the NPC is not walked
// before he comes to it, the follow takes the lead after him instead, and a row beside him is walked as before.
void TestEscortAnchorBeatsTheRow(ai::DungeonPlan const* plan)
{
    std::size_t const row = plan->steps.size() - 4;      // the leg-29 walk to the ritual point
    CHECK(row > 5);
    PlanStep const& point = plan->steps[row];
    PlanStep const& behind = plan->steps[row - 5];       // a road point the escort may stand at
    float const apart = ai::PlanDistance(point.x, point.y, point.z, behind.x, behind.y, behind.z);
    CHECK(apart > 40.0f);
    auto readNow = [](World& w, Run& at)
    {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    auto takeMove = [](std::string const& order, float& x, float& y, float& z)
    {
        std::istringstream os(order);
        std::string verb;
        return (os >> verb >> x >> y >> z) && verb == "move";
    };

    // The party beside the NPC, the row's point 70+ yd beyond him: the row is not walked (the lead waits with him).
    {
        World w;
        Run at = Start(plan, row);
        w.Prepare(at);
        w.x = behind.x + 3.0f;
        w.y = behind.y;
        w.z = behind.z;
        w.mobs.clear();
        Mob npc;
        npc.handle = 8101;
        npc.entry = 3678;
        npc.x = behind.x;
        npc.y = behind.y;
        npc.z = behind.z;
        w.mobs.push_back(npc);
        Facts f = readNow(w, at);
        CHECK(f.eventNpcRead && f.eventNpcAlive);
        std::string const order = Tick(at, f, 1000);
        CHECK(order.empty());
        CHECK(at.note.find("yd from the escort") != std::string::npos);
        CHECK(at.step == row);
    }

    // The lead at the row's point with the NPC 70+ yd behind: the follow walks back to him, never on to the row's walk.
    {
        World w;
        Run at = Start(plan, row);
        w.Prepare(at);
        w.x = point.x;
        w.y = point.y;
        w.z = point.z;
        w.mobs.clear();
        Mob npc;
        npc.handle = 8102;
        npc.entry = 3678;
        npc.x = behind.x;
        npc.y = behind.y;
        npc.z = behind.z;
        w.mobs.push_back(npc);
        std::string const order = Tick(at, readNow(w, at), 1000);
        float tx = 0.0f, ty = 0.0f, tz = 0.0f;
        CHECK(takeMove(order, tx, ty, tz));
        CHECK(ai::PlanDistance(tx, ty, tz, npc.x, npc.y, npc.z) <= DungeonRun::kEscortStopYd + 0.5f);
        CHECK(ai::PlanDistance(tx, ty, tz, point.x, point.y, point.z) > 40.0f);
        CHECK(at.step == row);
    }

    // The row's point beside the NPC: it is walked, as before (the anchor does not hold the party at his side).
    {
        World w;
        Run at = Start(plan, row);
        w.Prepare(at);
        w.mobs.clear();
        Mob npc;
        npc.handle = 8103;
        npc.entry = 3678;
        npc.x = point.x + 10.0f;
        npc.y = point.y;
        npc.z = point.z;
        w.mobs.push_back(npc);
        w.x = npc.x - 3.0f;
        w.y = npc.y;
        w.z = npc.z;
        std::string const order = Tick(at, readNow(w, at), 1000);
        float tx = 0.0f, ty = 0.0f, tz = 0.0f;
        CHECK(takeMove(order, tx, ty, tz));
        CHECK(ai::PlanDistance(tx, ty, tz, point.x, point.y, point.z) <= 1.0f);
    }
}

// The escort event outlives the plan: a run that reached its last step or its until stop with the NPC alive holds in
// escort mode (guard and follow) until the event ends (his despawn, his death or kEscortWaitMaxMs), and only then is done.
void TestEscortWaitPastThePlan(ai::DungeonPlan const* plan)
{
    auto readNow = [](World& w, Run& at)
    {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    std::size_t firstHold = plan->steps.size();
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && (plan->steps[i].flags & ai::kPlanFlagEscortNpc))
        {
            firstHold = i;
            break;
        }
    CHECK(firstHold < plan->steps.size());
    std::size_t lastHold = plan->steps.size();
    for (std::size_t i = plan->steps.size(); i-- > 0;)
        if (plan->steps[i].kind == PlanStepKind::Hold && (plan->steps[i].flags & ai::kPlanFlagEscortNpc))
        {
            lastHold = i;
            break;
        }
    CHECK(lastHold < plan->steps.size());

    // The plan's last step ends with the event still on: the run does not end, it holds in escort mode with the event's
    // NPC, and an attacker on him is still the guard's order there. The party is out of combat (nothing of it attacked):
    // the live hold at step 300, where a unit on the NPC alone left the party standing until it killed him.
    {
        World w;
        Run at = Start(plan, plan->steps.size() - 1);
        DungeonRun::NextStep(at, "the plan's last step is done");
        CHECK(at.state == State::Running);
        CHECK(at.escortWait);
        CHECK(at.step >= plan->steps.size());
        PlanStep const& hold = plan->steps[lastHold];
        w.x = hold.x;
        w.y = hold.y;
        w.z = hold.z;
        w.mobs.clear();
        Mob npc;
        npc.handle = 8201;
        npc.entry = 3678;
        npc.x = w.x + 30.0f;
        npc.y = w.y;
        npc.z = w.z;
        w.mobs.push_back(npc);
        Mob attacker;
        attacker.handle = 8202;
        attacker.entry = 5763;
        attacker.x = npc.x + 1.0f;
        attacker.y = npc.y;
        attacker.z = npc.z;
        attacker.engaged = true;
        attacker.victim = npc.handle;
        w.mobs.push_back(attacker);
        Facts f = readNow(w, at);
        CHECK(f.eventNpcRead && f.eventNpcAlive);
        std::string const order = Tick(at, f, 1000);
        CHECK(order.rfind("attack ", 0) == 0);
        CHECK(order.find(std::to_string(attacker.handle)) != std::string::npos);
        CHECK(at.state == State::Running && at.escortWait);
    }

    // The follow in the wait: the NPC 40 yd ahead takes the lead after him.
    {
        World w;
        Run at = Start(plan, plan->steps.size() - 1);
        DungeonRun::NextStep(at, "the plan's last step is done");
        PlanStep const& hold = plan->steps[lastHold];
        w.x = hold.x;
        w.y = hold.y;
        w.z = hold.z;
        w.mobs.clear();
        Mob npc;
        npc.handle = 8211;
        npc.entry = 3678;
        npc.x = w.x + 40.0f;
        npc.y = w.y;
        npc.z = w.z;
        w.mobs.push_back(npc);
        std::string const order = Tick(at, readNow(w, at), 1000);
        CHECK(order.rfind("move ", 0) == 0);
        CHECK(at.escortWalkOn);
    }

    // His despawn (the event's own end: gone, no corpse, for kEscortNpcGoneMs) finishes the run.
    {
        World w;
        Run at = Start(plan, plan->steps.size() - 1);
        DungeonRun::NextStep(at, "the plan's last step is done");
        PlanStep const& hold = plan->steps[lastHold];
        w.x = hold.x;
        w.y = hold.y;
        w.z = hold.z;
        w.mobs.clear();
        for (std::uint32_t t = 0; t + 1 < DungeonRun::kEscortNpcGoneMs / 1000u; ++t)
        {
            CHECK(at.state == State::Running);
            CHECK(at.escortWait);
            Tick(at, readNow(w, at), 1000);
        }
        Tick(at, readNow(w, at), 1000);          // the read that reaches kEscortNpcGoneMs
        CHECK(!at.escortWait);
        CHECK(at.state == State::Done);
        CHECK(at.note.find("gone") != std::string::npos);
    }

    // His death in the wait fails the event as it does on its steps: a pause that names him (from his own entry, not a
    // plan fixed string), never `done`; the run goes back to the gossip that starts it, as on any other step.
    {
        World w;
        Run at = Start(plan, plan->steps.size() - 1);
        DungeonRun::NextStep(at, "the plan's last step is done");
        PlanStep const& hold = plan->steps[lastHold];
        w.x = hold.x;
        w.y = hold.y;
        w.z = hold.z;
        w.mobs.clear();
        w.names[3678] = "Elder Naralex";            // the note follows the world's entry name, not a fixed one
        Mob npc;
        npc.handle = 8221;
        npc.entry = 3678;
        npc.x = w.x + 20.0f;
        npc.y = w.y;
        npc.z = w.z;
        npc.alive = false;
        w.mobs.push_back(npc);
        Tick(at, readNow(w, at), 1000);
        CHECK(!at.escortWait);
        CHECK(at.state == State::Paused);
        CHECK(at.state != State::Done);
        CHECK(at.note.find("event failed") != std::string::npos);
        CHECK(at.note.find("Elder Naralex") != std::string::npos);
        CHECK(at.note.find("Disciple of Naralex") == std::string::npos);
        CHECK(at.note.find("dead or gone") != std::string::npos);
        CHECK(plan->steps[at.step].kind == PlanStepKind::Gossip);
    }

    // An end that never comes is bounded: the wait ends the run after kEscortWaitMaxMs.
    {
        World w;
        Run at = Start(plan, plan->steps.size() - 1);
        DungeonRun::NextStep(at, "the plan's last step is done");
        PlanStep const& hold = plan->steps[lastHold];
        w.x = hold.x;
        w.y = hold.y;
        w.z = hold.z;
        w.mobs.clear();
        Mob npc;
        npc.handle = 8231;
        npc.entry = 3678;
        npc.x = w.x + 5.0f;
        npc.y = w.y;
        npc.z = w.z;
        w.mobs.push_back(npc);
        at.escortWaitMs = DungeonRun::kEscortWaitMaxMs - 1000u;
        Tick(at, readNow(w, at), 1000);
        CHECK(!at.escortWait);
        CHECK(at.state == State::Done);
    }

    // The until stop is the wait's, not a done: the run holds where it stopped with the event still on.
    {
        World w;
        Run at = Start(plan, firstHold);
        at.untilStep = firstHold;
        at.untilText = "step " + std::to_string(firstHold + 1);
        PlanStep const& hold = plan->steps[firstHold];
        w.x = hold.x;
        w.y = hold.y;
        w.z = hold.z;
        w.mobs.clear();
        Mob npc;
        npc.handle = 8241;
        npc.entry = 3678;
        npc.x = w.x + 30.0f;
        npc.y = w.y;
        npc.z = w.z;
        w.mobs.push_back(npc);
        Mob attacker;
        attacker.handle = 8242;
        attacker.entry = 3636;
        attacker.x = npc.x + 1.0f;
        attacker.y = npc.y;
        attacker.z = npc.z;
        attacker.engaged = true;
        attacker.victim = npc.handle;
        w.mobs.push_back(attacker);
        Tick(at, readNow(w, at), 1000);          // reaches the until stop: the wait begins
        CHECK(at.state == State::Running);
        CHECK(at.escortWait);
        std::string const order = Tick(at, readNow(w, at), 1000);
        CHECK(order.rfind("attack ", 0) == 0);
        CHECK(order.find(std::to_string(attacker.handle)) != std::string::npos);
        CHECK(at.state == State::Running && at.escortWait);
        CHECK(at.step == firstHold);
    }
}

// The escort event does not end with its last hold: the boss row right after it (WC: Mutanus comes after the ritual waves)
// still reads and guards its NPC, so a Disciple who draws a unit during the boss fight is defended there, and his death
// fails the event instead of leaving a later wait to mistake a missing corpse for his despawn.
void TestEscortTrackedOnTheBossRow(ai::DungeonPlan const* plan)
{
    auto readNow = [](World& w, Run& at)
    {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    std::size_t lastHold = plan->steps.size();
    for (std::size_t i = plan->steps.size(); i-- > 0;)
        if (plan->steps[i].kind == PlanStepKind::Hold && (plan->steps[i].flags & ai::kPlanFlagEscortNpc))
        {
            lastHold = i;
            break;
        }
    CHECK(lastHold < plan->steps.size());
    std::size_t bossRow = plan->steps.size();
    for (std::size_t i = lastHold + 1; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Boss)
        {
            bossRow = i;
            break;
        }
    CHECK(bossRow < plan->steps.size());

    // The party walks the escort to its last hold (the tick there has the event on), whose end hands the run to the boss row.
    auto toTheBossRow = [&plan, &readNow, lastHold, bossRow](World& w, Run& at)
    {
        PlanStep const& hold = plan->steps[lastHold];
        at = Start(plan, lastHold);
        w.x = hold.x;
        w.y = hold.y;
        w.z = hold.z;
        w.mobs.clear();
        Mob npc;
        npc.handle = 8601;
        npc.entry = 3678;
        npc.x = w.x + 2.0f;
        npc.y = w.y;
        npc.z = w.z;
        w.mobs.push_back(npc);
        Tick(at, readNow(w, at), 1000);
        CHECK(at.state == State::Running);
        if (at.step == lastHold)
            NextStep(at, "the wave's units are down");
        CHECK(at.step == bossRow);
    };

    // A unit on the Disciple during the boss row is still the guard's: he is read there and the party goes at it.
    {
        World w;
        Run at;
        toTheBossRow(w, at);
        Mob attacker;
        attacker.handle = 8602;
        attacker.entry = 3636;
        attacker.x = w.mobs[0].x + 1.0f;
        attacker.y = w.mobs[0].y;
        attacker.z = w.mobs[0].z;
        attacker.engaged = true;
        attacker.victim = 8601;
        w.mobs.push_back(attacker);
        Facts f = readNow(w, at);
        CHECK(f.eventNpcRead && f.eventNpcAlive);
        std::string const order = Tick(at, f, 1000);
        CHECK(order.rfind("attack ", 0) == 0);
        CHECK(order.find("8602") != std::string::npos);
        CHECK(at.state == State::Running);
    }

    // His death there fails the event as on any of its own steps: a pause that names him, never the run's own end.
    {
        World w;
        Run at;
        toTheBossRow(w, at);
        w.mobs[0].alive = false; // his corpse
        Tick(at, readNow(w, at), 1000);
        CHECK(at.state == State::Paused);
        CHECK(!at.escortWait);
        CHECK(at.note.find("event failed") != std::string::npos);
    }

    // The follow stays the event's own rows': the NPC 40 yd on does not take the lead off the boss row (its own walk to
    // the boss is not the escort's).
    {
        World w;
        Run at;
        toTheBossRow(w, at);
        w.mobs[0].x = w.x + 40.0f;
        w.mobs[0].y = w.y;
        std::string const order = Tick(at, readNow(w, at), 1000);
        CHECK(!at.escortWalkOn);
        std::istringstream os(order);
        std::string verb;
        float tx = 0.0f, ty = 0.0f, tz = 0.0f;
        if (os >> verb >> tx >> ty >> tz && verb == "move")
            CHECK(ai::PlanDistance(tx, ty, tz, w.mobs[0].x, w.mobs[0].y, w.mobs[0].z) > DungeonRun::kEscortStopYd + 0.5f);
    }
}

// A wait past the plan (EscortWaitDue: no plan row left, Current(r) null) is a pause like any other, and `.bot run resume`
// goes on from it: the wait has no row to reset and no route to regroup, so it resumes where it stands (Running, the
// event's guard on its NPC again). Without it a pause during the wait left the escort script running unprotected with no
// way back; a skip still ends it by hand.
void TestEscortWaitResumesFromAPause(ai::DungeonPlan const* plan)
{
    auto readNow = [](World& w, Run& at)
    {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    World w;
    Run at = Start(plan, plan->steps.size() - 1);
    NextStep(at, "the plan's last step is done");
    CHECK(at.escortWait);
    CHECK(at.state == State::Running);
    PlanStep const& row = plan->steps[plan->steps.size() - 1];
    w.x = row.x;
    w.y = row.y;
    w.z = row.z;
    w.mobs.clear();
    Mob npc;
    npc.handle = 8701;
    npc.entry = 3678;
    npc.x = w.x + 10.0f;
    npc.y = w.y;
    npc.z = w.z;
    w.mobs.push_back(npc);
    Mob attacker;
    attacker.handle = 8702;
    attacker.entry = 3636;
    attacker.x = npc.x + 1.0f;
    attacker.y = npc.y;
    attacker.z = npc.z;
    attacker.engaged = true;
    attacker.victim = 8701;
    w.mobs.push_back(attacker);
    {
        std::string const order = Tick(at, readNow(w, at), 1000);
        CHECK(order.rfind("attack ", 0) == 0);
        CHECK(order.find("8702") != std::string::npos);
    }
    // The player's pause holds the wait, and its own ticks send nothing.
    PausePlayer(at, "player order (cmd follow): .bot run resume to go on");
    CHECK(at.state == State::Paused && at.escortWait);
    CHECK(Tick(at, readNow(w, at), 1000).empty());
    // The resume: Running again, no row to reset, no regroup, and the guard's order goes out on the next tick.
    LeadSpot spot;
    spot.read = true;
    spot.alive = true;
    spot.onPlanMap = true;
    spot.x = w.x;
    spot.y = w.y;
    spot.z = w.z;
    std::string refusal;
    CHECK(ResumeChecked(at, spot, refusal));
    CHECK(refusal.empty());
    CHECK(at.state == State::Running && at.escortWait);
    CHECK(!at.regroup);
    CHECK(!at.walkBackDue);
    CHECK(!Current(at));
    // The guard's order goes out again: the pause dropped its focus, so the damage line takes the unit on him.
    std::string const order = Tick(at, readNow(w, at), 1000);
    CHECK(order.rfind("focus ", 0) == 0 || order.rfind("attack ", 0) == 0);
    CHECK(order.find("8702") != std::string::npos);
    // A skip still ends the wait (and the run) by hand.
    CHECK(Skip(at));
    CHECK(at.state == State::Done && !at.escortWait);

    // A wait entered at the `until` stop keeps its row (StopAtUntil -> BeginEscortWait): a resume is the wait's all the
    // same, the row stays and nothing regroups.
    {
        std::size_t holdAt = 0;
        for (std::size_t i = 0; i < plan->steps.size(); ++i)
            if (plan->steps[i].kind == PlanStepKind::Hold && (plan->steps[i].flags & ai::kPlanFlagEscortNpc))
            {
                holdAt = i;
                break;
            }
        Run at2 = Start(plan, holdAt);
        at2.untilStep = holdAt;
        at2.untilText = "step " + std::to_string(holdAt + 1);
        DungeonRun::BeginEscortWait(at2);
        CHECK(at2.escortWait && at2.step == holdAt);
        PausePlayer(at2, "player order (cmd follow): .bot run resume to go on");
        CHECK(at2.state == State::Paused && at2.escortWait);
        LeadSpot spot2;
        spot2.read = true;
        spot2.alive = true;
        spot2.onPlanMap = true;
        std::string refusal2;
        CHECK(ResumeChecked(at2, spot2, refusal2) && refusal2.empty());
        CHECK(at2.state == State::Running && at2.escortWait);
        CHECK(at2.step == holdAt);
        CHECK(!at2.regroup);
    }
}

// A member still far behind when the escort's last walk row ends is brought in at the wave hold too: the row before the
// hold is reached (the party stands beside the NPC), and the healer, then 40 yd out, still gets its own walk.
void TestEscortMemberCatchUpAtWave(ai::DungeonPlan const* plan)
{
    std::size_t dup = 0;
    for (std::size_t i = 0; i + 1 < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Move && plan->steps[i + 1].kind == PlanStepKind::Hold &&
            (plan->steps[i + 1].flags & ai::kPlanFlagEscortNpc) &&
            ai::PlanDistance(plan->steps[i].x, plan->steps[i].y, plan->steps[i].z, plan->steps[i + 1].x,
                             plan->steps[i + 1].y, plan->steps[i + 1].z) <= DungeonRun::kEscortStopYd)
        {
            dup = i;
            break;
        }
    CHECK(dup != 0);
    World w;
    Run at;
    ReadAt(plan, dup, w, at);
    w.mobs.clear();
    Mob npc;
    npc.handle = 8031;
    npc.entry = 3678;
    npc.x = plan->steps[dup].x;
    npc.y = plan->steps[dup].y;
    npc.z = plan->steps[dup].z;
    w.mobs.push_back(npc);
    w.x = npc.x + 5.0f;
    w.y = npc.y;
    w.z = npc.z;
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    // The healer is already 40 yd behind when the row is covered and stays there: its catch-up goes out, the row waits
    // for it (bounded, so a member who cannot path does not hold the escort), and the wave does not start with it lost
    // before the wait runs out.
    auto readBehind = [&]() {
        Facts f = readNow(w, at);
        for (MemberFact& m : f.members)
            if (m.name == "Mpriest")
            {
                m.x = w.x;
                m.y = w.y - 40.0f;
                m.z = w.z;
            }
        return f;
    };
    bool walked = false;
    for (int t = 0; t < 3 && !walked && at.step == dup; ++t)
        walked = Tick(at, readBehind(), 1000).rfind("walk Mpriest", 0) == 0;
    CHECK(walked);
    CHECK(at.step == dup);                      // the order went out before the row was left
    for (int t = 0; t < 3; ++t)
        Tick(at, readBehind(), 1000);           // ordered, not arrived (the NPC stands still: no re-send)
    CHECK(at.step == dup);                      // the row still waits: the healer is 40 yd out
    for (int t = 0; t < 10 && at.step == dup; ++t)
        Tick(at, readBehind(), 1000);
    CHECK(at.step == dup + 1);                  // the wait is bounded; the hold begins
}

// Every member the escort NPC left behind walks to him by its own path (WalkOrder), one a tick, on the event's walk legs:
// following the lead alone leaves a bot taken by its own fight behind (the ritual walk's tank and healer 100 yd back).
void TestEscortMembersWalkOnTheWalk(ai::DungeonPlan const* plan)
{
    std::size_t road = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].leg == 29 && plan->steps[i].kind == PlanStepKind::Move)
        {
            road = i;
            break;
        }
    CHECK(road != 0);
    World w;
    Run at;
    ReadAt(plan, road, w, at);
    w.mobs.clear();
    Mob disciple;
    disciple.handle = 8051;
    disciple.entry = 3678;
    disciple.x = w.x;
    disciple.y = w.y + 40.0f;
    disciple.z = w.z;
    w.mobs.push_back(disciple);
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        // The four bots 60 yd behind the NPC, the lead 40: they are not beside the lead any more.
        for (std::size_t i = 1; i < f.members.size(); ++i)
        {
            MemberFact& m = f.members[i];
            m.x = w.x + float(i) * 2.0f;
            m.y = w.y - 20.0f;
            m.z = w.z;
            m.yd = std::sqrt(float(i) * float(i) * 4.0f + 400.0f);
        }
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    std::set<std::string> walked;
    for (int t = 0; t < 8; ++t)
    {
        std::string const order = Tick(at, readNow(w, at), 1000);
        if (order.rfind("walk ", 0) != 0)
            continue;
        std::istringstream os(order);
        std::string verb, bot;
        os >> verb >> bot;
        walked.insert(bot);
    }
    CHECK(walked.count("Mpriest"));
    CHECK(walked.count("Mdpsa"));
    CHECK(walked.count("Mdpsb"));
    CHECK(walked.count("Mdpsc"));
    CHECK(walked.count("Mtank") == 0);          // the lead is walked by the follow's own move

    // A refused catch-up is not lost: its stored point is dropped and the member is tried again after the order
    // spacing, with the NPC standing still (the point's own bound would never come due).
    {
        World w2;
        Run at2;
        ReadAt(plan, road, w2, at2);
        w2.mobs.clear();
        Mob npc;
        npc.handle = 8052;
        npc.entry = 3678;
        npc.x = w2.x;
        npc.y = w2.y + 40.0f;
        npc.z = w2.z;
        w2.mobs.push_back(npc);
        auto read2 = [](World& w, Run& at) {
            Facts f;
            BuildPartyFacts(f, w);
            for (std::size_t i = 1; i < f.members.size(); ++i)
            {
                MemberFact& m = f.members[i];
                m.x = w.x;
                m.y = w.y - 20.0f;
                m.z = w.z;
                m.yd = 20.0f;
            }
            fx::LeadView lead;
            lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
            DungeonRun::MoveProbeCache probe;
            fx::ReadStepFacts(f, at, lead, probe, w);
            return f;
        };
        std::string firstWalk;
        for (int t = 0; t < 6 && firstWalk.empty(); ++t)
        {
            std::string const order = Tick(at2, read2(w2, at2), 1000);
            if (order.rfind("walk ", 0) == 0)
                firstWalk = order;
        }
        CHECK(firstWalk.rfind("walk Mpriest", 0) == 0);
        DungeonRun::OrderRefused(at2, firstWalk, "refused:unreachable");
        int again = 0;
        for (int t = 0; t < 6; ++t)
            again += Tick(at2, read2(w2, at2), 1000).rfind("walk Mpriest", 0) == 0 ? 1 : 0;
        CHECK(again >= 1);
    }
}

// The rest waits while the escort walks on: a fight ends at 40 % health and the NPC walks 40 yd ahead, so no rest
// starts (the party follows him); when he stands still beside the party at a hold, the rest owed from the fight runs.
void TestEscortRestWaitsForTheWalk(ai::DungeonPlan const* plan)
{
    std::size_t road = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].leg == 29 && plan->steps[i].kind == PlanStepKind::Move)
        {
            road = i;
            break;
        }
    CHECK(road != 0);
    World w;
    Run at;
    ReadAt(plan, road, w, at);
    w.mobs.clear();
    Mob npc;
    npc.handle = 8101;
    npc.entry = 3678;
    npc.x = w.x;
    npc.y = w.y + 40.0f;
    npc.z = w.z;
    w.mobs.push_back(npc);
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        f.minHealthPct = 40;                        // the fight just ended at 40 %: the rest lines are due
        return f;
    };
    // The fight ended: the run owes a rest, but the NPC walked 40 yd on, so the party follows him instead.
    at.fighting = true;
    std::string const first = Tick(at, readNow(w, at), 1000);
    CHECK(at.restDue);
    CHECK(at.phase != Phase::Rest);
    CHECK(first.rfind("move ", 0) == 0);
    // He keeps walking: the rest stays owed and never starts beside him.
    for (int t = 0; t < 5; ++t)
    {
        w.mobs[0].y += 3.0f;
        Tick(at, readNow(w, at), 1000);
        CHECK(at.phase != Phase::Rest);
        CHECK(at.restDue);
    }
    // A hold: he stands still beside the party, and the rest owed from the fight runs there.
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 &&
            plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    World hw;
    Run hat;
    ReadAt(plan, vipers, hw, hat);
    hw.mobs.clear();
    Mob still;
    still.handle = 8103;
    still.entry = 3678;
    still.x = hw.x + 2.0f;
    still.y = hw.y;
    still.z = hw.z;
    hw.mobs.push_back(still);
    // The hold hands the run back to Begin (its wave died): the next row is walked, and the rest runs when the walk
    // arrives with the NPC standing still beside the party.
    DungeonRun::NextStep(hat, "the wave died");
    auto applyMove = [](World& w, std::string const& order) {
        std::istringstream os(order);
        std::string verb;
        float tx = 0, ty = 0, tz = 0;
        if (!(os >> verb >> tx >> ty >> tz) || verb != "move")
            return;
        float const dx = tx - w.x, dy = ty - w.y, dz = tz - w.z;
        float const d = std::sqrt(dx * dx + dy * dy);
        if (d > 0.5f)
        {
            float const st = std::min(14.0f, d);
            w.x += dx / d * st;
            w.y += dy / d * st;
            w.z += dz / std::max(1.0f, d) * st;
        }
    };
    int restOrders = 0;
    for (int t = 0; t < 10 && hat.phase != Phase::Rest; ++t)
    {
        std::string const order = Tick(hat, readNow(hw, hat), 1000);
        restOrders += order.rfind("rest", 0) == 0 ? 1 : 0;
        if (order.rfind("move ", 0) == 0)
            applyMove(hw, order);
        else if (hat.phase == Phase::Walk)
        {
            char point[64];
            std::snprintf(point, sizeof point, "move %.1f %.1f %.1f", hat.walkX, hat.walkY, hat.walkZ);
            applyMove(hw, point);
        }
    }
    CHECK(hat.phase == Phase::Rest);
    CHECK(restOrders >= 1);
    CHECK(!hat.restDue);
}

// A catch-up walk the host keeps refusing is capped per member per step: after five tries the member is left behind
// with a note, not walked every 2 s for the rest of the leg; the next step gives it its tries again.
void TestEscortMemberWalkCap(ai::DungeonPlan const* plan)
{
    std::size_t road = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].leg == 29 && plan->steps[i].kind == PlanStepKind::Move)
        {
            road = i;
            break;
        }
    CHECK(road != 0);
    World w;
    Run at;
    ReadAt(plan, road, w, at);
    w.mobs.clear();
    Mob npc;
    npc.handle = 8102;
    npc.entry = 3678;
    npc.x = w.x;
    npc.y = w.y + 40.0f;
    npc.z = w.z;
    w.mobs.push_back(npc);
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        // Only Mpriest is out of the escort's reach: the other bots stand beside the NPC.
        for (std::size_t i = 1; i < f.members.size(); ++i)
        {
            MemberFact& m = f.members[i];
            if (m.name == "Mpriest")
            {
                m.x = w.x;
                m.y = w.y - 10.0f;
                m.z = w.z;
                m.yd = 10.0f;
            }
            else
            {
                m.x = w.mobs[0].x + float(i);
                m.y = w.mobs[0].y - 5.0f;
                m.z = w.z;
                m.yd = 40.0f;
            }
        }
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    int tries = 0;
    std::string lastNote;
    for (int t = 0; t < 60 && tries < int(DungeonRun::kEscortMemberWalkTries); ++t)
    {
        std::string const order = Tick(at, readNow(w, at), 1000);
        if (order.rfind("walk Mpriest", 0) != 0)
            continue;
        ++tries;
        DungeonRun::OrderRefused(at, order, "refused:unreachable");
        lastNote = at.note;
    }
    CHECK(tries == int(DungeonRun::kEscortMemberWalkTries));
    CHECK(lastNote.find("left behind") != std::string::npos);
    auto const capped = at.escortMemberRefusals.find("Mpriest");
    CHECK(capped != at.escortMemberRefusals.end() && capped->second == DungeonRun::kEscortMemberWalkTries);
    // The rest of the step: no walk at the member any more.
    int again = 0;
    for (int t = 0; t < 15; ++t)
        again += Tick(at, readNow(w, at), 1000).rfind("walk Mpriest", 0) == 0 ? 1 : 0;
    CHECK(again == 0);
    // A new step gives it its tries again.
    DungeonRun::ResetStep(at);
    int retried = 0;
    for (int t = 0; t < 6 && retried == 0; ++t)
        retried += Tick(at, readNow(w, at), 1000).rfind("walk Mpriest", 0) == 0 ? 1 : 0;
    CHECK(retried == 1);
}

// An escort hold's read covers the spot as well as the NPC: a wave unit left at the spot (a pet pull) is read while
// the party stands with the Disciple 130 yd on, so an empty list cannot call the wave dead.
void TestEscortHoldReadsTheSpot(ai::DungeonPlan const* plan)
{
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 &&
            plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    PlanStep const& hold = plan->steps[vipers];
    World w;
    Run at;
    ReadAt(plan, vipers, w, at);
    w.mobs.clear();
    Mob npc;
    npc.handle = 8061;
    npc.entry = 3678;
    npc.x = hold.x;
    npc.y = hold.y + 130.0f;
    npc.z = hold.z;
    w.mobs.push_back(npc);
    Mob wave;
    wave.handle = 8062;
    wave.entry = 5755;
    wave.x = hold.x;
    wave.y = hold.y;
    wave.z = hold.z;
    w.mobs.push_back(wave);
    w.x = npc.x;
    w.y = npc.y;
    w.z = npc.z;
    Facts f;
    BuildPartyFacts(f, w);
    fx::LeadView lead;
    lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
    DungeonRun::MoveProbeCache probe;
    fx::ReadStepFacts(f, at, lead, probe, w);
    CHECK(f.eventNpcRead && f.eventNpcAlive);
    CHECK(f.holdUnitsRead);                     // the spot's area is in the scan too
    bool waveRead = false;
    for (UnitFact const& u : f.units)
        waveRead = waveRead || u.guid == 8062;
    CHECK(waveRead);
}

// A live attacker of the escort NPC is the event's wherever it stands, even outside the row's radius and the NPC's: it is
// read (the event cannot be called dead while it still targets him) and the started hold does not end.
void TestEscortAttackerOutsideRadii(ai::DungeonPlan const* plan)
{
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 &&
            plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    PlanStep const& hold = plan->steps[vipers];
    World w;
    Run at;
    ReadAt(plan, vipers, w, at);
    w.mobs.clear();
    Mob npc;
    npc.handle = 8071;
    npc.entry = 3678;
    npc.x = hold.x + 2.0f;
    npc.y = hold.y;
    npc.z = hold.z;
    w.mobs.push_back(npc);
    Mob attacker;
    attacker.handle = 8072;
    attacker.entry = 3636;                      // not a row unit: it is read only as the NPC's attacker
    attacker.x = npc.x + 60.0f;
    attacker.y = npc.y;
    attacker.z = npc.z;
    attacker.engaged = true;
    attacker.victim = npc.handle;
    w.mobs.push_back(attacker);
    at.eventStarted = true;
    Facts f;
    BuildPartyFacts(f, w);
    fx::LeadView lead;
    lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
    DungeonRun::MoveProbeCache probe;
    fx::ReadStepFacts(f, at, lead, probe, w);
    CHECK(f.eventNpcRead && f.eventNpcAlive);
    bool read = false;
    for (UnitFact const& u : f.units)
        read = read || (u.guid == 8072 && u.victimNpc);
    CHECK(read);
    Tick(at, f, 1000);
    CHECK(at.step == vipers);                   // a live attacker keeps the hold open
}

// The escort NPC's death is seen on the event's walk legs, not only at its holds: a corpse stops the run on the tick it
// is read, and an absence stops it after its grace with the same note.
void TestEscortNpcDiesOnTheWalk(ai::DungeonPlan const* plan)
{
    std::size_t road = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].leg == 29 && plan->steps[i].kind == PlanStepKind::Move)
        {
            road = i;
            break;
        }
    CHECK(road != 0);
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    // A corpse on the road: the run stops on the tick it is read.
    {
        World w;
        Run at;
        ReadAt(plan, road, w, at);
        w.mobs.clear();
        Mob dead;
        dead.handle = 8101;
        dead.entry = 3678;
        dead.alive = false;
        dead.x = w.x + 5.0f;
        dead.y = w.y + 5.0f;
        dead.z = w.z;
        w.mobs.push_back(dead);
        Facts f = readNow(w, at);
        CHECK(f.eventNpcRead && !f.eventNpcAlive && f.eventNpcCorpse);
        Tick(at, f, 1000);
        CHECK(at.state == State::Paused);
        CHECK(at.note.find("Disciple of Naralex") != std::string::npos);
        CHECK(at.note.find("dead or gone") != std::string::npos);
        CHECK(plan->steps[at.step].kind == PlanStepKind::Gossip);
    }
    // No corpse and nothing alive in the read's reach (a scan that covered no part of his road): the grace runs across
    // the walk's steps, and the run stops after it.
    {
        World w;
        Run at;
        ReadAt(plan, road, w, at);
        w.mobs.clear();
        Facts f = readNow(w, at);
        CHECK(f.eventNpcRead && !f.eventNpcAlive && !f.eventNpcCorpse);
        for (int t = 0; t < 12 && at.state == State::Running; ++t)
            Tick(at, readNow(w, at), 1000);
        CHECK(at.state == State::Paused);
        CHECK(at.note.find("dead or gone") != std::string::npos);
    }
}


// A unit on the escort NPC goes before the party's own group: the hold's pull takes it first (the tank's pullback), and in
// a fight the guard sends the tank at it before its own pick-up of the pack the party is fighting.
void TestEscortNpcAttackerFirst(ai::DungeonPlan const* plan)
{
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 &&
            plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    PlanStep const& hold = plan->steps[vipers];
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    auto arm = [&](World& w, bool npcAttacked) {
        w.mobs.clear();
        Mob disciple;
        disciple.handle = 7800;
        disciple.entry = 3678;
        disciple.x = hold.x + 2.0f;
        disciple.y = hold.y;
        disciple.z = hold.z;
        w.mobs.push_back(disciple);
        // Another awake unit of the wave, nearer the tank and on a party bot: the old pick would take this one first.
        Mob other;
        other.handle = 7802;
        other.entry = 5755;
        other.x = hold.x + 1.0f;
        other.y = hold.y + 1.0f;
        other.z = hold.z;
        other.engaged = true;
        other.victim = 900;                 // a party bot
        w.mobs.push_back(other);
        Mob wave;
        wave.handle = 7801;
        wave.entry = 5755;
        wave.x = hold.x + 3.0f;
        wave.y = hold.y + 1.0f;
        wave.z = hold.z;
        wave.engaged = true;
        wave.victim = npcAttacked ? disciple.handle : 901;  // the Disciple, or another party bot
        w.mobs.push_back(wave);
    };

    // Out of the fight: the guard takes the unit on the NPC at once, though the one nearer the tank is engaged too, and
    // no pull goes out while one is on him.
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        arm(w, true);
        std::string const order = Tick(at, readNow(w, at), 1000);
        CHECK(order == "attack 7801 Mtank");
        CHECK(at.step == vipers);
        CHECK(at.guardUnitOrders.count(7801) == 1);
    }

    // In a fight: the tank is sent at the unit on the NPC before the guard's own pick-up of the party's pack.
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        arm(w, true);
        Facts f = readNow(w, at);
        f.anyInCombat = true;
        f.leadInCombat = true;
        f.engagedRead = true;
        UnitFact pack;
        pack.guid = 7900;
        pack.entry = 3636;
        pack.distLead = 4.0f;
        pack.distSpot = 4.0f;
        pack.hostile = true;
        pack.attackable = true;
        pack.engaged = true;
        pack.partyHits = true;
        pack.hitsParty = true;
        pack.hitting = true;
        pack.victimHealer = true;           // on the healer: the guard's own first pick
        f.engagedUnits.push_back(pack);
        f.partyAttackers.push_back(pack);
        f.leadIsTank = true;                // the glue's guard read: the lead bot holds its stay
        f.leadStaying = true;
        for (MemberFact& m : f.members)
            m.inCombat = true;
        std::string const order = Tick(at, f, 1000);
        CHECK(order == "attack 7801 Mtank");
    }

    // ... and without a unit on the NPC the same fight sends the tank at its own pick-up instead (the pickup's wait rule
    // keeps the first seconds quiet).
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        arm(w, false);
        Facts f = readNow(w, at);
        f.anyInCombat = true;
        f.leadInCombat = true;
        f.engagedRead = true;
        UnitFact pack;
        pack.guid = 7900;
        pack.entry = 3636;
        pack.distLead = 4.0f;
        pack.distSpot = 4.0f;
        pack.hostile = true;
        pack.attackable = true;
        pack.engaged = true;
        pack.partyHits = true;
        pack.hitsParty = true;
        pack.hitting = true;
        pack.victimHealer = true;
        f.engagedUnits.push_back(pack);
        f.partyAttackers.push_back(pack);
        f.leadIsTank = true;
        f.leadStaying = true;
        for (MemberFact& m : f.members)
            m.inCombat = true;
        std::string order;
        for (int t = 0; t < 6 && order.empty(); ++t)
            order = Tick(at, f, 1000);
        CHECK(order == "attack 7900 Mtank");
        CHECK(order.find("7801") == std::string::npos);
    }

    // A tank held still by a freeze_on_aura row cannot walk to the unit and takes no order that names it: the unit on
    // the NPC goes to the damage line instead (no bot named), at once, even inside the tank's own reach.
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        arm(w, true);
        Facts f = readNow(w, at);
        f.anyInCombat = true;
        f.leadInCombat = true;
        f.engagedRead = true;
        f.leadIsTank = true;
        f.leadStaying = true;
        for (MemberFact& m : f.members)
            m.inCombat = true;
        for (MemberFact& m : f.members)
            if (m.name == "Mtank")
                m.frozen = true;                // the tank is rooted
        std::string const order = Tick(at, f, 1000);
        CHECK(order == "attack 7801");          // no bot named: the damage line, not the rooted tank
        CHECK(at.escortOrderParty);
        CHECK(at.escortPartyOrders[7801] == 1);
        CHECK(at.guardUnitOrders[7801] == 0);
        // The aura gone, the tank's own order goes out on its next spacing, its budget untouched.
        Facts g = f;
        for (MemberFact& m : g.members)
            m.frozen = false;
        std::string tankOrder;
        for (int t = 0; t < 4 && tankOrder.empty(); ++t)
        {
            std::string const o = Tick(at, g, 1000);
            // The damage line's focus on the same unit may take the spacing tick before the tank's own order.
            if (o.find("Mtank") != std::string::npos)
                tankOrder = o;
        }
        CHECK(tankOrder == "attack 7801 Mtank");
        CHECK(at.guardUnitOrders[7801] == 1);
    }

    // The escort's own order is no pick-up: it leaves the guard's budget alone (the healer's attacker still gets it) and it
    // is paced like any other order.
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        arm(w, true);
        Facts f = readNow(w, at);
        f.anyInCombat = true;
        f.leadInCombat = true;
        f.engagedRead = true;
        f.leadIsTank = true;
        f.leadStaying = true;
        for (MemberFact& m : f.members)
            m.inCombat = true;
        CHECK(Tick(at, f, 1000) == "attack 7801 Mtank");
        CHECK(at.guardOrders == 0);
        CHECK(at.guardUnitOrders[7801] == 1);
        // The guard's spacing holds the tank's next order, but the damage line's focus on the same unit goes out:
        // inside the tank's reach only the tank was ordered, and every other bot stayed on the pack's skull.
        CHECK(Tick(at, f, 1000) == "focus 7801");
        CHECK(at.focusGuid == 7801);
    }

    // A unit on the NPC outside the row's radius, and one of another entry (the rows list the wave's own units): both are the
    // hold's while the party follows him, and the guard takes the one nearest him at once (no pull while one is on him).
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        w.mobs.clear();
        Mob disciple;
        disciple.handle = 7810;
        disciple.entry = 3678;
        disciple.x = hold.x;
        disciple.y = hold.y + 80.0f;            // 80 yd past the point: outside its 40 yd radius and the spot's window
        disciple.z = hold.z;
        w.mobs.push_back(disciple);
        Mob viper;
        viper.handle = 7811;
        viper.entry = 5755;
        viper.x = disciple.x + 1.0f;
        viper.y = disciple.y;
        viper.z = disciple.z;
        viper.engaged = true;
        viper.victim = disciple.handle;
        w.mobs.push_back(viper);
        Mob road;                               // a road mob, no row of this hold names it
        road.handle = 7812;
        road.entry = 3636;
        road.x = disciple.x + 2.0f;
        road.y = disciple.y;
        road.z = disciple.z;
        road.engaged = true;
        road.victim = disciple.handle;
        w.mobs.push_back(road);
        w.x = disciple.x; w.y = disciple.y; w.z = disciple.z;
        at.eventStarted = true;                 // the wave is up: a road mob on him is read too
        Facts f = readNow(w, at);
        CHECK(!f.seen);
        CHECK(f.eventNpcRead && f.eventNpcAlive);
        CHECK(f.holdUnitsRead);
        bool viperRead = false, roadRead = false, viperOnNpc = false, roadOnNpc = false;
        for (UnitFact const& u : f.units)
        {
            viperRead = viperRead || u.guid == 7811;
            roadRead = roadRead || u.guid == 7812;
            viperOnNpc = viperOnNpc || (u.guid == 7811 && u.victimNpc);
            roadOnNpc = roadOnNpc || (u.guid == 7812 && u.victimNpc);
        }
        CHECK(viperRead && viperOnNpc);
        CHECK(roadRead && roadOnNpc);
        CHECK(Tick(at, f, 1000) == "attack 7811 Mtank");
    }
}

// A party fighting at the hold spot with the escort NPC 60 yd on, a wave unit on him: the party heads to him (the
// fight block's move order), and once it is close the tank goes at the unit. The entry scan around the lead bot does
// not cover the NPC's radius there, so the list is no full one (no "every unit dead" on it).
void TestEscortAttackerAwayInFight(ai::DungeonPlan const* plan)
{
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 &&
            plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    PlanStep const& hold = plan->steps[vipers];
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    auto inFight = [](Facts& f) {
        f.anyInCombat = true;
        f.leadInCombat = true;
        f.engagedRead = true;
        f.leadIsTank = true;
        f.leadStaying = true;
        for (MemberFact& m : f.members)
            m.inCombat = true;
    };

    // 60 yd on: the follow heads the party there, the tank goes at the Viper once it is in its reach.
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        w.mobs.clear();
        Mob disciple;
        disciple.handle = 7901;
        disciple.entry = 3678;
        disciple.x = hold.x;
        disciple.y = hold.y + 60.0f;
        disciple.z = hold.z;
        w.mobs.push_back(disciple);
        Mob viper;
        viper.handle = 7902;
        viper.entry = 5755;
        viper.x = disciple.x + 1.0f;
        viper.y = disciple.y;
        viper.z = disciple.z;
        viper.engaged = true;
        viper.victim = disciple.handle;
        w.mobs.push_back(viper);
        Facts f = readNow(w, at);
        CHECK(!at.eventStarted);
        CHECK(f.holdUnitsRead);                     // the widened scan covers the NPC's area too
        CHECK(f.eventNpcRead && f.eventNpcAlive);
        bool waveRead = false;
        for (UnitFact const& u : f.units)
            waveRead = waveRead || (u.guid == 7902 && u.victimNpc);
        CHECK(waveRead);                            // read off him, though 60 yd from the party
        inFight(f);
        std::string const first = Tick(at, f, 1000);
        CHECK(at.eventStarted);                     // the hostile beside him started the event
        CHECK(first == "attack 7902");              // the damage line goes at once: 60 yd is the ranged bots' own range
        CHECK(at.escortPartyOrders[7902] == 1);
        CHECK(!at.escortWalkOn);
        // A tick on, the order's spacing leaves the guard off the Viper: the follow walks the lead toward him.
        Facts g = readNow(w, at);
        inFight(g);
        CHECK(Tick(at, g, 1000).rfind("move ", 0) == 0);
        CHECK(at.escortWalkOn);
        // The walk took it to him: the lead now stands 25 yd short of him, the Viper in its own guard reach.
        w.x = hold.x;
        w.y = hold.y + 35.0f;
        w.z = hold.z;
        Facts h = readNow(w, at);
        inFight(h);
        std::string order;
        for (int t = 0; t < 6 && order.empty(); ++t)
        {
            std::string const o = Tick(at, h, 1000);
            // The damage line's focus may take the spacing tick before the tank's own order.
            if (o.find("Mtank") != std::string::npos)
                order = o;
        }
        CHECK(order == "attack 7902 Mtank");
        CHECK(!at.escortWalkOn);
        CHECK(at.guardUnitOrders[7902] == 1);
    }

    // The party at the hold spot, the Disciple 18 yd on and the Viper 30 yd past him (48 yd from the lead, inside the
    // escort's 30 yd): the damage line breaks off (no bot named) while the tank keeps its own fight.
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        w.mobs.clear();
        Mob disciple;
        disciple.handle = 7911;
        disciple.entry = 3678;
        disciple.x = hold.x;
        disciple.y = hold.y + 18.0f;
        disciple.z = hold.z;
        w.mobs.push_back(disciple);
        Mob viper;
        viper.handle = 7912;
        viper.entry = 5755;
        viper.x = disciple.x;
        viper.y = disciple.y + 30.0f;               // 30 yd from him, 48 from the lead
        viper.z = disciple.z;
        viper.engaged = true;
        viper.victim = disciple.handle;
        w.mobs.push_back(viper);
        at.eventStarted = true;
        Facts f = readNow(w, at);
        inFight(f);
        UnitFact pack;
        pack.guid = 7900;
        pack.entry = 3636;
        pack.distLead = 4.0f;
        pack.distSpot = 4.0f;
        pack.hostile = true;
        pack.attackable = true;
        pack.engaged = true;
        pack.partyHits = true;
        pack.hitsParty = true;
        pack.hitting = true;
        pack.victimHealer = true;
        f.engagedUnits.push_back(pack);
        f.partyAttackers.push_back(pack);
        std::vector<std::string> orders;
        orders.push_back(Tick(at, f, 1000));
        CHECK(orders[0] == "attack 7912");          // no bot named: every damage bot, the busy tank left on its mob
        CHECK(at.guardOrders == 0);                 // the escort's order is no pick-up
        CHECK(at.escortPartyOrders[7912] == 1);
        CHECK(at.guardUnitOrders[7912] == 0);
        for (int t = 1; t < 8; ++t)
            orders.push_back(Tick(at, f, 1000));
        CHECK(orders[1] == "focus 7912");           // the damage line's focus on the spacing tick
        CHECK(orders[2] == "attack 7912");
        CHECK(at.escortPartyOrders[7912] == DungeonRun::kGuardOrdersPerUnit);
        CHECK(at.holdEngageGuid == 7912);
        int toNpc = 0;
        bool picked = false;
        for (std::string const& order : orders)
        {
            toNpc += order == "attack 7912" ? 1 : 0;
            picked = picked || order == "attack 7900 Mtank";
        }
        CHECK(toNpc == DungeonRun::kGuardOrdersPerUnit);
        CHECK(picked);                              // the party's own pack waits for the escort's retries
    }

    // The fight pinned the tank 45 yd off the spot (outside its 40 yd radius), the Disciple 70 yd on in the other
    // direction: the follow is not the hold area's, and the party heads to him.
    {
        World w2;
        Run at2;
        ReadAt(plan, vipers, w2, at2);
        w2.mobs.clear();
        Mob disciple2;
        disciple2.handle = 7921;
        disciple2.entry = 3678;
        disciple2.x = hold.x;
        disciple2.y = hold.y + 70.0f;
        disciple2.z = hold.z;
        w2.mobs.push_back(disciple2);
        Mob viper2;
        viper2.handle = 7922;
        viper2.entry = 5755;
        viper2.x = disciple2.x + 1.0f;
        viper2.y = disciple2.y;
        viper2.z = disciple2.z;
        viper2.engaged = true;
        viper2.victim = disciple2.handle;
        w2.mobs.push_back(viper2);
        w2.x = hold.x;
        w2.y = hold.y - 45.0f;
        w2.z = hold.z;
        at2.eventStarted = true;
        Facts g = readNow(w2, at2);
        CHECK(g.holdUnitsRead);                     // the widened scan covers both the spot's and the NPC's areas
        CHECK(g.eventNpcRead && g.eventNpcAlive);
        bool waveRead = false;
        for (UnitFact const& u : g.units)
            waveRead = waveRead || (u.guid == 7922 && u.victimNpc);
        CHECK(waveRead);
        CHECK(ai::PlanDistance(w2.x, w2.y, w2.z, hold.x, hold.y, hold.z) > hold.radius);
        inFight(g);
        CHECK(Tick(at2, g, 1000) == "attack 7922");  // the damage line goes at once, the party 115 yd off
        CHECK(Tick(at2, g, 1000).rfind("move ", 0) == 0);   // ... and the follow takes the lead there
        CHECK(at2.escortWalkOn);
    }
}

// The far dispatch's tries and the tank's own are separate budgets: two party-wide orders spent, the Disciple comes
// within reach and the tank's fresh tries still send it. And when a fight pins the party off both the Disciple and the
// spot, his attackers are still read off him and the party heads there.
void TestEscortAttackerBudgetsAndOffSight(ai::DungeonPlan const* plan)
{
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 &&
            plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    PlanStep const& hold = plan->steps[vipers];
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    auto inFight = [](Facts& f) {
        f.anyInCombat = true;
        f.leadInCombat = true;
        f.engagedRead = true;
        f.leadIsTank = true;
        f.leadStaying = true;
        for (MemberFact& m : f.members)
            m.inCombat = true;
    };

    // Two party-wide orders (the far mode's budget), then the Disciple comes within reach: the tank's own budget is
    // untouched, so it goes at the same unit.
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        w.mobs.clear();
        Mob disciple;
        disciple.handle = 7931;
        disciple.entry = 3678;
        disciple.x = hold.x;
        disciple.y = hold.y + 18.0f;
        disciple.z = hold.z;
        w.mobs.push_back(disciple);
        Mob viper;
        viper.handle = 7932;
        viper.entry = 5755;
        viper.x = disciple.x;
        viper.y = disciple.y + 30.0f;
        viper.z = disciple.z;
        viper.engaged = true;
        viper.victim = disciple.handle;
        w.mobs.push_back(viper);
        at.eventStarted = true;
        Facts f = readNow(w, at);
        inFight(f);
        std::vector<std::string> far;
        for (int t = 0; t < 3; ++t)                 // order, focus, order
            far.push_back(Tick(at, f, 1000));
        CHECK(far[0] == "attack 7932");
        CHECK(far[1] == "focus 7932");              // the damage line's focus on the spacing tick
        CHECK(far[2] == "attack 7932");
        CHECK(at.escortPartyOrders[7932] == DungeonRun::kGuardOrdersPerUnit);
        CHECK(at.guardUnitOrders[7932] == 0);
        // He walks back to the party: the tank's own tries are fresh.
        w.mobs[0].x = w.x + 3.0f;
        w.mobs[0].y = w.y;
        w.mobs[0].z = w.z;
        w.mobs[1].x = w.mobs[0].x + 1.0f;
        w.mobs[1].y = w.mobs[0].y;
        w.mobs[1].z = w.mobs[0].z;
        Facts g = readNow(w, at);
        inFight(g);
        std::string order;
        for (int t = 0; t < 4 && order.empty(); ++t)
            order = Tick(at, g, 1000);
        CHECK(order == "attack 7932 Mtank");
        CHECK(at.guardUnitOrders[7932] == 1);
        CHECK(at.escortPartyOrders[7932] == DungeonRun::kGuardOrdersPerUnit);
    }

    // A refused party-wide order (the unit is unseen) spends no try and is tried again once the window is over: the
    // party may come into sight in the same fight.
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        w.mobs.clear();
        Mob disciple;
        disciple.handle = 7951;
        disciple.entry = 3678;
        disciple.x = hold.x;
        disciple.y = hold.y + 18.0f;
        disciple.z = hold.z;
        w.mobs.push_back(disciple);
        Mob viper;
        viper.handle = 7952;
        viper.entry = 5755;
        viper.x = disciple.x;
        viper.y = disciple.y + 30.0f;
        viper.z = disciple.z;
        viper.engaged = true;
        viper.victim = disciple.handle;
        w.mobs.push_back(viper);
        at.eventStarted = true;
        Facts f = readNow(w, at);
        inFight(f);
        std::string const order = Tick(at, f, 1000);
        CHECK(order == "attack 7952");
        CHECK(at.escortPartyOrders[7952] == 1);
        DungeonRun::OrderRefused(at, order, "refused:not-visible");
        CHECK(at.escortPartyOrders[7952] == 0);     // the refusal spent no try
        int again = 0;
        for (int t = 0; t < 4; ++t)                 // inside kEscortRefusedIgnoreMs
            again += Tick(at, f, 1000) == order ? 1 : 0;
        CHECK(again == 0);
        std::string retry;
        for (int t = 0; t < 3 && retry.empty(); ++t)
            retry = Tick(at, f, 1000);
        CHECK(retry == order);                      // the same unit, once the window is over
    }

    // The fight pinned the party 70 yd off the spot and 140 yd off the Disciple (both out of sight): his attacker is
    // still read off him, and the party heads there.
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        w.mobs.clear();
        Mob disciple;
        disciple.handle = 7941;
        disciple.entry = 3678;
        disciple.x = hold.x;
        disciple.y = hold.y + 70.0f;
        disciple.z = hold.z;
        w.mobs.push_back(disciple);
        Mob viper;
        viper.handle = 7942;
        viper.entry = 5755;
        viper.x = disciple.x + 1.0f;
        viper.y = disciple.y;
        viper.z = disciple.z;
        viper.engaged = true;
        viper.victim = disciple.handle;
        w.mobs.push_back(viper);
        w.x = hold.x;
        w.y = hold.y - 70.0f;
        w.z = hold.z;
        at.eventStarted = true;
        Facts f = readNow(w, at);
        CHECK(!f.seen);
        CHECK(f.eventNpcRead && f.eventNpcAlive);
        CHECK(!f.holdUnitsRead);                    // only his attackers are read: the list is no full one
        bool waveRead = false;
        for (UnitFact const& u : f.units)
            waveRead = waveRead || (u.guid == 7942 && u.victimNpc);
        CHECK(waveRead);
        inFight(f);
        CHECK(Tick(at, f, 1000) == "attack 7942");   // his attacker goes to the damage line at once, 140 yd off
        CHECK(Tick(at, f, 1000).rfind("move ", 0) == 0);   // ... and the party follows the lead to him
    }
}

// A Disciple who dies far from the hold point (the party followed him there): the hold is still read on him, and his own 10 s
// timer names him where he fell and goes back to the gossip, without walking the party back to the point first.
void TestEscortNpcDiesFarFromPoint(ai::DungeonPlan const* plan)
{
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 &&
            plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    PlanStep const& hold = plan->steps[vipers];
    World w;
    Run at;
    ReadAt(plan, vipers, w, at);
    w.mobs.clear();
    Mob disciple;
    disciple.handle = 7820;
    disciple.entry = 3678;
    disciple.alive = false;
    disciple.x = hold.x;
    disciple.y = hold.y + 80.0f;
    disciple.z = hold.z;
    w.mobs.push_back(disciple);
    w.x = disciple.x; w.y = disciple.y; w.z = disciple.z;
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    std::string order;
    for (int t = 0; t < 13 && at.state == State::Running; ++t)
    {
        order = Tick(at, readNow(w, at), 1000);
        // Never a walk back to the point while he lies there.
        CHECK(order.rfind("move ", 0) != 0);
    }
    CHECK(at.state == State::Paused);
    CHECK(at.note.find("Disciple of Naralex") != std::string::npos);
    CHECK(plan->steps[at.step].kind == PlanStepKind::Gossip);
}

// The escort's own read rules: a stray attacker before the wave neither starts the event nor finishes the hold, an unread
// list is not "every unit of it is dead", and a refused escort order spends its own retries without the pick-ups' budget.
void TestEscortReadRules(ai::DungeonPlan const* plan)
{
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 &&
            plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    PlanStep const& hold = plan->steps[vipers];
    auto readNow = [](World& w, Run& at) {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };

    // A stray of another entry on the NPC before the wave comes: not read, so it neither starts the event nor finishes the
    // hold when it leaves (the rows' own units decide both).
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        w.mobs.clear();
        Mob disciple;
        disciple.handle = 7840;
        disciple.entry = 3678;
        disciple.x = hold.x + 2.0f;
        disciple.y = hold.y;
        disciple.z = hold.z;
        w.mobs.push_back(disciple);
        Mob stray;
        stray.handle = 7841;
        stray.entry = 3636;
        stray.x = disciple.x + 1.0f;
        stray.y = disciple.y;
        stray.z = disciple.z;
        stray.engaged = true;
        stray.victim = disciple.handle;
        w.mobs.push_back(stray);
        Facts f = readNow(w, at);
        CHECK(f.holdUnitsRead);
        CHECK(f.units.empty());                 // the event is not on: no extra attacker is read
        for (int t = 0; t < 3; ++t)
            Tick(at, f, 1000);
        CHECK(!at.eventStarted);
        CHECK(at.step == vipers && at.state == State::Running);
        w.mobs.resize(1);                       // it leaves
        f = readNow(w, at);
        Tick(at, f, 1000);
        CHECK(!at.eventStarted);
        CHECK(at.step == vipers && at.state == State::Running);
    }

    // A started event whose list was not read this tick (the party lagging out of the NPC's reach, the point out of sight):
    // the empty list is not "every unit of it is dead", and the hold goes on.
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        w.mobs.clear();
        Mob disciple;
        disciple.handle = 7842;
        disciple.entry = 3678;
        disciple.x = hold.x;
        disciple.y = hold.y + 30.0f;
        disciple.z = hold.z;
        w.mobs.push_back(disciple);
        Mob viper;
        viper.handle = 7843;
        viper.entry = 5755;
        viper.x = disciple.x + 1.0f;
        viper.y = disciple.y;
        viper.z = disciple.z;
        viper.engaged = true;
        viper.victim = disciple.handle;
        w.mobs.push_back(viper);
        w.x = hold.x;
        w.y = hold.y - 100.0f;                  // 100 yd off the point, 130 yd behind him
        w.z = hold.z;
        at.eventStarted = true;
        at.eventUp = 1;
        Facts f = readNow(w, at);
        CHECK(!f.seen);
        CHECK(f.eventNpcRead && f.eventNpcAlive);   // read, but out of the lead bot's reach
        CHECK(!f.holdUnitsRead);                    // so his hold's list was not read
        Tick(at, f, 1000);
        CHECK(at.step == vipers && at.state == State::Running);
    }

    // A refused escort order: its retries are its own (kGuardOrdersPerUnit), and once they are spent the guard's own pick-up
    // goes out, with its budget untouched (the escort orders never charged guardOrders).
    {
        World w;
        Run at;
        ReadAt(plan, vipers, w, at);
        w.mobs.clear();
        Mob disciple;
        disciple.handle = 7844;
        disciple.entry = 3678;
        disciple.x = hold.x + 2.0f;
        disciple.y = hold.y;
        disciple.z = hold.z;
        w.mobs.push_back(disciple);
        Mob wave;
        wave.handle = 7845;
        wave.entry = 5755;
        wave.x = disciple.x + 1.0f;
        wave.y = disciple.y;
        wave.z = disciple.z;
        wave.engaged = true;
        wave.victim = disciple.handle;          // it never changes: the order never takes
        w.mobs.push_back(wave);
        at.eventStarted = true;
        Facts f = readNow(w, at);
        f.anyInCombat = true;
        f.leadInCombat = true;
        f.engagedRead = true;
        f.leadIsTank = true;
        f.leadStaying = true;
        UnitFact pack;
        pack.guid = 7950;
        pack.entry = 3636;
        pack.distLead = 4.0f;
        pack.distSpot = 4.0f;
        pack.hostile = true;
        pack.attackable = true;
        pack.engaged = true;
        pack.partyHits = true;
        pack.hitsParty = true;
        pack.hitting = true;
        pack.victimHealer = true;               // the healer's attacker: the ordinary pick-up
        f.engagedUnits.push_back(pack);
        f.partyAttackers.push_back(pack);
        for (MemberFact& m : f.members)
            m.inCombat = true;
        int escortOrders = 0;
        std::string order;
        bool picked = false;
        for (int t = 0; t < 10 && !picked; ++t)
        {
            order = Tick(at, f, 1000);
            if (order == "attack 7845 Mtank")
                ++escortOrders;
            picked = order == "attack 7950 Mtank";
        }
        CHECK(escortOrders == DungeonRun::kGuardOrdersPerUnit);  // its own retries, no more
        CHECK(at.guardUnitOrders[7845] == DungeonRun::kGuardOrdersPerUnit);
        CHECK(picked);
        CHECK(at.guardPicks == 1);              // only the pick-up's own order, in the pick-ups' own budget
        CHECK(at.guardOrders == 0);             // the engage budget: the escort orders charged nothing
    }
}

// An escort attacker whose retries are spent is not re-sent through the hold's ordinary engage either: nothing goes out for
// it (the path is not charged to the pick-ups' budget, but a spent retry must not become an order there), and its own count
// stays at the cap.
void TestEscortRetriesStopEngage(ai::DungeonPlan const* plan)
{
    std::size_t vipers = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 &&
            plan->steps[i].entries[0] == 5755)
        {
            vipers = i;
            break;
        }
    CHECK(vipers != 0);
    PlanStep const& hold = plan->steps[vipers];
    World w;
    Run at;
    ReadAt(plan, vipers, w, at);
    w.mobs.clear();
    Mob disciple;
    disciple.handle = 7850;
    disciple.entry = 3678;
    disciple.x = hold.x + 2.0f;
    disciple.y = hold.y;
    disciple.z = hold.z;
    w.mobs.push_back(disciple);
    Mob wave;
    wave.handle = 7851;
    wave.entry = 5755;
    wave.x = disciple.x + 1.0f;
    wave.y = disciple.y;
    wave.z = disciple.z;
    wave.engaged = true;
    wave.victim = disciple.handle;          // it never changes: the order never takes
    w.mobs.push_back(wave);
    at.eventStarted = true;
    Facts f;
    BuildPartyFacts(f, w);
    {
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
    }
    f.anyInCombat = true;
    f.leadInCombat = true;
    f.engagedRead = true;
    f.leadIsTank = true;
    f.leadStaying = true;                   // no ordinary pick: the party fights its own group elsewhere (partyAttackers empty)
    for (MemberFact& m : f.members)
        m.inCombat = true;
    int orders = 0;
    for (int t = 0; t < 12; ++t)
        if (Tick(at, f, 1000) == "attack 7851 Mtank")
            ++orders;
    CHECK(orders == DungeonRun::kGuardOrdersPerUnit);
    CHECK(at.guardUnitOrders[7851] == DungeonRun::kGuardOrdersPerUnit);
    CHECK(at.guardOrders == 0);
}

// An old corpse of the entry (a Ravager pack killed on the way in) does not end a hold early; a corpse this hold saw die does.
void TestOldCorpseHold(ai::DungeonPlan const* plan)
{
    std::size_t step = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && plan->steps[i].entries.size() == 1 && plan->steps[i].entries[0] == 3636)
        {
            step = i;
            break;
        }
    World w;
    Run at;
    Facts f = ReadAt(plan, step, w, at);
    w.mobs.clear();                 // the Disciple is alive for this hold (only the escort-NPC read cares), no wave yet
    Mob disciple;
    disciple.handle = 7200;
    disciple.entry = 3678;
    disciple.x = -134.965f; disciple.y = 125.402f; disciple.z = -78.094f;
    w.mobs.push_back(disciple);
    // One old corpse in the radius, no living unit: the first read's corpse is the baseline.
    f.eventNpcRead = true;
    f.eventNpcAlive = true;         // this test is the corpse rule; the Disciple's own read is TestEscortNpcGone
    f.eventDown = 1;
    f.units.clear();
    for (int t = 0; t < 12 && at.state == State::Running; ++t)
    {
        Tick(at, f, 1000);
        f.eventDown = 1;
        f.units.clear();
    }
    CHECK(at.step == step);
    CHECK(at.state == State::Running);
    // A corpse of this hold (a second one): the "all dead before the hold" rule fires after kHoldAllDeadMs.
    Facts g = f;
    g.eventDown = 2;
    g.units.clear();
    for (int t = 0; t < 12 && at.step == step; ++t)
        Tick(at, g, 1000);
    CHECK(at.step != step || at.state != State::Running);
}

void TestDataHoldFacts(ai::DungeonPlan const* plan)
{
    std::size_t step = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && (plan->steps[i].flags & ai::kPlanFlagDoneData))
            step = i;
    CHECK(step != 0);
    World w;
    w.data[plan->steps[step].entry] = 4;
    Run at = Start(plan, step);
    Facts f;
    fx::Config cfg;
    fx::ApplyConfig(f, cfg);
    fx::LeadView lead;
    lead.x = plan->steps[step].x; lead.y = plan->steps[step].y; lead.z = plan->steps[step].z; lead.alive = true; lead.mapId = 43;
    DungeonRun::MoveProbeCache probe;
    fx::ReadStepFacts(f, at, lead, probe, w);
    CHECK(f.eventData == 4);
    World none;                                  // no instance script: the value stays -1 and the read is named
    Facts g;
    fx::ApplyConfig(g, cfg);
    fx::ReadStepFacts(g, at, lead, probe, none);
    CHECK(g.eventData == -1);
    CHECK(none.notKnown.count("eventData") != 0);
}
}

// Live run 6 (notes/live-wc-run6-2026-11-22.md): the leg-5 camp of the Druid of the Fang (leg 5 seq 6, index 54:
// 3840, 5048, 5755) killed the party twice (10 deaths) although the Druid is killed first: the world log's fight
// engaged exactly the row's three units (Druid of the Fang, Deviate Adder, Deviate Viper), and after the Druid fell
// each bot fought its own pick while the two poisoners finished the party. The camp's own units carry the pack's
// kill-first order now, the treatment the leg-7 Druid camps got (live run 5): the Druid, then the Adder, then the Viper.
void TestLeg5CampKillFirstOrder(ai::DungeonPlan const* plan)
{
    std::size_t const step = 54;
    CHECK(plan->steps[step].kind == PlanStepKind::Pull);
    CHECK(plan->steps[step].entries == (std::vector<std::uint32_t>{ 3840, 5048, 5755 }));
    int const druid = plan->KillFirstRank(3840);
    int const adder = plan->KillFirstRank(5048);
    int const viper = plan->KillFirstRank(5755);
    CHECK(druid >= 0);
    CHECK(adder > druid);
    CHECK(viper > adder);
    // The focus the run sends: the Druid while all three are engaged, the Adder once it falls, then the Viper.
    Run r = Start(plan, step);
    Facts f;
    fx::Config cfg;
    fx::ApplyConfig(f, cfg);
    auto engaged = [](std::uint64_t guid, std::uint32_t entry, float yd) {
        UnitFact u;
        u.guid = guid;
        u.entry = entry;
        u.distLead = yd;
        u.hostile = true;
        u.attackable = true;
        u.engaged = true;
        return u;
    };
    f.killFirst = {engaged(1, 3840, 6.0f), engaged(2, 5048, 8.0f), engaged(3, 5755, 9.0f)};
    CHECK(PickKillFirst(r, f) && PickKillFirst(r, f)->guid == 1);
    f.killFirst.erase(f.killFirst.begin());
    CHECK(PickKillFirst(r, f) && PickKillFirst(r, f)->guid == 2);
    f.killFirst.erase(f.killFirst.begin());
    CHECK(PickKillFirst(r, f) && PickKillFirst(r, f)->guid == 3);
}

// Live run 6: the wipe at leg 8's boss (step 87, Pythas) released the party to the entrance and lost the route
// checkpoint; the straight walk back failed and the replay began at the plan's first move point (the live note's
// "walk back: to the point of step 4"), so the run walked the whole route back before pulling again. With no
// checkpoint the replay resumes at the last cleared step's move point (leg 8 seq 1, index 81).
void TestWipeResumeAtTheLastClearedStep(ai::DungeonPlan const* plan)
{
    std::size_t const boss = 87;
    CHECK(plan->steps[boss].kind == PlanStepKind::Boss && plan->steps[boss].entry == 3670);
    Run r = Start(plan, boss);
    CHECK(!r.routeKnown);                 // a wipe: the lead bot died, where it stands on the route is not known
    // The release spot: the plan's own step 4 point (the live note named step 4 as the point the replay walked to).
    World w;
    w.x = plan->steps[3].x;
    w.y = plan->steps[3].y;
    w.z = plan->steps[3].z;
    Facts f;
    BuildPartyFacts(f, w);
    f.seen = false;
    CHECK(ReplayWalkBack(r, f));
    CHECK(r.walkBack && r.walkBackIdx == 81);
    CHECK(LastClearedStep(r) == 86);      // the last camp cleared before the boss
    CHECK(ReplayFloor(r) == 81);          // leg 8's first move point, the last move point before the boss
    CHECK(plan->steps[81].kind == PlanStepKind::Move);
}


// Live run 8 (notes/live-wc-run8-2026-11-22.md): the Deviate Shambler camps (5761) are the deadliest after the Druid camps: leg 6
// seq 11 (index 69: 5761, 3840, 3640; 11 deaths and a wipe) and leg 8 seq 2 (index 82: 5761, 3840; 34 deaths, two wipes, three
// pauses). Their units stand 1.3-5.9 yd apart (Druid 1.3, Shambler 4.6, Snake 5.9 yd from the row's point at step 82), so the pull
// cannot be split; the plan's kill order is the lever: the Druid first, the Shambler after the camp-leg units, never "no rank".
void TestShamblerCampsKillFirstOrder(ai::DungeonPlan const* plan)
{
    std::size_t const camps[] = { 69, 82 };
    for (std::size_t step : camps)
    {
        CHECK(plan->steps[step].kind == PlanStepKind::Pull);
        CHECK(std::find(plan->steps[step].entries.begin(), plan->steps[step].entries.end(), 5761u) != plan->steps[step].entries.end());
        CHECK(std::find(plan->steps[step].entries.begin(), plan->steps[step].entries.end(), 3840u) != plan->steps[step].entries.end());
    }
    CHECK(plan->steps[69].entries == (std::vector<std::uint32_t>{ 5761, 3840, 3640 }));
    CHECK(plan->steps[82].entries == (std::vector<std::uint32_t>{ 5761, 3840 }));
    int const druid = plan->KillFirstRank(3840);
    int const viper = plan->KillFirstRank(5755);
    int const shambler = plan->KillFirstRank(5761);
    CHECK(druid == 0);
    CHECK(shambler > viper);          // behind the r7 list, which stays a prefix
    // Every row of the plan that lists the Shambler carries it in the order (kill_first is plan-wide).
    std::size_t rowsWithShambler = 0;
    for (PlanStep const& st : plan->steps)
        if (st.kind == PlanStepKind::Pull &&
            std::find(st.entries.begin(), st.entries.end(), 5761u) != st.entries.end())
            ++rowsWithShambler;
    CHECK(rowsWithShambler == 10);   // plus the Pythas boss row, which lists it too
    // The pull of step 82: the Druid is the target even with the Shambler nearer; the focus then goes Druid, Shambler.
    Run r = Start(plan, 82);
    Facts f;
    fx::Config cfg;
    fx::ApplyConfig(f, cfg);
    f.seen = true;
    auto unit = [](std::uint64_t guid, std::uint32_t entry, float yd) {
        UnitFact u;
        u.guid = guid;
        u.entry = entry;
        u.distLead = yd;
        u.hostile = true;
        u.attackable = true;
        u.engaged = true;
        return u;
    };
    f.units = { unit(2, 5761, 5.0f), unit(1, 3840, 9.0f) };
    CHECK(PickPackPull(r, f) && PickPackPull(r, f)->guid == 1);
    f.killFirst = { unit(2, 5761, 5.0f), unit(1, 3840, 9.0f), unit(3, 2914, 4.0f) };   // the Snake (2914) has no rank
    CHECK(PickKillFirst(r, f) && PickKillFirst(r, f)->guid == 1);
    f.killFirst.erase(f.killFirst.begin() + 1);
    CHECK(PickKillFirst(r, f) && PickKillFirst(r, f)->guid == 2);
}

// Live run 8, the tank died first (24 of 77 deaths): the host asks for the pull's healer gate and a raised walk-back pull cap
// (ApplyConfig), and reads the healer's sight line each tick (TbRunFacts.cpp: m.healerSight).
void TestHostAsksForTheRun9Gates()
{
    Facts f;
    fx::Config cfg;
    fx::ApplyConfig(f, cfg);
    CHECK(f.healerPullGate);
    CHECK(f.walkBackPullCap == fx::kWalkBackPullCap && fx::kWalkBackPullCap > kMaxWalkBackPulls);
}

// The real plan, the real pull row of step 82: with the healer out of the tank's sight the pull is held, with it in sight the
// pull goes out.
void TestHealerGateAtTheShamblerCamp(ai::DungeonPlan const* plan)
{
    World w;
    Run r;
    Facts f = ReadAt(plan, 82, w, r);
    CHECK(f.healerPullGate);
    f.seen = true;
    UnitFact shambler;
    shambler.guid = 77;
    shambler.entry = 5761;
    shambler.distLead = 20.0f;
    shambler.hostile = true;
    shambler.attackable = true;
    f.units = { shambler };
    for (MemberFact& m : f.members)
        if (m.healer)
            m.healerSight = false;      // the priest stands round a corner of the cave
    std::string const held = Tick(r, f);
    CHECK(held.rfind("pullback", 0) != 0);
    CHECK(r.note.find("pull held: the healer Mpriest has no line of sight to the tank") != std::string::npos);
    for (MemberFact& m : f.members)
        if (m.healer)
            m.healerSight = true;
    CHECK(Tick(r, f) == "pullback 77");
}

// Live run 8, step 82: after the wipe the party walked from the entrance to step 81 through packs that had respawned (7200 s after
// they were cleared). The walk back lists every hostile within kWalkBackSeeYd of the lead bot, so each respawned pack on the way is
// pulled one at a time; a forward move lists only those within kHopPullYd of its point, as before; the current step's own pack
// stays the step's.
void TestWalkBackPullsRespawnedPacks(ai::DungeonPlan const* plan)
{
    auto hop = [](std::uint64_t handle, std::uint32_t entry, float x, float y, float z, float lx, float ly, float lz) {
        fx::HopObs h;
        h.handle = handle;
        h.entry = entry;
        h.x = x; h.y = y; h.z = z;
        h.distLead = fx::Dist3(x, y, z, lx, ly, lz);
        h.los = true;
        h.pathRead = true;
        h.endX = x; h.endY = y; h.endZ = z;
        h.straightYd = h.pathYd = h.distLead;
        return h;
    };
    // The lead bot stands on the leg 0 route (-72.2 214.8 -93.6 is leg 0 seq 5's pull point), the walk back's point is far ahead.
    float const lx = -72.2f, ly = 214.8f, lz = -93.6f;
    PlanStep const& ahead = plan->steps[81];                      // the point the walk back goes to
    Run walk = Start(plan, 82);
    walk.walkBack = true;
    std::vector<fx::HopObs> const around = {
        hop(1, 3636, lx + 18.0f, ly, lz, lx, ly, lz),            // a respawned Ravager pack 18 yd from the lead bot
        hop(2, 3636, lx + 45.0f, ly, lz, lx, ly, lz),            // one 45 yd off: not yet
        hop(3, 5761, -173.0f, -90.0f, -67.6f, lx, ly, lz),       // the camp of step 82 itself: its step's
    };
    Facts back;
    fx::ReadHopUnits(back, walk, ahead.x, ahead.y, ahead.z, around, lx, ly, lz);
    CHECK(back.hopUnits.size() == 1 && back.hopUnits[0].guid == 1);
    // A forward move (no walk back): only what stands within kHopPullYd of the point, none of these.
    Run forward = Start(plan, 81);
    Facts fwd;
    fx::ReadHopUnits(fwd, forward, ahead.x, ahead.y, ahead.z, around, lx, ly, lz);
    CHECK(fwd.hopUnits.empty());
    // A unit in combat is never a hop unit, in a walk back too.
    std::vector<fx::HopObs> busy = { hop(4, 3636, lx + 10.0f, ly, lz, lx, ly, lz) };
    busy[0].inCombat = true;
    Facts fought;
    fx::ReadHopUnits(fought, walk, ahead.x, ahead.y, ahead.z, busy, lx, ly, lz);
    CHECK(fought.hopUnits.empty());
}

// The same through ReadStepFacts: the glue is asked for hostiles out to kWalkBackSeeYd of the lead bot while the run walks back (the hop
// range is otherwise the distance to the point plus kHopPullYd, 20 yd here), and lists the one that stands 25 yd off only then.
struct HopWorld : World
{
    float asked = 0;
    std::vector<fx::HopObs> give;
    void HopCandidates(float range, float, float, float, std::vector<fx::HopObs>& out) override
    {
        asked = range;
        out = give;
    }
};

void TestWalkBackAsksForHostilesAroundTheLead(ai::DungeonPlan const* plan)
{
    PlanStep const& point = plan->steps[81];
    HopWorld w;
    w.x = point.x - 5.0f; w.y = point.y; w.z = point.z;       // 5 yd short of the walk-back point
    fx::HopObs h;
    h.handle = 9;
    h.entry = 3636;
    h.x = w.x - 25.0f; h.y = w.y; h.z = w.z;                   // a respawned Ravager 25 yd behind the lead bot
    h.distLead = 25.0f;
    h.los = true;
    h.pathRead = true;
    h.endX = h.x; h.endY = h.y; h.endZ = h.z;
    h.straightYd = h.pathYd = 25.0f;
    w.give = { h };
    for (bool walkBack : { true, false })
    {
        Run r = Start(plan, walkBack ? 82 : 81);
        r.walkBack = walkBack;
        r.walkBackIdx = 81;
        Facts f;
        fx::Config cfg;
        fx::ApplyConfig(f, cfg);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, r, lead, probe, w);
        CHECK(f.seen);
        CHECK(std::fabs(w.asked - (walkBack ? fx::kWalkBackSeeYd : 5.0f + kHopPullYd)) < 0.01f);
        CHECK(f.hopUnits.size() == (walkBack ? 1u : 0u));
    }
}

// `.tb run start ... from step N`: N is the number `.tb run status` shows as `step=` (the plan index from 0); Codex round 3 caught the first
// version resolving it one row early. The proof runs start at indices 53 (the leg-5 camp), 68 (the approach to the index-69 Shambler camp),
// 80 (leg 8's first move) and 4 (leg 0, the walk-back proof); `from leg` finds a leg's first step by number or name.
void TestPlacedStartNumbering(ai::DungeonPlan const* plan)
{
    std::size_t step = 999;
    for (std::size_t n : { std::size_t(0), std::size_t(4), std::size_t(53), std::size_t(68), std::size_t(80), std::size_t(82) })
    {
        step = 999;
        CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Step, std::to_string(n), step) == DungeonRun::FromResult::Ok);
        CHECK(step == n);
    }
    CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Step, "301", step) == DungeonRun::FromResult::Ok && step == 301);
    CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Step, "302", step) == DungeonRun::FromResult::NoSuchStep);
    CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Step, "x", step) == DungeonRun::FromResult::NoSuchStep);
    CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Leg, "8", step) == DungeonRun::FromResult::Ok && step == 80);
    CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Leg, "pythas_c", step) == DungeonRun::FromResult::Ok && step == 80);
    CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Leg, "nowhere", step) == DungeonRun::FromResult::NoSuchLeg);
    // The player's `.bot run start ... from step N`: N is the number every `.bot run` answer says (`step N/M`, from 1).
    CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Step, "54", step, true) == DungeonRun::FromResult::Ok && step == 53);
    CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Step, "1", step, true) == DungeonRun::FromResult::Ok && step == 0);
    CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Step, "302", step, true) == DungeonRun::FromResult::Ok && step == 301);
    CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Step, "303", step, true) == DungeonRun::FromResult::NoSuchStep);
    CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Step, "0", step, true) == DungeonRun::FromResult::NoSuchStep);
    CHECK(fx::ResolvePlacedStart(*plan, DungeonRun::StartFrom::Leg, "8", step, true) == DungeonRun::FromResult::Ok && step == 80);
    // The run that starts there: its current step is exactly the one named, and a walk back never goes before it.
    DungeonRun::Run r = DungeonRun::Start(plan, 53);
    r.startStep = 53;
    CHECK(r.step == 53 && DungeonRun::ReplayFloor(r) >= 53);
}

// A unit on the escort NPC on a walk leg of the event (not only at a hold): the party's own fight is on (the step's
// pack), the NPC's attacker is 5 yd from the tank, and the tank is sent at it before the party's picked-up pack. This is
// the tick that used to read only a hold's attackers: at the step-292 pack the whole party stood within 10 yd of the
// NPC and nobody took the pack off him.
void TestEscortNpcAttackerOnTheWalk(ai::DungeonPlan const* plan)
{
    std::size_t road = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].leg == 29 && plan->steps[i].kind == PlanStepKind::Move)
        {
            road = i;
            break;
        }
    CHECK(road != 0);
    World w;
    Run at;
    ReadAt(plan, road, w, at);
    w.mobs.clear();
    Mob disciple;
    disciple.handle = 8300;
    disciple.entry = 3678;
    disciple.x = w.x + 2.0f;
    disciple.y = w.y;
    disciple.z = w.z;
    w.mobs.push_back(disciple);
    Mob wave;
    wave.handle = 8301;
    wave.entry = 5755;
    wave.x = w.x + 5.0f;
    wave.y = w.y + 1.0f;
    wave.z = w.z;
    wave.engaged = true;
    wave.victim = disciple.handle;          // on the Disciple, whatever the row's entries
    w.mobs.push_back(wave);
    Facts f;
    BuildPartyFacts(f, w);
    fx::LeadView lead;
    lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
    DungeonRun::MoveProbeCache probe;
    fx::ReadStepFacts(f, at, lead, probe, w);
    CHECK(f.eventNpcRead && f.eventNpcAlive);
    CHECK(f.escortAttackersRead);
    bool listed = false;
    for (UnitFact const& u : f.escortAttackers)
        listed = listed || (u.guid == 8301 && u.victimNpc);
    CHECK(listed);                          // the walk leg reads the unit on him beside the step's own unit list

    f.anyInCombat = true;
    f.leadInCombat = true;
    f.engagedRead = true;
    UnitFact pack;
    pack.guid = 8302;
    pack.entry = 3636;
    pack.distLead = 4.0f;
    pack.distSpot = 4.0f;
    pack.hostile = true;
    pack.attackable = true;
    pack.engaged = true;
    pack.partyHits = true;
    pack.hitsParty = true;
    pack.hitting = true;
    pack.victimHealer = true;               // the guard's own first pick
    f.engagedUnits.push_back(pack);
    f.partyAttackers.push_back(pack);
    for (MemberFact& m : f.members)
        m.inCombat = true;
    std::string const order = Tick(at, f, 1000);
    CHECK(order == "attack 8301 Mtank");
    CHECK(at.guardUnitOrders.count(8301) == 1);
    // 1 s on (the escort's attacker is 5 yd from the tank, inside kGuardYd): the guard's spacing holds the tank's
    // second order, and the damage line's focus on the same unit goes out. Before this the other bots stayed on the
    // pack's skull while only the tank was ordered.
    CHECK(Tick(at, f, 1000) == "focus 8301");
    CHECK(at.focusGuid == 8301);
}

// Walk leg, a mob hits the escort NPC, NO bot in combat: the escort guard runs outside the fight block too, sends the
// tank at the mob, and the road ahead is not cleared while the NPC has an attacker (the old order pulled a pack 30 yd
// away instead: two fights, the NPC alone). 1 s on the guard's spacing holds the tank's second order and the damage
// line's focus on the same mob goes out.
void TestEscortGuardOutOfCombat()
{
    ai::DungeonPlan plan;
    plan.name = "escort_guard_walk";
    plan.map = 43;
    plan.legs.push_back(ai::PlanLeg{ 0, "road" });
    auto add = [&plan](PlanStepKind kind, float y, std::uint32_t entry, std::vector<std::uint32_t> entries,
                 std::uint32_t flags = 0) {
        PlanStep s;
        s.leg = 0;
        s.seq = std::uint16_t(plan.steps.size());
        s.kind = kind;
        s.entry = entry;
        s.entries = entries;
        s.x = 0.0f;
        s.y = y;
        s.z = 0.0f;
        s.radius = kind == PlanStepKind::Pull ? 5.0f : 0.0f;
        s.flags = flags;
        s.timeoutS = 60;
        plan.steps.push_back(s);
    };
    add(PlanStepKind::Gossip, 0.0f, 3678, {});
    add(PlanStepKind::Move, 5.0f, 0, {});
    add(PlanStepKind::Move, 15.0f, 0, {});
    add(PlanStepKind::Pull, 30.0f, 0, { 3636 });
    add(PlanStepKind::Hold, 45.0f, 0, { 5755 }, ai::kPlanFlagEscortNpc);

    World w;
    Run at = Start(&plan, 1);
    w.x = plan.steps[1].x;
    w.y = plan.steps[1].y;
    w.z = plan.steps[1].z;
    Mob disciple;
    disciple.handle = 8400;
    disciple.entry = 3678;
    disciple.x = 0.0f;
    disciple.y = 0.0f;
    disciple.z = 0.0f;
    w.mobs.push_back(disciple);
    Mob wave;
    wave.handle = 8401;
    wave.entry = 5755;
    wave.x = 0.0f;
    wave.y = 10.0f;
    wave.z = 0.0f;
    wave.engaged = true;
    wave.victim = disciple.handle;
    w.mobs.push_back(wave);
    Facts f;
    BuildPartyFacts(f, w);
    fx::LeadView lead;
    lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
    DungeonRun::MoveProbeCache probe;
    fx::ReadStepFacts(f, at, lead, probe, w);
    CHECK(f.eventNpcRead && f.eventNpcAlive);
    CHECK(!f.anyInCombat);

    std::string const order = Tick(at, f, 1000);
    CHECK(order == "attack 8401 Mtank");
    CHECK(at.step == 1);                        // the road was not cleared
    CHECK(at.note.find("pulled before") == std::string::npos);
    CHECK(at.guardUnitOrders.count(8401) == 1);

    std::string const focus = Tick(at, f, 1000);
    CHECK(focus == "focus 8401");               // the damage line, at any distance within the event
    CHECK(at.focusGuid == 8401);
    CHECK(at.step == 1);
}

// The escort guard runs on every phase of the event, not only on the walk legs and in a fight: a pull step's pull is
// held while a unit is on the NPC (the tank's order first, then the damage line's focus on the spacing tick), and it
// goes out once he is clear.
void TestEscortGuardHoldsAPull()
{
    ai::DungeonPlan plan;
    plan.name = "escort_guard_pull";
    plan.map = 43;
    plan.legs.push_back(ai::PlanLeg{ 0, "road" });
    auto add = [&plan](PlanStepKind kind, float y, std::uint32_t entry, std::vector<std::uint32_t> entries,
                 std::uint32_t flags = 0) {
        PlanStep s;
        s.leg = 0;
        s.seq = std::uint16_t(plan.steps.size());
        s.kind = kind;
        s.entry = entry;
        s.entries = entries;
        s.x = 0.0f;
        s.y = y;
        s.z = 0.0f;
        s.radius = kind == PlanStepKind::Pull ? 5.0f : 0.0f;
        s.flags = flags;
        s.timeoutS = 60;
        plan.steps.push_back(s);
    };
    add(PlanStepKind::Gossip, 0.0f, 3678, {});
    add(PlanStepKind::Move, 5.0f, 0, {});
    add(PlanStepKind::Pull, 30.0f, 0, { 3636 });
    add(PlanStepKind::Hold, 45.0f, 0, { 5755 }, ai::kPlanFlagEscortNpc);

    World w;
    Run at = Start(&plan, 2);
    w.x = plan.steps[2].x;
    w.y = plan.steps[2].y;
    w.z = plan.steps[2].z;
    Mob disciple;
    disciple.handle = 8500;
    disciple.entry = 3678;
    disciple.y = 10.0f;                         // 20 yd from the lead: read, and the rest gate is not the case here
    w.mobs.push_back(disciple);
    Mob wave;
    wave.handle = 8501;
    wave.entry = 5755;
    wave.y = 12.0f;                             // 2 yd from him, 18 from the lead: the tank's own order
    wave.engaged = true;
    wave.victim = disciple.handle;
    w.mobs.push_back(wave);
    Mob pack;
    pack.handle = 8502;
    pack.entry = 3636;                          // the pull step's own pack, ready to be pulled
    pack.y = 32.0f;
    w.mobs.push_back(pack);
    auto readNow = [&]() {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        return f;
    };
    Facts f = readNow();
    CHECK(f.eventNpcRead && f.eventNpcAlive);
    CHECK(!f.anyInCombat);

    std::string const order = Tick(at, f, 1000);
    CHECK(order == "attack 8501 Mtank");        // the guard, not the pull
    CHECK(at.step == 2);
    CHECK(at.note.find("pull") == std::string::npos);
    std::string const focus = Tick(at, readNow(), 1000);
    CHECK(focus == "focus 8501");               // the spacing tick: the damage line, still no pull
    CHECK(at.focusGuid == 8501);
    CHECK(at.step == 2);

    // The mob off him: the pull step's own order goes out.
    w.mobs[1].victim = 0;
    w.mobs[1].engaged = false;
    bool pulled = false;
    for (int t = 0; t < 8 && !pulled; ++t)
        pulled = Tick(at, readNow(), 1000).rfind("pull", 0) == 0;
    CHECK(pulled);
}

// ... and a rest at his stand is interrupted the same way: the guard's order goes out instead of `rest`, the run stays
// in its rest phase, and the rest goes on once the NPC is clear.
void TestEscortGuardInterruptsRest()
{
    ai::DungeonPlan plan;
    plan.name = "escort_guard_rest";
    plan.map = 43;
    plan.legs.push_back(ai::PlanLeg{ 0, "road" });
    auto add = [&plan](PlanStepKind kind, float y, std::uint32_t entry, std::vector<std::uint32_t> entries,
                 std::uint32_t flags = 0) {
        PlanStep s;
        s.leg = 0;
        s.seq = std::uint16_t(plan.steps.size());
        s.kind = kind;
        s.entry = entry;
        s.entries = entries;
        s.x = 0.0f;
        s.y = y;
        s.z = 0.0f;
        s.radius = kind == PlanStepKind::Pull ? 5.0f : 0.0f;
        s.flags = flags;
        s.timeoutS = 60;
        plan.steps.push_back(s);
    };
    add(PlanStepKind::Gossip, 0.0f, 3678, {});
    add(PlanStepKind::Move, 5.0f, 0, {});
    add(PlanStepKind::Pull, 30.0f, 0, { 3636 });
    add(PlanStepKind::Hold, 45.0f, 0, { 5755 }, ai::kPlanFlagEscortNpc);

    World w;
    Run at = Start(&plan, 1);
    w.x = plan.steps[1].x;
    w.y = plan.steps[1].y;
    w.z = plan.steps[1].z;
    Mob disciple;
    disciple.handle = 8600;
    disciple.entry = 3678;
    disciple.y = 10.0f;                         // 5 yd from the lead: at his stand, inside kEscortRestYd
    w.mobs.push_back(disciple);
    Mob wave;
    wave.handle = 8601;
    wave.entry = 5755;
    wave.y = 8.0f;                              // 2 yd from him, 3 from the lead: the tank's own order
    wave.engaged = true;
    wave.victim = disciple.handle;
    w.mobs.push_back(wave);
    auto readNow = [&]() {
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        f.minHealthPct = 50;                    // the party is not rested: the rest goes on
        return f;
    };
    Facts f = readNow();
    CHECK(f.eventNpcRead && f.eventNpcAlive);
    CHECK(!f.anyInCombat);
    at.phase = Phase::Rest;
    at.restRepeatMs = kRestRepeatMs;            // the tick's own rest would go out now

    std::string const order = Tick(at, f, 1000);
    CHECK(order == "attack 8601 Mtank");        // the guard, not `rest`
    CHECK(at.phase == Phase::Rest);

    // Two more seconds with him on the NPC: the guard's cadence runs on, and the NPC's stand clock reaches
    // kEscortNpcStillMs, so the rest may go on once he is clear.
    CHECK(Tick(at, readNow(), 1000) == "focus 8601");
    Tick(at, readNow(), 1000);
    w.mobs[1].victim = 0;
    w.mobs[1].engaged = false;
    std::string const rest = Tick(at, readNow(), 1000);
    CHECK(rest == "rest");                      // the rest goes on once the NPC is clear
    CHECK(at.phase == Phase::Rest);
}

// Clear ahead: a plan pull step 30 yd from a walking escort is pulled before he arrives (the walk rows between are left
// out); one 20 yd from him is not (he is already there), nor one 60 yd off his road.
void TestEscortClearAhead()
{
    auto makePlan = [](float pullY) {
        ai::DungeonPlan plan;
        plan.name = "escort_clear";
        plan.map = 43;
        plan.legs.push_back(ai::PlanLeg{ 0, "road" });
        auto add = [&plan](PlanStepKind kind, float y, std::uint32_t entry, std::vector<std::uint32_t> entries,
                     std::uint32_t flags = 0) {
            PlanStep s;
            s.leg = 0;
            s.seq = std::uint16_t(plan.steps.size());
            s.kind = kind;
            s.entry = entry;
            s.entries = entries;
            s.x = 0.0f;
            s.y = y;
            s.z = 0.0f;
            s.radius = kind == PlanStepKind::Pull ? 5.0f : 0.0f;
            s.flags = flags;
            s.timeoutS = 60;
            plan.steps.push_back(s);
        };
        add(PlanStepKind::Gossip, 0.0f, 3678, {});
        add(PlanStepKind::Move, 5.0f, 0, {});
        add(PlanStepKind::Move, 15.0f, 0, {});
        add(PlanStepKind::Pull, pullY, 0, { 3636 });
        add(PlanStepKind::Hold, 45.0f, 0, { 5755 }, ai::kPlanFlagEscortNpc);
        return plan;
    };
    auto runPlan = [](ai::DungeonPlan const& plan, float npcY) {
        World w;
        Run at = Start(&plan, 1);
        w.x = plan.steps[1].x;
        w.y = plan.steps[1].y;
        w.z = plan.steps[1].z;
        w.mobs.clear();
        Mob disciple;
        disciple.handle = 8400;
        disciple.entry = 3678;
        disciple.x = 0.0f;
        disciple.y = npcY;
        disciple.z = 0.0f;
        w.mobs.push_back(disciple);
        Facts f;
        BuildPartyFacts(f, w);
        fx::LeadView lead;
        lead.x = w.x; lead.y = w.y; lead.z = w.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, at, lead, probe, w);
        CHECK(f.eventNpcRead && f.eventNpcAlive);
        std::string const order = Tick(at, f, 1000);
        return std::make_pair(at.step, at.note);
    };

    // 30 yd from the NPC: the two road points are left out and the pull step is current, with the note.
    {
        ai::DungeonPlan plan = makePlan(30.0f);
        auto const [step, note] = runPlan(plan, 0.0f);
        CHECK(step == 3);
        CHECK(note.find("pulled before he walks into it") != std::string::npos);
    }
    // 20 yd from him: he is nearly there, the party keeps its road.
    {
        ai::DungeonPlan plan = makePlan(20.0f);
        auto const [step, note] = runPlan(plan, 0.0f);
        CHECK(step < 3);
        CHECK(note.find("pulled before he walks into it") == std::string::npos);
    }
    // 60 yd off his road: not the rule's pack.
    {
        ai::DungeonPlan plan = makePlan(60.0f);
        auto const [step, note] = runPlan(plan, 0.0f);
        CHECK(step < 3);
        CHECK(note.find("pulled before he walks into it") == std::string::npos);
    }
    // The distance is his road, not the straight line from where he stands: a pack 30 yd off him but 80 yd of
    // walking away (the road turns east and back) is not pulled now; the straight-line rule pulled it and took the
    // party away while he walked alone.
    {
        ai::DungeonPlan plan;
        plan.name = "escort_clear_bend";
        plan.map = 43;
        plan.legs.push_back(ai::PlanLeg{ 0, "road" });
        auto add = [&plan](PlanStepKind kind, float x, float y, std::uint32_t entry,
                     std::vector<std::uint32_t> entries, std::uint32_t flags = 0) {
            PlanStep s;
            s.leg = 0;
            s.seq = std::uint16_t(plan.steps.size());
            s.kind = kind;
            s.entry = entry;
            s.entries = entries;
            s.x = x;
            s.y = y;
            s.z = 0.0f;
            s.radius = kind == PlanStepKind::Pull ? 5.0f : 0.0f;
            s.flags = flags;
            s.timeoutS = 60;
            plan.steps.push_back(s);
        };
        add(PlanStepKind::Gossip, 0.0f, 0.0f, 3678, {});
        add(PlanStepKind::Move, 0.0f, 20.0f, 0, {});
        add(PlanStepKind::Move, 30.0f, 20.0f, 0, {});
        add(PlanStepKind::Pull, 0.0f, 30.0f, 0, { 3636 });
        add(PlanStepKind::Hold, 0.0f, 45.0f, 0, { 5755 }, ai::kPlanFlagEscortNpc);
        auto const [step, note] = runPlan(plan, 0.0f);
        CHECK(step < 3);
        CHECK(note.find("pulled before he walks into it") == std::string::npos);
    }
}

// A leader outside the instance reads no escort NPC near him: the run judges neither dead nor gone, and reads again once
// the leader is back on the plan's map.
void TestEscortLeaderOutsideInstance(ai::DungeonPlan const* plan)
{
    std::size_t step = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].kind == PlanStepKind::Hold && (plan->steps[i].flags & ai::kPlanFlagEscortNpc))
        {
            step = i;
            break;
        }
    CHECK(step != 0);
    World w;
    Run at;
    ReadAt(plan, step, w, at);
    w.mobs.clear();
    auto readNow = [](World& ww, Run& r, std::uint32_t map)
    {
        Facts f;
        BuildPartyFacts(f, ww);
        fx::LeadView lead;
        lead.x = ww.x; lead.y = ww.y; lead.z = ww.z; lead.alive = true; lead.mapId = map; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, r, lead, probe, ww);
        return f;
    };
    for (int t = 0; t < 15; ++t)
    {
        Facts f = readNow(w, at, 0);
        CHECK(!f.eventNpcRead);
        Tick(at, f, 1000);
        CHECK(at.state == State::Running);
        CHECK(at.step == step);
        CHECK(at.eventNpcGoneMs == 0);
    }
    Mob npc;
    npc.handle = 8801;
    npc.entry = 3678;
    npc.x = w.x + 2.0f;
    npc.y = w.y;
    npc.z = w.z;
    w.mobs.push_back(npc);
    Facts f = readNow(w, at, 43);
    CHECK(f.eventNpcRead && f.eventNpcAlive);
    Tick(at, f, 1000);
    CHECK(at.state == State::Running);
}

// The escort step counts as done when the escort's last boss is dead or the event reads done in the instance data; a
// normal escort with its last boss alive goes on as before.
void TestEscortStepDoneOnLastBossOrEventData(ai::DungeonPlan const* plan)
{
    std::size_t road = 0, boss = 0;
    for (std::size_t i = 0; i < plan->steps.size(); ++i)
        if (plan->steps[i].leg == 29 && plan->steps[i].kind == PlanStepKind::Move)
        {
            road = i;
            break;
        }
    for (std::size_t i = plan->steps.size(); i-- > 0;)
        if (plan->steps[i].kind == PlanStepKind::Boss)
        {
            boss = i;
            break;
        }
    CHECK(road != 0 && boss > road);
    auto readNow = [](World& ww, Run& r)
    {
        Facts f;
        BuildPartyFacts(f, ww);
        fx::LeadView lead;
        lead.x = ww.x; lead.y = ww.y; lead.z = ww.z; lead.alive = true; lead.mapId = 43; lead.name = "Mtank";
        DungeonRun::MoveProbeCache probe;
        fx::ReadStepFacts(f, r, lead, probe, ww);
        return f;
    };
    auto scene = [&](World& w, Run& at)
    {
        ReadAt(plan, road, w, at);
        w.mobs.clear();
        Mob npc;
        npc.handle = 8901;
        npc.entry = 3678;
        npc.x = w.x + 2.0f;
        npc.y = w.y;
        npc.z = w.z;
        w.mobs.push_back(npc);
    };
    {
        World w;
        Run at;
        scene(w, at);
        Mob dead;
        dead.handle = 8902;
        dead.entry = plan->steps[boss].entry;
        dead.alive = false;
        dead.x = plan->steps[boss].x;
        dead.y = plan->steps[boss].y;
        dead.z = plan->steps[boss].z;
        w.mobs.push_back(dead);
        Facts f = readNow(w, at);
        CHECK(f.bossDeadNearSpot || f.bossOwnDead);
        Tick(at, f, 1000);
        CHECK(at.escortWait || at.state == State::Done);
        CHECK(at.step > boss || at.state == State::Done);
    }
    {
        World w;
        Run at;
        scene(w, at);
        Facts f = readNow(w, at);
        f.eventData = 3;
        Tick(at, f, 1000);
        CHECK(at.escortWait || at.state == State::Done);
    }
    {
        World w;
        Run at;
        scene(w, at);
        Facts f = readNow(w, at);
        f.bossEncounterDone = true;
        Tick(at, f, 1000);
        CHECK(at.escortWait || at.state == State::Done);
    }
    {
        World w;
        Run at;
        scene(w, at);
        Facts f = readNow(w, at);
        Tick(at, f, 1000);
        CHECK(at.state == State::Running);
        CHECK(!at.escortWait);
        CHECK(at.step <= road + 1);
    }
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf("usage: %s <wc_rows.tsv>   (python3 forever/tools/wc_plan_rows.py --tsv <file>)\n", argv[0]);
        return 2;
    }
    auto table = std::make_shared<ai::DungeonPlanTable>();
    std::vector<Row> rows;
    std::map<std::pair<int, int>, std::vector<Row>> unitsByStep;
    int unitRows = 0;
    if (!LoadRows(argv[1], *table, rows, unitRows, unitsByStep))
    {
        std::printf("FAIL: the plan rows could not be loaded from %s\n", argv[1]);
        return 1;
    }
    ai::DungeonPlan const* plan = table->Find("wailing_caverns");
    if (!plan)
    {
        std::printf("FAIL: no plan\n");
        return 1;
    }
    TestPlanShape(plan, unitRows);
    TestLeg5CampKillFirstOrder(plan);
    TestWipeResumeAtTheLastClearedStep(plan);
    TestShamblerCampsKillFirstOrder(plan);
    TestHostAsksForTheRun9Gates();
    TestHealerGateAtTheShamblerCamp(plan);
    TestWalkBackPullsRespawnedPacks(plan);
    TestWalkBackAsksForHostilesAroundTheLead(plan);
    TestPlacedStartNumbering(plan);
    TestWalk(plan);
    TestUnitsHoldFacts(plan);
    TestDataHoldFacts(plan);
    TestRealUnitRows(plan, unitsByStep);
    TestHoldStandsSide(plan);
    TestEscortNpcGone(plan);
    TestEscortLeaderOutsideInstance(plan);
    TestEscortStepDoneOnLastBossOrEventData(plan);
    TestDiscipleDiesMidFight(plan);
    TestEscortWavePulledAtOnce(plan);
    TestEscortFollowsNpc(plan);
    TestEscortFollowYieldsUnorderedTicks(plan);
    TestEscortFollowsOnTheWalk(plan);
    TestEscortAnchorBeatsTheRow(plan);
    TestEscortWaitPastThePlan(plan);
    TestEscortTrackedOnTheBossRow(plan);
    TestEscortWaitResumesFromAPause(plan);
    TestEscortNpcAttackerOnTheWalk(plan);
    TestEscortGuardOutOfCombat();
    TestEscortGuardHoldsAPull();
    TestEscortGuardInterruptsRest();
    TestEscortClearAhead();
    TestEscortMembersWalkOnTheWalk(plan);
    TestEscortRestWaitsForTheWalk(plan);
    TestEscortMemberWalkCap(plan);
    TestEscortNpcDiesOnTheWalk(plan);
    TestEscortMemberCatchUpAtWave(plan);
    TestEscortHoldReadsTheSpot(plan);
    TestEscortAttackerOutsideRadii(plan);
    TestEscortNpcAttackerFirst(plan);
    TestEscortAttackerAwayInFight(plan);
    TestEscortAttackerBudgetsAndOffSight(plan);
    TestEscortNpcDiesFarFromPoint(plan);
    TestEscortReadRules(plan);
    TestEscortRetriesStopEngage(plan);
    TestOldCorpseHold(plan);
    std::printf("test_run_wc: %d checks, %d failed (plan: %zu steps, %zu legs, %d unit rows)\n", g_checks, g_fail,
        plan->steps.size(), plan->legs.size(), unitRows);
    return g_fail ? 1 : 0;
}
