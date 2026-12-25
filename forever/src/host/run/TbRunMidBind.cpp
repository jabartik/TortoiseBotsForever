// Host half of the mid-dungeon start (#1297): see TbRunMidBind.h. Built with TORTOISEBOTS_SLICE1 only.
#include "host/run/TbRunMidBind.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/run/TbPlanMatch.h"
#include "host/run/TbPlanUnits.h"
#include "host/run/TbRunGuidePure.h"
#include "host/run/TbRunFactsPure.h"
#include "runtime/GossipOrderPolicy.h"
#include "host/run/TbRunTasksPure.h"

#include "CellImpl.h"
#include "Creature.h"
#include "CreatureData.h"
#include "GameObject.h"
#include "GameTime.h"
#include "DB2Structure.h"
#include "GridDefines.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "ItemTemplate.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "SharedDefines.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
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

// How many pieces of each item a loot or use_item step gives are in the party's bags.
std::map<std::uint32_t, int> HeldPieces(Player* lead, Group* group, ai::DungeonPlan const& plan)
{
    std::set<Player*> members;
    if (lead && lead->IsInWorld())
        members.insert(lead);
    if (group)
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (Player* const member = ObjectAccessor::FindPlayer(slot.guid); member && member->IsInWorld())
                members.insert(member);
    std::map<std::uint32_t, int> out;
    for (PlanStep const& step : plan.steps)
        if ((step.kind == PlanStepKind::Loot || step.kind == PlanStepKind::UseItem) && step.item && !out.count(step.item))
        {
            int& have = out[step.item];
            for (Player* const member : members)
                have += static_cast<int>(member->GetItemCount(step.item, false));
        }
    return out;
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
    return c ? midbind::ReadableSpawn(*c) : 0u;
}

struct RowRead
{
    bool alive = false;
    bool dead = false;
    bool unseen = false;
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
    else if (CreatureData const* const data = sObjectMgr->GetCreatureData(spawnId))
        out.unseen = !map->IsGridLoaded(data->spawnPoint.GetPositionX(), data->spawnPoint.GetPositionY());
    return out;
}

// A living creature hostile to the lead within `radius` (2D, any floor) of the point: what a wait_clear counts.
struct HostileAtSpot
{
    Unit const* lead = nullptr;
    float x = 0.0f, y = 0.0f, radius = 0.0f;
    bool operator()(Unit* unit) const
    {
        if (!unit || !unit->IsCreature() || !unit->IsAlive() || !unit->GetOwnerGUID().IsEmpty() ||
            !lead->IsHostileTo(unit))
            return false;
        float const dx = unit->GetPositionX() - x, dy = unit->GetPositionY() - y;
        return dx * dx + dy * dy <= radius * radius;
    }
};

midbind::StepState WaitRowState(Map* map, PlanStep const& step, Player* lead, Group* group)
{
    if (group && lead && lead->IsGameMaster())   // GM mode: nothing is hostile to him, so a member's view judges
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (Player* const member = ObjectAccessor::FindPlayer(slot.guid); member && !member->IsGameMaster() && member->FindMap() == map)
                lead = member;
    if (!map || !lead || lead->IsGameMaster() || lead->FindMap() != map)
        return midbind::WaitState(false, false, false);
    // Map::Visit skips an unloaded grid without a word: a scan that spans one is no read.
    for (float const dx : {-step.radius, step.radius})
        for (float const dy : {-step.radius, step.radius})
            if (!map->IsGridLoaded(step.x + dx, step.y + dy))
                return midbind::WaitState(false, false, false);
    std::list<Creature*> found;
    HostileAtSpot check{lead, step.x, step.y, step.radius};
    Trinity::CreatureListSearcher<HostileAtSpot> searcher(lead, found, check);
    Cell::VisitAllObjects(step.x, step.y, map, searcher, step.radius);
    // The row's own spawn-bound guards, wherever they walked: a spawn whose home lies in the radius and has no path of
    // its own holds the wait while it lives outside the circle too (the run's WaitClearSpawnHolds). A spawn the map
    // cannot read is no proof the row is empty.
    bool spawnsClear = true;
    for (SpawnAround const& around : SpawnsAroundOnMap(map, step.x, step.y, step.z,
             step.radius + DungeonRun::kSpawnOwnTolYd, DungeonRun::kWaitGuardZYd))
    {
        Creature* const creature = map->GetCreatureBySpawnId(around.spawnId);
        if (!creature)
        {
            if (map->GetCreatureRespawnTime(around.spawnId) > GameTime::GetGameTime())
                continue;
            if (!map->IsGridLoaded(around.x, around.y))
            {
                spawnsClear = false;
                break;
            }
            continue;
        }
        if (!creature->IsAlive() || !creature->GetOwnerGUID().IsEmpty() || !lead->IsHostileTo(creature) ||
            !lead->IsValidAttackTarget(creature))
            continue;
        CreatureAddon const* const addon = sObjectMgr->GetCreatureAddon(around.spawnId);
        if (addon && addon->PathId)
            continue; // walks its own path: it is no guard bound to this spot
        spawnsClear = false;
        break;
    }
    return midbind::WaitState(true, !found.empty(), spawnsClear);
}

