// Host half of the mid-dungeon start (#1297): see TbRunMidBind.h. Built with TORTOISEBOTS_SLICE1 only.
#include "host/run/TbRunMidBind.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/run/TbPlanMatch.h"
#include "host/run/TbPlanUnits.h"
#include "host/run/TbRunTasksPure.h"

#include "Creature.h"
#include "CreatureData.h"
#include "GameObject.h"
#include "GameTime.h"
#include "GridDefines.h"
#include "Group.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "SharedDefines.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace
{
using ai::PlanStep;
using ai::PlanStepKind;

bool PartyCarries(Player* lead, Group* group, std::uint32_t item)
{
    if (!item)
        return false;
    auto holds = [item](Player* p) { return p && p->IsInWorld() && p->HasItemCount(item, 1, false); };
    if (holds(lead))
        return true;
    if (group)
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (holds(ObjectAccessor::FindPlayer(slot.guid)))
                return true;
    return false;
}

// The legs the run's optional-need gate would skip: an optional item nobody in the party carries.
std::set<std::uint8_t> SkippedLegs(Player* lead, Group* group, ai::DungeonPlan const& plan)
{
    std::set<std::uint8_t> out;
    for (ai::PlanLegNeed const& need : plan.needs)
        if (need.mode == ai::LegNeedMode::Optional && !PartyCarries(lead, group, need.item))
            out.insert(need.leg);
    return out;
}

GameObject* ObjectNear(Map* map, std::uint32_t entry, float x, float y, float z, float radius)
{
    if (!map || !entry)
        return nullptr;
    GameObject* best = nullptr;
    float bestYd = 0.0f;
    for (auto const& loaded : map->GetGameObjectBySpawnIdStore())
    {
        GameObject* const go = loaded.second;
        if (!go || !go->isSpawned() || go->GetEntry() != entry)
            continue;
        float const yd = go->GetDistance(x, y, z);
        if (yd > radius)
            continue;
        if (!best || yd < bestYd)
        {
            best = go;
            bestYd = yd;
        }
    }
    return best;
}

float ObjectRadius(PlanStep const& step)
{
    return std::max(step.radius, 10.0f);
}

int ObjectState(GameObject const* go)
{
    switch (go ? static_cast<std::uint32_t>(go->GetGoState()) : 0u)
    {
        case 1: return 0; // GO_STATE_READY: ready/closed
        case 0: return 1; // GO_STATE_ACTIVE: active/open
        default: return 2;
    }
}

UnitCheck const* CheckOfRow(std::vector<UnitCheck> const& units, StepUnit const& row)
{
    for (UnitCheck const& c : units)
        if (c.leg == row.leg && c.seq == row.seq && c.idx == row.idx && c.entry == row.entry)
            return &c;
    return nullptr;
}

std::uint32_t BoundSpawnOfRow(PlanCheck const* check, StepUnit const& row)
{
    if (!check)
        return 0;
    UnitCheck const* const c = CheckOfRow(check->units, row);
    if (!c || c->result != UnitResult::Matched || !c->spawnId)
        return 0;
    return c->spawnId;
}

struct RowRead
{
    bool alive = false;
    bool dead = false;
};

RowRead ReadUnitRow(Map* map, PlanCheck const* check, StepUnit const& row)
{
    RowRead out;
    if (!map || !check)
        return out;
    std::uint32_t const spawnId = BoundSpawnOfRow(check, row);
    if (!spawnId)
        return out;
    if (Creature* const creature = map->GetCreatureBySpawnId(spawnId))
    {
        if (creature->IsAlive())
            out.alive = true;
        else
            out.dead = true;
        return out;
    }
    if (map->GetCreatureRespawnTime(spawnId) > GameTime::GetGameTime())
        out.dead = true;
    return out;
}

std::uint32_t GossipDoorTarget(ai::DungeonPlan const& plan, std::size_t index, PlanStep const& step)
{
    for (std::size_t j = index + 1; j < plan.steps.size(); ++j)
        if (plan.steps[j].kind == PlanStepKind::WaitObject && plan.steps[j].entry == step.door)
            return plan.steps[j].param;
    return 1;
}

midbind::StepState LootState(Map* map, PlanStep const& step, Player* lead, Group* group)
{
    if (step.item && PartyCarries(lead, group, step.item))
        return midbind::StepState::Done;
    float const radius = ObjectRadius(step);
    if (GameObject* const go = ObjectNear(map, step.entry, step.x, step.y, step.z, radius))
    {
        bool const open = tasks::ChestReadsOpen(go->GetGoType() == GAMEOBJECT_TYPE_CHEST, go->isSpawned(),
            static_cast<std::uint32_t>(go->getLootState()), go->HasFlag(GO_FLAG_IN_USE),
            go->GetGoState() == GO_STATE_READY);
        return open ? midbind::StepState::Done : midbind::StepState::Live;
    }
    if (map && step.entry)
        for (auto const& loaded : map->GetCreatureBySpawnIdStore())
        {
            Creature* const creature = loaded.second;
            if (!creature || creature->GetEntry() != step.entry)
                continue;
            if (creature->GetDistance(step.x, step.y, step.z) > radius)
                continue;
            return midbind::StepState::Live;
        }
    return midbind::StepState::Done;
}

std::vector<midbind::StepObs> ReadAll(Map* map, ai::DungeonPlan const& plan, Player* lead, Group* group,
    std::uint32_t team, std::set<std::uint8_t> const& skipped, std::vector<StepUnit> const& rows,
    PlanCheck const* check)
{
    std::vector<midbind::StepObs> out;
    out.reserve(plan.steps.size());
    for (std::size_t i = 0; i < plan.steps.size(); ++i)
    {
        PlanStep const& step = plan.steps[i];
        midbind::StepObs o;
        o.x = step.x;
        o.y = step.y;
        o.z = step.z;
        if (step.kind == PlanStepKind::Move || step.kind == PlanStepKind::MoveDirect || step.kind == PlanStepKind::Sneak)
        {
            if (step.x != 0.0f || step.y != 0.0f || step.z != 0.0f)
                o.walkPoint = true;
        }
        if (step.kind == PlanStepKind::Portal)
            o.portal = true;
        if (!ai::StepForTeam(step, team) || skipped.count(step.leg))
        {
            o.state = midbind::StepState::Ignored;
            out.push_back(o);
            continue;
        }
        switch (step.kind)
        {
            case PlanStepKind::Pull:
            case PlanStepKind::Boss:
            {
                bool anyAlive = false, anyDead = false;
                for (StepUnit const& row : rows)
                    if (row.leg == step.leg && row.seq == step.seq)
                    {
                        RowRead const read = ReadUnitRow(map, check, row);
                        anyAlive = anyAlive || read.alive;
                        anyDead = anyDead || read.dead;
                    }
                if (anyAlive)
                    o.state = midbind::StepState::Live;
                else if (anyDead)
                    o.state = midbind::StepState::Done;
                else
                    o.state = midbind::StepState::Unknown;
                break;
            }
            case PlanStepKind::Open:
            case PlanStepKind::UseOn:
            {
                if (GameObject* const go = ObjectNear(map, step.entry, step.x, step.y, step.z, ObjectRadius(step)))
                    o.state = go->GetGoState() == GO_STATE_READY ? midbind::StepState::Live : midbind::StepState::Done;
                else
                    o.state = midbind::StepState::Unknown;
                break;
            }
            case PlanStepKind::WaitObject:
            {
                GameObject* const go = ObjectNear(map, step.entry, step.x, step.y, step.z, ObjectRadius(step));
                int const state = go ? ObjectState(go) : -1;
                o.state = state == static_cast<int>(step.param) ? midbind::StepState::Done : midbind::StepState::Live;
                break;
            }
            case PlanStepKind::Gossip:
            case PlanStepKind::Quest:
            {
                if (!step.door)
                {
                    o.state = midbind::StepState::Unknown;
                    break;
                }
                float const radius = step.kind == PlanStepKind::Gossip ? ai::kPlanDoorSearchYd : ai::kQuestDoorSearchYd;
                std::uint32_t const target = step.kind == PlanStepKind::Gossip ? GossipDoorTarget(plan, i, step) : step.objectState;
                GameObject* const go = ObjectNear(map, step.door, step.x, step.y, step.z, radius);
                o.state = go && ObjectState(go) == static_cast<int>(target) ? midbind::StepState::Done : midbind::StepState::Live;
                break;
            }
            case PlanStepKind::Loot:
                o.state = LootState(map, step, lead, group);
                break;
            default:
                o.state = midbind::StepState::Unknown;
                break;
        }
        out.push_back(o);
    }
    return out;
}

// Loads the grids of unread pull/boss rows that lie before the last Done step: an unloaded grid must not hide a
// live pack. True when a grid was loaded (the caller reads the steps again).
bool LoadUnreadGridsBefore(Map* map, ai::DungeonPlan const& plan, std::vector<midbind::StepObs> const& obs,
    PlanCheck const* check, std::vector<StepUnit> const& rows)
{
    if (!map || !check)
        return false;
    std::size_t lastDone = static_cast<std::size_t>(-1);
    for (std::size_t i = 0; i < obs.size(); ++i)
        if (obs[i].state == midbind::StepState::Done || obs[i].state == midbind::StepState::Ignored)
            lastDone = i;
    if (lastDone == static_cast<std::size_t>(-1))
        return false;
    std::vector<PrekillMissingSpawn> missing;
    std::set<std::uint32_t> seen;
    for (std::size_t i = 0; i < plan.steps.size() && i < lastDone; ++i)
    {
        PlanStep const& step = plan.steps[i];
        if (step.kind != PlanStepKind::Pull && step.kind != PlanStepKind::Boss)
            continue;
        for (StepUnit const& row : rows)
        {
            if (row.leg != step.leg || row.seq != step.seq)
                continue;
            std::uint32_t const spawnId = BoundSpawnOfRow(check, row);
            if (!spawnId || !seen.insert(spawnId).second)
                continue;
            if (map->GetCreatureBySpawnId(spawnId))
                continue;
            if (map->GetCreatureRespawnTime(spawnId) > GameTime::GetGameTime())
                continue;
            CreatureData const* const data = sObjectMgr->GetCreatureData(spawnId);
            if (!data)
                continue;
            missing.push_back(PrekillMissingSpawn{ data->spawnPoint.GetPositionX(), data->spawnPoint.GetPositionY(), false });
        }
    }
    if (missing.empty())
        return false;
    PrekillGridCellOf const cellOf = [](float x, float y)
    {
        GridCoord const cell = Trinity::ComputeGridCoord(x, y);
        return PrekillGridCell{ cell.x_coord, cell.y_coord };
    };
    bool loaded = false;
    for (PrekillGridLoad const& grid : PrekillGridsToLoad(missing, cellOf))
        if (!map->IsGridLoaded(grid.x, grid.y))
        {
            map->LoadGrid(grid.x, grid.y);
            loaded = true;
        }
    return loaded;
}
}

std::vector<midbind::StepObs> ReadMidBindSteps(Map* map, ai::DungeonPlan const& plan, Player* lead, Group* group)
{
    std::vector<StepUnit> const& rows = UnitsOfPlan(plan.name);
    std::shared_ptr<PlanCheck const> const check = map ? CheckPlanOnMap(plan.name, map, false) : nullptr;
    std::uint32_t const team = lead ? (lead->GetTeam() == ALLIANCE ? ai::kPlanFlagAlliance : ai::kPlanFlagHorde) : 0u;
    std::set<std::uint8_t> const skipped = SkippedLegs(lead, group, plan);
    std::vector<midbind::StepObs> obs = ReadAll(map, plan, lead, group, team, skipped, rows, check.get());
    if (map && check && LoadUnreadGridsBefore(map, plan, obs, check.get(), rows))
        obs = ReadAll(map, plan, lead, group, team, skipped, rows, check.get());
    return obs;
}
}
}

#else

namespace TortoiseBots
{
namespace run
{
std::vector<midbind::StepObs> ReadMidBindSteps(Map*, ai::DungeonPlan const&, Player*, Group*)
{
    return {};
}
}
}

#endif