// An object step that reads nothing: unseen (living) while its part of the map is not loaded.
bool PointLoaded(Map* map, PlanStep const& step)
{
    return !map || map->IsGridLoaded(step.x, step.y);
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
    return PointLoaded(map, step) ? midbind::StepState::Done : midbind::StepState::Live;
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
                bool anyAlive = false, anyDead = false, anyUnseen = false;
                bool bossAlive = false, bossDead = false;
                for (StepUnit const& row : rows)
                    if (row.leg == step.leg && row.seq == step.seq)
                    {
                        RowRead const read = ReadUnitRow(map, check, row);
                        anyAlive = anyAlive || read.alive;
                        anyDead = anyDead || read.dead;
                        anyUnseen = anyUnseen || read.unseen;
                        if (row.entry == step.entry)
                        {
                            bossAlive = bossAlive || read.alive;
                            bossDead = bossDead || read.dead;
                        }
                    }
                if (step.kind == PlanStepKind::Boss)
                    o.state = midbind::BossStepState(bossDead && !bossAlive, BossRecordOf(map, step.entry),
                        DungeonRun::Tuning().bossDeadNeedsRecord);
                else
                    o.state = midbind::PackState(anyAlive, anyDead, anyUnseen);
                o.reached = anyDead || o.state == midbind::StepState::Done;
                break;
            }
            case PlanStepKind::Open:
            case PlanStepKind::UseOn:
            {
                if (GameObject* const go = ObjectNear(map, step.entry, step.x, step.y, step.z, ObjectRadius(step)))
                    o.state = go->GetGoState() == GO_STATE_READY ? midbind::StepState::Live : midbind::StepState::Done;
                else
                    o.state = PointLoaded(map, step) ? midbind::StepState::Unknown : midbind::StepState::Live;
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
            case PlanStepKind::WaitClear:
                o.state = WaitRowState(map, step, lead, group);
                break;
            case PlanStepKind::Loot:
                o.state = LootState(map, step, lead, group);
                break;
            case PlanStepKind::UseItem:
                o.state = step.item && PartyCarries(lead, group, step.item) ? midbind::StepState::Done : midbind::StepState::Unknown;
                break;
            default:
                o.state = midbind::ReadlessState(step.kind, step.entry);
                break;
        }
        out.push_back(o);
    }
    midbind::MarkNeededItems(out, plan, HeldPieces(lead, group, plan));
    return out;
}

// Loads the grids of the unread pull/boss rows and object steps up to the furthest step the party reached: an unseen
// unit counts as living, so these are read before the pick. True when a grid was loaded (the caller reads again).
bool LoadUnreadGrids(Map* map, ai::DungeonPlan const& plan, std::vector<midbind::StepObs> const& obs,
    PlanCheck const* check, std::vector<StepUnit> const& rows)
{
    if (!map)
        return false;
    std::size_t const last = midbind::LastReached(obs);
    if (last == static_cast<std::size_t>(-1))
        return false;
    std::vector<PrekillMissingSpawn> missing;
    std::set<std::uint32_t> seen;
    for (std::size_t i = 0; i < plan.steps.size() && i <= last; ++i)
    {
        PlanStep const& step = plan.steps[i];
        if (step.kind == PlanStepKind::Open || step.kind == PlanStepKind::UseOn || step.kind == PlanStepKind::Loot ||
            step.kind == PlanStepKind::WaitObject || step.kind == PlanStepKind::Gossip || step.kind == PlanStepKind::Quest)
        {
            if (obs[i].state == midbind::StepState::Live)
                missing.push_back(PrekillMissingSpawn{ step.x, step.y, false });
            continue;
        }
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

// The instance's own boss state of the encounter named after `entry`. The script's boss AI link needs the creature
// in the world, which a killed boss is not, so the names are compared. A state nothing has set yet decides nothing.
midbind::BossRecord BossRecordOf(Map* map, std::uint32_t entry)
{
    InstanceMap* const instance = map ? map->ToInstanceMap() : nullptr;
    InstanceScript const* const script = instance ? instance->GetInstanceScript() : nullptr;
    CreatureTemplate const* const info = entry ? sObjectMgr->GetCreatureTemplate(entry) : nullptr;
    if (!script || !info)
        return midbind::BossRecord::None;
    for (std::uint32_t boss = 0; boss < script->GetEncounterCount(); ++boss)
        if (DungeonEncounterEntry const* const encounter = script->GetBossDungeonEncounter(boss))
            if (midbind::EncounterNamed(encounter->Name[LOCALE_enUS], info->Name))
            {
                EncounterState const state = script->GetBossState(boss);
                if (state == DONE)
                    return midbind::BossRecord::Done;
                return state == TO_BE_DECIDED ? midbind::BossRecord::None : midbind::BossRecord::NotDone;
            }
    return midbind::BossRecord::None;
}

// What a step is, for the player: plain words and the name of what it kills or uses (never the row's comment or kind
// name).
std::string MidBindStepName(ai::PlanStep const& step)
{
    std::uint32_t const entry = step.entry ? step.entry : step.entries.empty() ? 0u : step.entries.front();
    std::string name;
    bool door = false;
    if (entry)
    {
        if (step.kind == PlanStepKind::UseItem)
        {
            ItemTemplate const* const item = sObjectMgr->GetItemTemplate(entry);
            if (item)
                name = item->GetName(LOCALE_enUS);
        }
        else if (step.kind == PlanStepKind::Open || step.kind == PlanStepKind::UseOn ||
            step.kind == PlanStepKind::WaitObject || step.kind == PlanStepKind::Loot || step.kind == PlanStepKind::Ritual)
        {
            if (GameObjectTemplate const* const info = sObjectMgr->GetGameObjectTemplate(entry))
            {
                name = info->name;
                door = step.kind == PlanStepKind::WaitObject && info->type == GAMEOBJECT_TYPE_DOOR;
            }
        }
        if (name.empty() && (step.kind == PlanStepKind::Pull || step.kind == PlanStepKind::Boss ||
                step.kind == PlanStepKind::Loot || step.kind == PlanStepKind::Gossip || step.kind == PlanStepKind::Quest))
            if (CreatureTemplate const* const info = sObjectMgr->GetCreatureTemplate(entry))
                name = info->Name;
    }
    return guide::What(step.kind, name, door);
}

std::vector<midbind::StepObs> ReadMidBindSteps(Map* map, ai::DungeonPlan const& plan, Player* lead, Group* group)
{
    std::vector<StepUnit> const& rows = UnitsOfPlan(plan.name);
    std::shared_ptr<PlanCheck const> const check = map ? CheckPlanOnMap(plan.name, map, false) : nullptr;
    std::uint32_t const team = lead ? (lead->GetTeam() == ALLIANCE ? ai::kPlanFlagAlliance : ai::kPlanFlagHorde) : 0u;
    std::set<std::uint8_t> const skipped = SkippedLegs(lead, group, plan);
    std::vector<midbind::StepObs> obs = ReadAll(map, plan, lead, group, team, skipped, rows, check.get());
    if (LoadUnreadGrids(map, plan, obs, check.get(), rows))
        obs = ReadAll(map, plan, lead, group, team, skipped, rows, check.get());
    return obs;
}

guide::Progress ReadGuideInteraction(Player* player, ai::DungeonPlan const& plan, std::size_t i, std::size_t next,
    std::vector<midbind::StepObs> const& obs, bool wasActive, bool recovering)
{
    using K = PlanStepKind;
    using P = guide::Progress;
    PlanStep const& step = plan.steps[i];
    PlanStep const* const after = next < obs.size() && obs[next].state != midbind::StepState::Ignored
        ? &plan.steps[next] : nullptr;
    PlanStep const* const hold = step.kind == K::Hold ? &step : after && after->kind == K::Hold ? after : nullptr;
    bool const bossNext = after && after->kind == K::Boss;
    Map* const map = player->GetMap();
    InstanceMap* const instance = map->ToInstanceMap();
    InstanceScript* const script = instance ? instance->GetInstanceScript() : nullptr;
    bool const changed = obs[i].state == midbind::StepState::Done;
    if (changed && (step.door || (!step.openProof && !hold && !bossNext)))
        return P::Done;
    if (after && (bossNext || (after->kind == K::WaitObject && after->param != 0)) &&
            obs[next].state == midbind::StepState::Done)
        return P::Done;
    if (step.door)
        for (std::size_t j = i + 1; j < obs.size(); ++j)
        {
            PlanStep const& wait = plan.steps[j];
            if (wait.kind == K::WaitObject && wait.entry == step.door && obs[j].state == midbind::StepState::Done &&
                    (step.kind != K::Quest || wait.param == step.objectState))
                return P::Done;
        }
    if (hold && (hold->flags & ai::kPlanFlagDoneData) && script)
    {
        long long const data = script->GetData(hold->entry);
        if (DungeonRun::HoldDataReached(*hold, data))
            return P::Done;
        if ((hold->flags & ai::kPlanFlagEncounter) && data != ai::kPlanEncounterNotStarted &&
                data != ai::kPlanEncounterFail)
            return P::Active;
    }
    if (hold && (hold->flags & ai::kPlanFlagDoneObject))
        if (GameObject const* const go = PlanObjectNear(map, *hold); go && ObjectState(go) == static_cast<int>(hold->param))
            return P::Done;

    auto const at = [player](std::uint32_t entry, PlanStep const& point, float radius)
    {
        std::list<Creature*> found;
        float const distance = player->GetDistance(point.x, point.y, point.z);
        if (distance <= DungeonRun::kUseOnSummonYd)
            player->GetCreatureListWithEntryInGrid(found, entry, std::min(distance + radius, DungeonRun::kUseOnSummonYd));
        found.remove_if([&](Creature const* c) { return !c || c->GetDistance(point.x, point.y, point.z) > radius; });
        return found;
    };

    if (bossNext && (step.kind == K::UseOn || step.kind == K::UseItem || step.kind == K::Ritual))
    {
        bool dead = false;
        for (Creature* boss : at(after->entry, *after, DungeonRun::kUseOnSummonYd))
        {
            if (boss->IsAlive())
                return P::Active;
            dead = true;
        }
        if (dead && midbind::BossStepState(true, BossRecordOf(map, after->entry),
                DungeonRun::Tuning().bossDeadNeedsRecord) == midbind::StepState::Done)
            return P::Done;
        if (changed || (wasActive && !recovering))
            return P::Active;
    }
    if (step.openProof && !step.entries.empty() && !hold)
    {
        std::uint32_t const proof = step.entries.front();
        if (step.flags & ai::kPlanFlagProofCreature)
        {
            for (Creature* c : at(proof, step, step.radius))
                if (c->IsAlive())
                    return P::Done;
        }
        else if (ObjectNear(map, proof, step.x, step.y, step.z, step.radius) ||
                facts::ProofDoneByInstance(plan.map, proof, script != nullptr,
                    script ? script->GetData(facts::kSecretCircleData) : 0))
            return P::Done;
    }

    bool const talk = step.kind == K::Gossip || step.kind == K::Quest;
    bool available = step.kind == K::UseItem || step.kind == K::Lua;
    bool deadNpc = false;
    if (talk)
    {
        bool aliveNpc = false;
        for (Creature* npc : at(step.entry, step, GossipOrder::kSearchYards))
        {
            aliveNpc |= npc->IsAlive();
            deadNpc |= !npc->IsAlive();
            available |= npc->IsAlive() && !npc->IsHostileTo(player) &&
                npc->HasNpcFlag(step.kind == K::Gossip ? UNIT_NPC_FLAG_GOSSIP : UNIT_NPC_FLAG_QUESTGIVER);
        }
        if (!aliveNpc && (step.flags & ai::kPlanFlagDeadNpcIsDone))
        {
            ObjectGuid const guid = script ? script->GetGuidData(step.entry) : ObjectGuid::Empty;
            Creature* const npc = guid.IsCreature() ? ObjectAccessor::GetCreature(*player, guid) : nullptr;
            deadNpc |= npc && npc->GetEntry() == step.entry && !npc->IsAlive();
        }
        else
            deadNpc = false;
    }

    bool const object = step.kind == K::Open || step.kind == K::UseOn || step.kind == K::Ritual;
    bool const closeBy = object && player->GetDistance(step.x, step.y, step.z) <= guide::kActStopYd;
    if (GameObject* const go = closeBy ? PlanObjectNear(map, step) : nullptr)
    {
        bool const chestOpen = tasks::ChestReadsOpen(go->GetGoType() == GAMEOBJECT_TYPE_CHEST, go->isSpawned(),
            static_cast<std::uint32_t>(go->getLootState()), go->HasFlag(GO_FLAG_IN_USE), go->GetGoState() == GO_STATE_READY);
        if (!hold && (chestOpen || (changed && go->GetGoType() == GAMEOBJECT_TYPE_DOOR)))
            return P::Done;
        available = go->getLootState() != GO_NOT_READY && !go->HasFlag(GO_FLAG_NOT_SELECTABLE);
    }


    if (hold && !(hold->flags & ai::kPlanFlagEncounter))
    {
        if (hold->flags & ai::kPlanFlagDoneAttackable)
        {
            if (BossRecordOf(map, hold->entry) == midbind::BossRecord::Done)
                return P::Done;
            for (Creature* c : at(hold->entry, *hold, hold->radius))
                if (c->IsAlive() && c->IsHostileTo(player) && !c->IsInEvadeMode() && player->IsValidAttackTarget(c) &&
                        !c->HasUnitFlag(UNIT_FLAG_IMMUNE_TO_PC) && (!hold->param || !c->HasAura(hold->param)))
                    return P::Done;
        }
        bool alive = false, dead = false;
        for (std::uint32_t entry : hold->entries)
            for (Creature* c : at(entry, *hold, DungeonRun::HoldReadRadius(*hold)))
            {
                if (c->IsAlive() && c->IsHostileTo(player))
                    return P::Active;
                alive |= c->IsAlive();
                dead |= !c->IsAlive();
            }
        bool const waitsForUnits = !(hold->flags &
            (ai::kPlanFlagDoneData | ai::kPlanFlagDoneObject | ai::kPlanFlagDoneAttackable));
        if (waitsForUnits && ((deadNpc && (hold->flags & ai::kPlanFlagDeadGossipOk)) || (!alive && dead)))
            return P::Done;
        // A gap between waves does not ask the player to use the starter again.
        if (wasActive && !recovering)
            return P::Active;
    }
    if (object && !closeBy)
        return P::Approach;
    return deadNpc ? P::Done : available ? P::Ready : P::Waiting;
}

GameObject* PlanObjectNear(Map* map, ai::PlanStep const& step)
{
    return ObjectNear(map, step.entry, step.x, step.y, step.z, tasks::kEntrySearchYd);
}
}
}

#else

namespace TortoiseBots
{
namespace run
{
midbind::BossRecord BossRecordOf(Map*, std::uint32_t)
{
    return midbind::BossRecord::None;
}

std::vector<midbind::StepObs> ReadMidBindSteps(Map*, ai::DungeonPlan const&, Player*, Group*)
{
    return {};
}

GameObject* PlanObjectNear(Map*, ai::PlanStep const&)
{
    return nullptr;
}

std::string MidBindStepName(ai::PlanStep const&)
{
    return {};
}
}
}

#endif
