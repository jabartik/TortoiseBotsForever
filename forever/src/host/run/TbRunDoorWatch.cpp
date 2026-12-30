// The dungeon run door watch reports every shut door a member walked through, named in
// the plan or not. The rules (moved enough, teleport, steady shut, both heights on the same door's model, once per
// member and door) are pure and table-tested in runtime/RunDoorWatchPolicy.h; this file reads the world and reports.
//
// Threading: world thread only, from run::Update in WorldScript::OnBeforeMapsUpdate, when every map is idle
// (the same place the run tick and ReadFacts run: no map thread changes the bots' positions or the dynamic
// tree meanwhile). A door leaf is judged by its own plane: the box of its collision model, in the model's own frame.
// A thick, square, tilted or lying object is asked through GameObjectModel::IntersectRay at the two heights of
// door-seen (0.5 and 1.5 yd). The whole dynamic tree is never asked, so a chest, brazier or cage beside a door
// never counts, and a door flagged Not LOS Blocking is still seen.
#include "host/TbCoreGlue.h"
#include "host/run/TbRunDoorWatch.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/run/TbRun.h"
#include "host/run/TbRunFacts.h"
#include "host/run/TbRunTasks.h"
#include "host/run/TbRunTuning.h"
#include "playerbot/DungeonPlanMgr.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "playerbot/strategy/values/PositionValue.h"
#include "runtime/DungeonRunPolicy.h"
#include "runtime/RunDoorWatchPolicy.h"

#include "Cell.h"
#include "CellImpl.h"
#include "Creature.h"
#include "GameObject.h"
#include "GameObjectData.h"
#include "GameObjectModel.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "ItemTemplate.h"
#include "Map.h"
#include "MapManager.h"
#include "ModelIgnoreFlags.h"
#include "MoveSpline.h"
#include "Object.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Opcodes.h"
#include "Phasing/PhaseShift.h"
#include "Player.h"
#include "PlayerbotAIStorage.h"
#include "SharedDefines.h"
#include "Unit.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include "WorldModel.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <list>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace
{
bool WatchDoorType(GameObject const* go)
{
    return go && DoorWatch::DoorTypeCounts(static_cast<std::uint32_t>(go->GetGoType()));
}

bool ShutWithModel(GameObject const* go)
{
    return go && go->isSpawned() && WatchDoorType(go) && go->GetGoState() == GO_STATE_READY && go->m_model &&
        go->m_model->IsCollisionEnabled();
}

// A tracked door is open (or gone): its members may be reported again at the next crossing.
void ClearOpenDoors(DoorWatch::State& state)
{
    for (auto it = state.doors.begin(); it != state.doors.end();)
    {
        Map* map = sMapMgr->FindMap(it->second.map, it->second.instance);
        ObjectGuid guid;
        guid.SetRawValue(it->second.guidHi, it->second.guidLo);
        GameObject* go = map ? map->GetGameObject(guid) : nullptr;
        if (!ShutWithModel(go))
            it = state.doors.erase(it);
        else
            ++it;
    }
}

bool DoorHitAt(GameObject* door, PhaseShift const& phaseShift, DoorWatch::Spot const& from, DoorWatch::Spot const& to,
    float heightYd)
{
    if (!door || !door->m_model)
        return false;
    float const ax = from.x, ay = from.y, az = from.z + heightYd;
    float const bx = to.x, by = to.y, bz = to.z + heightYd;
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (length < 0.01f)
        return false;
    G3D::Ray const ray(G3D::Vector3(ax, ay, az), G3D::Vector3(dx / length, dy / length, dz / length));
    float dist = length;
    return door->m_model->IntersectRay(ray, dist, true, phaseShift, VMAP::ModelIgnoreFlags::Nothing) && dist <= length;
}

// Both rays at the two heights must hit the SAME door's own model.
bool DoorCrossedBySegment(GameObject* door, PhaseShift const& phaseShift, DoorWatch::Spot const& from,
    DoorWatch::Spot const& to)
{
    return DoorWatch::DoorCrossed(DoorHitAt(door, phaseShift, from, to, DoorWatch::kLowHeightYd),
        DoorHitAt(door, phaseShift, from, to, DoorWatch::kHighHeightYd));
}

// A door's origin may lie this far beside the piece that crosses its model.
constexpr float kDoorBesideYd = 30.0f;

struct ShutDoorNear
{
    float x = 0.0f, y = 0.0f, range = 0.0f;
    bool operator()(GameObject* go) const
    {
        return ShutWithModel(go) && go->GetExactDist2d(x, y) <= range;
    }
};

// The door's own frame and the box of the geometry its collision model is made of (the same the rays meet).
DoorWatch::DoorBox ReadDoorBox(GameObjectModel const& model)
{
    DoorWatch::DoorBox box;
    std::shared_ptr<VMAP::WorldModel const> const world = model.GetWorldModel();
    if (!world)
        return box;
    G3D::AABox bounds = G3D::AABox::empty();
    bool any = false;
    for (VMAP::GroupModel const& group : world->getGroupModels())
        if (!group.GetTriangles().empty())
        {
            bounds.merge(group.GetMeshTreeBound());
            any = true;
        }
    if (!any)
        return box;
    G3D::Matrix3 const& invRot = model.GetInvRot();
    G3D::Vector3 const& pos = model.GetPosition();
    float const scale = model.GetScale();
    box.x = pos.x;
    box.y = pos.y;
    box.z = pos.z;
    for (int row = 0; row < 3; ++row)
    {
        for (int column = 0; column < 3; ++column)
            box.toLocal[row * 3 + column] = invRot[row][column];
        box.low[row] = bounds.low()[row] * scale;
        box.high[row] = bounds.high()[row] * scale;
    }
    box.known = true;
    return box;
}

DoorWatch::NearDoor ReadNearDoor(GameObject* go, std::uint32_t map, std::uint32_t instance)
{
    ObjectGuid const guid = go->GetGUID();
    DoorWatch::NearDoor door;
    door.entry = go->GetEntry();
    door.guidHi = guid.GetRawValue(1);
    door.guidLo = guid.GetRawValue(0);
    door.map = map;
    door.instance = instance;
    door.x = go->GetPositionX();
    door.y = go->GetPositionY();
    door.z = go->GetPositionZ();
    if (go->m_model)
        door.box = ReadDoorBox(*go->m_model);
    return door;
}

void AddNearDoor(std::vector<DoorWatch::NearDoor>& out, GameObject* go, std::uint32_t map, std::uint32_t instance)
{
    ObjectGuid const guid = go->GetGUID();
    for (DoorWatch::NearDoor const& door : out)
        if (door.guidHi == guid.GetRawValue(1) && door.guidLo == guid.GetRawValue(0))
            return;
    out.push_back(ReadNearDoor(go, map, instance));
}

std::vector<DoorWatch::NearDoor> const& RaidShutDoors(Map* map, std::uint32_t nowMs)
{
    struct Read
    {
        std::uint32_t at;
        std::vector<DoorWatch::NearDoor> doors;
    };
    static std::map<std::pair<std::uint32_t, std::uint32_t>, Read> reads;
    auto const key = std::make_pair(map->GetId(), map->GetInstanceId());
    auto const fresh = [nowMs](Read const& read) { return nowMs >= read.at && nowMs - read.at < 1000u; };
    auto const found = reads.find(key);
    if (found != reads.end() && fresh(found->second))
        return found->second.doors;
    for (auto it = reads.begin(); it != reads.end();)
        if (!fresh(it->second))
            it = reads.erase(it);
        else
            ++it;
    // Keep only observations across ticks because a grid can unload between reads.
    Read& read = reads.emplace(key, Read{nowMs, {}}).first->second;
    for (auto const& pair : map->GetObjectsStore().Data.FindContainer<GameObject>())
    {
        GameObject* const go = pair.second;
        if (ShutWithModel(go) && go->IsInWorld())
            read.doors.push_back(ReadNearDoor(go, key.first, key.second));
    }
    return read.doors;
}

void CollectNearDoors(Player* bot, std::vector<DoorWatch::NearDoor>& out)
{
    if (!bot || !bot->IsInWorld() || bot->IsBeingTeleported() || !bot->IsAlive() || !bot->GetMap())
        return;
    std::uint32_t const map = bot->GetMapId(), instance = bot->GetInstanceId();
    std::list<GameObject*> nearby;
    FindGameObjectOptions options;
    options.GameObjectType = GAMEOBJECT_TYPE_DOOR;
    options.IsSpawned = true;
    bot->GetGameObjectListWithOptionsInGrid(nearby, DoorWatch::kNearYd, options);
    for (GameObject* go : nearby)
    {
        if (!ShutWithModel(go) || go->GetMapId() != map || go->GetInstanceId() != instance)
            continue;
        AddNearDoor(out, go, map, instance);
    }
}

// A loop can reach a door beyond the party's sight. Keep the loaded doors of each active instance,
// including open ones that can close before the next refresh.
void CollectMapGates(Map* map, std::vector<DoorWatch::NearDoor>& out)
{
    for (auto const& pair : map->GetObjectsStore().Data.FindContainer<GameObject>())
    {
        GameObject* const go = pair.second;
        if (WatchDoorType(go) && go->IsInWorld() && go->isSpawned() && go->m_model)
            out.push_back(ReadNearDoor(go, map->GetId(), map->GetInstanceId()));
    }
}

void RefreshNearDoors(RunRec& rec, std::uint32_t nowMs)
{
    DoorWatch::State& state = rec.doorWatch;
    if (state.nearDoorsMs && nowMs >= state.nearDoorsMs && nowMs - state.nearDoorsMs < 1000u)
        return;
    state.nearDoorsMs = nowMs ? nowMs : 1u;
    std::vector<DoorWatch::NearDoor> doors;
    bool const raidVeto = tuning::OwnStepsShutDoorsOn() && tuning::OwnStepsShutDoorsRaidOn();
    std::map<Map*, std::vector<Player*>> raidMembers;
    auto const collect = [&](Player* bot)
    {
        if (raidVeto && bot && bot->IsInWorld() && bot->GetMap() && bot->GetMap()->IsRaid())
        {
            if (!bot->IsBeingTeleported() && bot->IsAlive())
                raidMembers[bot->GetMap()].push_back(bot);
            return;
        }
        CollectNearDoors(bot, doors);
    };
    collect(ObjectAccessor::FindPlayer(rec.leader));
    for (auto const& entry : rec.bound)
        collect(ObjectAccessor::FindPlayer(entry.first));
    for (auto const& [map, members] : raidMembers)
        for (DoorWatch::NearDoor const& door : RaidShutDoors(map, nowMs))
            if (std::any_of(members.begin(), members.end(), [&](Player const* member)
                { return member->GetExactDist(door.x, door.y, door.z) <= DoorWatch::kNearYd; }))
                doors.push_back(door);
    std::sort(doors.begin(), doors.end(), [](DoorWatch::NearDoor const& a, DoorWatch::NearDoor const& b)
    {
        if (a.map != b.map)
            return a.map < b.map;
        if (a.instance != b.instance)
            return a.instance < b.instance;
        if (a.guidHi != b.guidHi)
            return a.guidHi < b.guidHi;
        return a.guidLo < b.guidLo;
    });
    state.nearDoors = std::move(doors);
    state.nearGates.clear();
    if (tuning::FollowShutDoorWaitSec() > 0 || DungeonRun::Tuning().hazardRest || tuning::OwnStepsShutDoorsOn())
    {
        std::set<Map*> maps;
        auto const collectGates = [&](Player* bot)
        {
            if (bot && bot->IsInWorld() && !bot->IsBeingTeleported() && bot->GetMap() &&
                (raidVeto || bot->GetMap()->IsDungeon() ||
                    (DungeonRun::Tuning().hazardRest && bot->GetMap()->IsRaid())) &&
                maps.insert(bot->GetMap()).second)
                CollectMapGates(bot->GetMap(), state.nearGates);
        };
        collectGates(ObjectAccessor::FindPlayer(rec.leader));
        for (auto const& entry : rec.bound)
            collectGates(ObjectAccessor::FindPlayer(entry.first));
    }
    for (auto it = state.shutSince.begin(); it != state.shutSince.end();)
    {
        bool still = false;
        for (DoorWatch::NearDoor const& door : state.nearDoors)
            if (door.guidHi == it->first.hi && door.guidLo == it->first.lo)
            {
                still = true;
                break;
            }
        if (!still)
            it = state.shutSince.erase(it);
        else
            ++it;
    }
}
}

void SetReturnGateReader(Player* lead, DungeonRun::Facts& f)
{
    if (!lead || !lead->IsInWorld())
        return;
    uint32 const mapId = lead->GetMapId(), instanceId = lead->GetInstanceId();
    PhaseShift const phase = lead->GetPhaseShift();
    f.shutDoorsOnPiece = [mapId, instanceId, phase](float ax, float ay, float az, float bx, float by, float bz)
    {
        std::vector<std::uint32_t> out;
        Map* const map = sMapMgr->FindMap(mapId, instanceId);
        if (!map)
            return out;
        float const dx = bx - ax, dy = by - ay;
        ShutDoorNear check{ax + dx * 0.5f, ay + dy * 0.5f, std::sqrt(dx * dx + dy * dy) * 0.5f + kDoorBesideYd};
        // The party may be far away (revived at the entrance): the gate's grid is loaded for the read.
        map->LoadGridsInRange(check.x, check.y, check.range);
        std::list<GameObject*> found;
        Trinity::GameObjectListSearcher<ShutDoorNear> searcher(phase, found, check);
        Cell::VisitAllObjects(check.x, check.y, map, searcher, check.range);
        DoorWatch::Spot from, to;
        from.x = ax;
        from.y = ay;
        from.z = az;
        to.x = bx;
        to.y = by;
        to.z = bz;
        for (GameObject* go : found)
            if (DoorCrossedBySegment(go, phase, from, to))
                out.push_back(go->GetEntry());
        return out;
    };
}

DoorWatch::DoorBox ReadBossDoorBox(GameObject const& door)
{
    return door.m_model ? ReadDoorBox(*door.m_model) : DoorWatch::DoorBox{};
}

bool GuardPausedRunDoors(RunRec const& rec)
{
    return rec.run.state == DungeonRun::State::Paused && !rec.pl.guide && rec.run.plan &&
        (IsPlayerLed(rec) || rec.hasRealPlayer || rec.bindingPlayerInParty || rec.routeKeyGate);
}

void ResetBlockedRunPositions(RunRec& rec, uint32 nowMs)
{
    if (!GuardPausedRunDoors(rec))
        return;
    if (rec.doorWatch.nearGates.empty())
        rec.doorWatch.nearDoorsMs = 0;
    DoorWatchTick(rec, nowMs);
    if (!tuning::OwnStepsShutDoorsOn())
        return;
    auto const reset = [&](ObjectGuid guid)
    {
        Player* const bot = ObjectAccessor::FindPlayer(guid);
        if (!bot || !bot->IsInWorld() || !bot->IsAlive() || bot->IsBeingTeleported() || bot->GetTransport())
            return;
        Map* const map = bot->GetMap();
        if (!map || (map->IsRaid() ? !tuning::OwnStepsShutDoorsRaidOn() : !map->IsDungeon()))
            return;
        PlayerbotAI* const ai = PlayerbotAIStorage::Instance().GetAI(bot);
        if (!ai || !ai->GetAiObjectContext())
            return;
        DoorWatch::Spot const from{bot->GetMapId(), bot->GetInstanceId(),
            bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), true};
        ai::PositionMap& positions = ai->GetAiObjectContext()->GetValue<ai::PositionMap&>("position")->Get();
        auto const resetPoint = [&](char const* key)
        {
            auto const it = positions.find(key);
            if (it == positions.end() || !it->second.isSet() || it->second.mapId != from.map)
                return false;
            ai::PositionEntry& point = it->second;
            DoorWatch::Spot const to{from.map, from.instance, point.x, point.y, point.z, true};
            for (DoorWatch::NearDoor const& door : rec.doorWatch.nearGates)
            {
                if (door.map != from.map || door.instance != from.instance)
                    continue;
                ObjectGuid doorGuid;
                doorGuid.SetRawValue(door.guidHi, door.guidLo);
                GameObject* const go = map->GetGameObject(doorGuid);
                if (!ShutWithModel(go) || !go->InSamePhase(bot) ||
                    !DoorCrossedBySegment(go, bot->GetPhaseShift(), from, to))
                    continue;
                point.Set(from.x, from.y, from.z, from.map);
                return true;
            }
            return false;
        };
        if (ai->RunHoldActive() && resetPoint("stay"))
            StayWalkOrdered(ai->GetAiObjectContext()->GetValue<ai::LastMovement&>("last movement")->Get().stayWalk);
        if (resetPoint("return"))
            positions["random"].Reset();
    };
    reset(rec.leader);
    for (auto const& member : rec.bound)
        reset(member.first);
}

namespace
{
constexpr uint32 kVetoRecentMs = 6000;
constexpr uint32 kClickProofMs = 1500;
constexpr uint32 kLeadGateReopenMs = 20000;

struct GateVeto
{
    ObjectGuid door;
    uint32 instance = 0;
    uint32 sinceMs = 0;
    uint32 lastMs = 0;
    std::optional<std::size_t> routeRow;
};

struct PlayerGateClick
{
    ObjectGuid player;
    ObjectGuid door;
    uint32 atMs;
    bool sawShut;
};

struct PlayerClickGates
{
    uint32 map = 0;
    uint32 instance = 0;
    std::map<ObjectGuid, ClickGate> doors;
};

std::mutex ClickGateMutex;
std::map<ObjectGuid, GateVeto> GateVetoes;
std::map<std::pair<ObjectGuid, ObjectGuid>, uint32> PlayerGatesShut;
std::vector<PlayerGateClick> PlayerGateClicks;
std::map<ObjectGuid, PlayerClickGates> PlayerGates;

ObjectGuid DoorGuid(DoorWatch::NearDoor const& spot)
{
    ObjectGuid guid;
    guid.SetRawValue(spot.guidHi, spot.guidLo);
    return guid;
}

bool GateMemberHere(Player* member, Player* lead)
{
    return member && member->IsInWorld() && member->IsAlive() && !member->IsBeingTeleported() &&
        !member->GetTransport() && member->GetMap() == lead->GetMap() && member->GetGroup() == lead->GetGroup();
}

bool RealGroupMember(Player const* player)
{
    return player && player->GetSession() && !player->GetSession()->IsBot();
}

template <class Door>
std::optional<ObjectGuid> ActiveDoorUser(Door& door)
{
    if constexpr (requires { door.GetLootStateUnitGUID(); })
        return door.GetLootStateUnitGUID();
    else if constexpr (requires { door.getLootStateUnitGUID(); })
        return door.getLootStateUnitGUID();
    return std::nullopt;
}

DoorWatch::Spot AtGate(WorldObject const& object)
{
    DoorWatch::Spot p;
    p.x = object.GetPositionX();
    p.y = object.GetPositionY();
    p.z = object.GetPositionZ();
    return p;
}

int GateSide(DoorWatch::DoorBox const& box, WorldObject const& object)
{
    DoorWatch::Spot const p = AtGate(object);
    float const side = DoorWatch::DoorPlaneOffset(box, p.x, p.y, p.z);
    return side > 0.0f ? 1 : side < 0.0f ? -1 : 0;
}

DoorWatch::GateFight ReadGateFight(ClickGate const& gate, Player* lead, RunRec const& rec)
{
    auto const& box = gate.spot.box;
    int const leadSide = GateSide(box, *lead);
    DoorWatch::GateFight fight{true, GateMemberHere(lead, lead), 0, 0, DoorWatch::GatePlaneDistance(box, AtGate(*lead))};
    if (!fight.partyOneSide || fight.leadGateYd > DoorWatch::kGateFightLeadYd)
        return fight;

    std::set<ObjectGuid> seen;
    auto const readFoe = [&](Unit* foe)
    {
        if (!foe || !foe->IsAlive() || foe->IsFriendlyTo(lead) || !seen.insert(foe->GetGUID()).second)
            return;
        if (GateSide(box, *foe) == -leadSide &&
            DoorWatch::GatePlaneDistance(box, AtGate(*foe)) <= DoorWatch::kGateFightFoeYd)
        {
            Creature const* const creature = foe->ToCreature();
            if ((!creature || !creature->IsInEvadeMode()) && !foe->HasBreakableByDamageCrowdControlAura() &&
                !foe->HasUnitState(UNIT_STATE_STUNNED | UNIT_STATE_CONFUSED | UNIT_STATE_FLEEING | UNIT_STATE_ROOT))
                ++fight.foesBehind;
        }
        else if (!foe->IsPet() && !foe->IsTotem())
            ++fight.foesHere;
    };
    auto const readMember = [&](Player* member)
    {
        fight.partyOneSide &= GateSide(box, *member) == leadSide;
        readFoe(member->GetVictim());
        for (Unit* foe : member->getAttackers())
            readFoe(foe);
    };
    readMember(lead);
    for (auto const& [guid, binding] : rec.bound)
        if (Player* const member = ObjectAccessor::FindPlayer(guid); member != lead && GateMemberHere(member, lead))
            readMember(member);
    return fight;
}

void StopGateFightWalk(ClickGate& gate)
{
    if (!gate.fightWalk)
        return;
    auto const [guid, splineId] = *gate.fightWalk;
    gate.fightWalk.reset();
    Player* const bot = ObjectAccessor::FindPlayer(guid);
    if (bot && bot->IsInWorld() && bot->movespline && !bot->movespline->Finalized() && bot->movespline->GetId() == splineId)
        bot->StopMoving();
}

void ClearGateFight(ClickGate& gate)
{
    gate.fightSince.reset();
    StopGateFightWalk(gate);
}

void ReopenFightGate(ClickGate& gate, Player* lead, GameObject* door, uint32 nowMs, RunRec& rec)
{
    auto const canWalk = [lead](Player* bot)
    {
        return bot != lead && bot->getAttackers().empty() && !IsTankMember(bot) && !PlayerbotAI::IsHeal(bot);
    };
    if (gate.fightWalk)
    {
        auto const [guid, splineId] = *gate.fightWalk;
        Player* const bot = ObjectAccessor::FindPlayer(guid);
        if (!rec.bound.count(guid) || !GateMemberHere(bot, lead) || !canWalk(bot) || !bot->movespline ||
            bot->movespline->Finalized() || bot->movespline->GetId() != splineId)
            StopGateFightWalk(gate);
    }
    if (!gate.fightSince)
        gate.fightSince = nowMs;
    if (nowMs - *gate.fightSince < DoorWatch::kGateFightMs || (gate.lastClick && nowMs - *gate.lastClick < 1000))
        return;

    auto const& box = gate.spot.box;
    std::vector<std::pair<float, Player*>> openers;
    for (auto const& [guid, binding] : rec.bound)
        if (Player* const bot = ObjectAccessor::FindPlayer(guid); GateMemberHere(bot, lead) &&
            bot->GetSession() && bot->GetSession()->IsBot())
            openers.emplace_back(DoorWatch::GatePlaneDistance(box, AtGate(*bot)), bot);
    std::stable_sort(openers.begin(), openers.end(), [](auto const& a, auto const& b) { return a.first < b.first; });
    for (auto const& [distance, bot] : openers)
        if (tasks::ClickHeldGate(bot, door, lead))
        {
            gate.lastClick = nowMs;
            ClearGateFight(gate);
            if (door->GetGoState() != GO_STATE_READY && !door->m_model->IsCollisionEnabled())
                NoteTaskEvent(rec, nowMs, "open", int32(door->GetEntry()), "opened for a fight behind it");
            return;
        }

    // Clicking can stop a moving opener. Give it the next tick to click before issuing another walk.
    if (gate.fightWalk)
        return;
    for (auto const& [distance, bot] : openers)
        if (canWalk(bot))
        {
            auto const stand = DoorWatch::GatePoint(box, AtGate(*bot), GateSide(box, *lead) * 2.0f, 0.0f);
            if (tasks::WalkHeldGate(bot, door, box, stand, false))
            {
                gate.fightWalk = std::pair{bot->GetGUID(), bot->movespline->GetId()};
                return;
            }
        }
}

bool PlanAllowsClick(ai::DungeonPlan const& plan, uint32 entry)
{
    for (auto const& row : plan.steps)
        if (row.door == entry || (row.entry == entry && (row.kind == ai::PlanStepKind::WaitObject ||
            row.kind == ai::PlanStepKind::UseOn || row.openProof || (row.kind == ai::PlanStepKind::Open && row.item))))
            return false;
    for (auto const& need : plan.needs)
        if (need.object == entry && need.mode == ai::LegNeedMode::Door && !ai::PlanNeedIsHandDoor(need))
            return false;
    return true;
}

void RememberGate(std::map<ObjectGuid, ClickGate>& doors, Player* opener, GameObject* door, uint32 nowMs, uint8 leg)
{
    DoorWatch::NearDoor const spot = ReadNearDoor(door, opener->GetMapId(), opener->GetInstanceId());
    if (!DoorWatch::PlaneUsable(spot.box))
        return;
    ClickGate& gate = doors[door->GetGUID()];
    ClearGateFight(gate);
    if (gate.leg != leg || gate.spot.map != spot.map || gate.spot.instance != spot.instance)
        gate = {};
    gate.spot = spot;
    gate.lastClick = nowMs;
    gate.opener = opener->GetGUID();
    gate.openedMs = nowMs;
    gate.leg = leg;
}

bool GateVetoMature(ObjectGuid member, ClickGate const& gate, uint32 nowMs)
{
    std::lock_guard<std::mutex> lock(ClickGateMutex);
    auto const it = GateVetoes.find(member);
    if (it == GateVetoes.end() || it->second.door != DoorGuid(gate.spot) || it->second.instance != gate.spot.instance ||
        nowMs - it->second.lastMs > kVetoRecentMs || nowMs - it->second.lastMs > nowMs - gate.openedMs)
        return false;
    return std::min(nowMs - it->second.sinceMs, nowMs - gate.openedMs) >= 1500;
}

void ClearGateHold(ClickGate& gate)
{
    gate.held.clear();
    gate.firstReady.reset();
    gate.planeBlocked.reset();
    gate.lastHoldSample.reset();
    gate.wasOpen = false;
}

void RecoverGate(ClickGate& gate, Player* lead, GameObject* door, uint32 nowMs, RunRec* rec)
{
    auto const& box = gate.spot.box;
    int const leadSide = GateSide(box, *lead);
    bool const shut = ShutWithModel(door);
    if (!leadSide || !shut)
        ClearGateFight(gate);
    if (!leadSide)
    {
        ClearGateHold(gate);
        gate.holdMs.reset();
        return;
    }
    if (!shut && gate.held.empty() && !gate.holdMs)
        return;

    bool const watchFight = rec && shut && tuning::FollowShutDoorWaitSec() > 0;
    bool partyInCombat = watchFight && lead->IsInCombat();
    std::vector<Player*> waiting;
    bool recover = gate.holdMs.has_value();
    bool planeBlocked = false;
    for (Group::MemberSlot const& slot : lead->GetGroup()->GetMemberSlots())
    {
        Player* const member = ObjectAccessor::FindPlayer(slot.guid);
        if (!GateMemberHere(member, lead))
            continue;
        auto const at = AtGate(*member);
        bool const inLeaf = DoorWatch::InDoorLeaf(box, at);
        planeBlocked |= inLeaf && std::abs(DoorWatch::DoorPlaneOffset(box, at.x, at.y, at.z)) <= 0.3f;
        if (member == lead || !member->GetSession() || !member->GetSession()->IsBot() ||
            (rec && !rec->bound.count(slot.guid)))
            continue;
        if (!rec)
        {
            auto* const ai = PlayerbotAIStorage::Instance().GetAI(member);
            if (!ai || ai::PlayerDungeonRealPlayer(ai, member) != lead)
                continue;
            // Under a paused run the run's own door rules hold him on his side.
            if (!BotInRunningRun(member) && BotRunNearGates(member, true))
                continue;
        }
        if (watchFight && !partyInCombat)
            partyInCombat = member->IsInCombat();
        int const side = GateSide(box, *member);
        // Already through: he has nothing to cross, also when he stands with his back to the shut leaf.
        if (side == leadSide)
            continue;
        waiting.push_back(member);
        if (shut && !recover)
            recover = inLeaf || GateVetoMature(slot.guid, gate, nowMs);
    }
    if (!recover || waiting.empty())
    {
        if (rec && waiting.empty() && partyInCombat && DoorWatch::FightBehindGate(ReadGateFight(gate, lead, *rec)))
            ReopenFightGate(gate, lead, door, nowMs, *rec);
        else
            ClearGateFight(gate);
        ClearGateHold(gate);
        gate.holdMs.reset();
        return;
    }

    ClearGateFight(gate);
    std::erase_if(gate.held, [&](auto const& held)
    {
        return std::none_of(waiting.begin(), waiting.end(), [&](Player* member) { return member->GetGUID() == held.first; });
    });
    bool const clockRuns = !lead->IsInCombat() && lead->getAttackers().empty();
    if (!gate.holdMs)
        gate.holdMs = 0;
    if (clockRuns && gate.lastHoldSample)
        *gate.holdMs += nowMs - *gate.lastHoldSample;
    gate.lastHoldSample = clockRuns ? std::optional<uint32>{nowMs} : std::nullopt;

    std::vector<std::pair<float, Player*>> openers;
    bool allNear = true;
    bool open = door->GetGoState() != GO_STATE_READY && !door->m_model->IsCollisionEnabled();
    if (!open)
        gate.wasOpen = false;
    if (!shut || !planeBlocked)
        gate.planeBlocked.reset();
    else if (!gate.planeBlocked)
        gate.planeBlocked = nowMs;

    for (std::size_t i = 0; i < waiting.size(); ++i)
    {
        Player* const member = waiting[i];
        auto const at = AtGate(*member);
        int const side = GateSide(box, *member);
        float const lane = float(i) - float(waiting.size() - 1) * 0.5f;
        auto& held = gate.held.try_emplace(member->GetGUID(), ClickGateMember{-leadSide, lane}).first->second;
        if (side)
            held.side = side;
        if (!open)
            held.lane = lane;
        float const distance = DoorWatch::GatePlaneDistance(box, at);
        allNear &= distance <= 3.0f;
        if (distance <= 3.0f && !gate.firstReady)
            gate.firstReady = nowMs;
        if (shut && distance <= 3.0f)
            openers.emplace_back(distance, member);
    }

    bool const leadReopens = rec && clockRuns && tuning::FollowShutDoorWaitSec() > 0 && *gate.holdMs >= kLeadGateReopenMs;
    bool const clickDue = !leadReopens && gate.firstReady && nowMs != *gate.firstReady &&
        (allNear || nowMs - *gate.firstReady >= 8000) &&
        (!gate.planeBlocked || nowMs - *gate.planeBlocked >= 2000) &&
        (!gate.lastClick || nowMs - *gate.lastClick >= 1000);

    for (Player* member : waiting)
    {
        auto const at = AtGate(*member);
        auto const& held = gate.held.at(member->GetGUID());
        bool const closeBy = DoorWatch::GatePlaneDistance(box, at) <= 3.0f;
        if (open && (gate.wasOpen ? held.crossNow : closeBy))
            continue;
        bool const touching = DoorWatch::InDoorLeaf(box, at) &&
            std::abs(DoorWatch::DoorPlaneOffset(box, at.x, at.y, at.z)) <= 0.3f;
        if (clickDue && shut && closeBy && !touching)
            continue; // Let the opener stop moving before it uses the gate.
        auto const stand = DoorWatch::GatePoint(box, at, held.side * 2.0f, held.lane);
        if (std::hypot(at.x - stand.x, at.y - stand.y) > 0.25f)
            tasks::WalkHeldGate(member, door, box, stand, false);
    }

    if (clickDue && !openers.empty())
    {
        std::stable_sort(openers.begin(), openers.end(), [](auto const& a, auto const& b) { return a.first < b.first; });
        for (auto const& candidate : openers)
            if (tasks::ClickHeldGate(candidate.second, door, rec ? lead : nullptr))
            {
                gate.lastClick = nowMs;
                open = door->GetGoState() != GO_STATE_READY && !door->m_model->IsCollisionEnabled();
                if (open && rec)
                    NoteTaskEvent(*rec, nowMs, "open", int32(door->GetEntry()), "reopened by a waiting party member");
                break;
            }
    }
    if (open)
    {
        gate.firstReady.reset();
        for (Player* member : waiting)
        {
            auto const at = AtGate(*member);
            auto& held = gate.held.at(member->GetGUID());
            if (!gate.wasOpen)
                held.crossNow = DoorWatch::GatePlaneDistance(box, at) <= 3.0f;
            if (held.crossNow)
                tasks::WalkHeldGate(member, door, box, DoorWatch::GatePoint(box, at, leadSide * 3.0f, held.lane), true);
        }
    }
    gate.wasOpen = open;
}
}

bool PlainClickGate(GameObject* door)
{
    if (!door || !door->isSpawned() || !door->m_model || !door->GetGOInfo())
        return false;
    auto const& info = *door->GetGOInfo();
    return DoorWatch::PlainTimedDoor(door->GetGoType() == GAMEOBJECT_TYPE_DOOR,
        info.GetLockId() != 0 || door->HasFlag(GO_FLAG_LOCKED), door->GetScriptId() != 0 || !info.AIName.empty(),
        !door->HasFlag(GO_FLAG_NOT_SELECTABLE), info.GetAutoCloseTime() > 0);
}

void NoteRunGateOpened(RunRec& rec, Player* opener, GameObject* door)
{
    auto const* row = DungeonRun::Current(rec.run);
    if (!row || IsPlayerLed(rec) || rec.run.state != DungeonRun::State::Running ||
        !opener->GetMap()->IsNonRaidDungeon() || !PlanAllowsClick(*rec.run.plan, door->GetEntry()))
        return;
    RememberGate(rec.clickGates, opener, door, GameTime::GetGameTimeMS(), row->leg);
}

void NoteClickGateVeto(Player* bot, DoorWatch::NearDoor const& spot, bool routeWalk)
{
    if (!bot->GetMap()->IsNonRaidDungeon())
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    ObjectGuid const door = DoorGuid(spot);
    std::lock_guard<std::mutex> lock(ClickGateMutex);
    GateVeto& veto = GateVetoes[bot->GetGUID()];
    if (veto.door != door || veto.instance != spot.instance || nowMs - veto.lastMs > kVetoRecentMs)
        veto = {door, spot.instance, nowMs, nowMs, std::nullopt};
    veto.lastMs = nowMs;
    veto.routeRow.reset();
    if (RunRec const* rec = routeWalk ? Find(bot->GetGUID()) : nullptr;
        rec && rec->run.state == DungeonRun::State::Running && rec->run.phase == DungeonRun::Phase::Walk)
        veto.routeRow = rec->run.step;
}

void NotePlayerGateShut(ObjectGuid player, DoorWatch::NearDoor const& spot)
{
    std::lock_guard<std::mutex> lock(ClickGateMutex);
    PlayerGatesShut[{player, DoorGuid(spot)}] = GameTime::GetGameTimeMS();
}

void OnPlayerGateClick(WorldSession* session, WorldPacket& packet)
{
    if (!session || session->IsBot() || packet.GetOpcode() != CMSG_GAME_OBJ_USE)
        return;
    Player const* const sender = session->GetPlayer();
    if (!sender)
        return;
    ObjectGuid guid;
    try
    {
        WorldPacket copy(packet);
        copy >> guid;
    }
    catch (ByteBufferException const&)
    {
        return;
    }
    if (!guid.IsGameObject())
        return;
    uint32 const nowMs = GameTime::GetGameTimeMS();
    std::lock_guard<std::mutex> lock(ClickGateMutex);
    ObjectGuid const player = sender->GetGUID();
    auto const shut = PlayerGatesShut.find({player, guid});
    bool const sawShut = shut != PlayerGatesShut.end() && nowMs - shut->second <= kClickProofMs;
    if (PlayerGateClicks.size() < 512)
    {
        PlayerGateClicks.push_back({player, guid, nowMs, sawShut});
        if (sawShut)
            PlayerGatesShut.erase(shut);
    }
}

void TickPlayerClickGates(uint32 nowMs)
{
    std::vector<PlayerGateClick> clicks;
    {
        std::lock_guard<std::mutex> lock(ClickGateMutex);
        clicks.swap(PlayerGateClicks);
        std::erase_if(PlayerGatesShut, [nowMs](auto const& e) { return nowMs - e.second > kClickProofMs; });
        std::erase_if(GateVetoes, [nowMs](auto const& e) { return nowMs - e.second.lastMs > kVetoRecentMs; });
    }
    for (auto click : clicks)
    {
        Player* const player = ObjectAccessor::FindPlayer(click.player);
        Group* const group = player ? player->GetGroup() : nullptr;
        if (nowMs - click.atMs > kClickProofMs || !group || group->isRaidGroup() ||
            !player->IsInWorld() || !player->IsAlive() || !player->GetMap()->IsNonRaidDungeon())
            continue;
        GameObject* const door = player->GetMap()->GetGameObject(click.door);
        if (!PlainClickGate(door))
            continue;
        if (door->GetGoState() == GO_STATE_READY)
        {
            if (player->GetGameObjectIfCanInteractWith(click.door) != door)
                continue;
            click.sawShut = true;
            std::lock_guard<std::mutex> lock(ClickGateMutex);
            if (PlayerGateClicks.size() < 512)
                PlayerGateClicks.push_back(click);
            continue;
        }
        if (door->getLootState() != GO_ACTIVATED)
            continue;
        auto const user = ActiveDoorUser(*door);
        bool const confirmed = user && !user->IsEmpty() ? *user == click.player :
            click.sawShut && player->GetGameObjectIfCanInteractWith(click.door) == door;
        if (!confirmed)
            continue;
        auto const& plans = ai::GetDungeonPlans();
        auto const names = plans.PlansOnMap(player->GetMapId());
        if (std::any_of(names.begin(), names.end(), [&](auto const& name)
            { return !PlanAllowsClick(*plans.Find(name), door->GetEntry()); }))
            continue;
        PlayerClickGates& state = PlayerGates[group->GetGUID()];
        if (state.map != player->GetMapId() || state.instance != player->GetInstanceId())
            state = {player->GetMapId(), player->GetInstanceId(), {}};
        RememberGate(state.doors, player, door, click.atMs, 0);
    }
    for (auto it = PlayerGates.begin(); it != PlayerGates.end();)
    {
        auto& state = it->second;
        std::erase_if(state.doors, [&](auto const& e)
        {
            Player* const player = ObjectAccessor::FindPlayer(e.second.opener);
            return !player || !player->IsInWorld() || !player->GetGroup() || player->GetGroup()->GetGUID() != it->first ||
                player->GetMapId() != state.map || player->GetInstanceId() != state.instance;
        });
        for (auto& [guid, gate] : state.doors)
        {
            Player* const player = ObjectAccessor::FindPlayer(gate.opener);
            GameObject* const door = player->GetMap()->GetGameObject(guid);
            if (!player->IsAlive())
                ClearGateHold(gate);
            else if (PlainClickGate(door))
                RecoverGate(gate, player, door, nowMs, nullptr);
        }
        it = state.doors.empty() ? PlayerGates.erase(it) : std::next(it);
    }
}

void TickRunClickGates(RunRec& rec, uint32 nowMs)
{
    if (rec.clickGates.empty())
        return;
    auto const clearFights = [&]
    {
        for (auto& [guid, gate] : rec.clickGates)
            ClearGateFight(gate);
    };
    if (IsPlayerLed(rec))
    {
        clearFights();
        return;
    }
    Player* const lead = ObjectAccessor::FindPlayer(rec.leader);
    Group* const group = lead ? lead->GetGroup() : nullptr;
    auto const* row = DungeonRun::Current(rec.run);
    if (rec.run.state != DungeonRun::State::Running || !lead || !lead->IsAlive())
    {
        for (auto& [guid, gate] : rec.clickGates)
        {
            ClearGateFight(gate);
            ClearGateHold(gate);
            if (rec.run.state != DungeonRun::State::Running)
                gate.holdMs.reset();
        }
        return;
    }
    if (!row || !group || !lead->IsInWorld() || !lead->GetMap()->IsNonRaidDungeon())
    {
        clearFights();
        return;
    }
    for (auto it = rec.clickGates.begin(); it != rec.clickGates.end();)
    {
        ClickGate& gate = it->second;
        if (gate.leg != row->leg || gate.spot.map != lead->GetMapId() || gate.spot.instance != lead->GetInstanceId())
        {
            ClearGateFight(gate);
            it = rec.clickGates.erase(it);
        }
        else
            ++it;
    }
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (RealGroupMember(ObjectAccessor::FindPlayer(slot.guid)))
        {
            clearFights();
            rec.clickGates.clear();
            return;
        }
    for (auto& [guid, gate] : rec.clickGates)
        if (GameObject* const door = lead->GetMap()->GetGameObject(guid); PlainClickGate(door))
            RecoverGate(gate, lead, door, nowMs, &rec);
        else
            ClearGateFight(gate);
}

namespace
{
constexpr uint32 kRouteKeyGateWaitMs = 60000;
constexpr float kRouteKeyGateRangeYd = 40.0f;

ObjectGuid TakeRouteKeyGateVeto(RunRec const& rec, Player const* lead, uint32 nowMs)
{
    std::lock_guard<std::mutex> lock(ClickGateMutex);
    auto const it = GateVetoes.find(rec.leader);
    if (it == GateVetoes.end())
        return {};
    GateVeto& veto = it->second;
    auto const routeRow = std::exchange(veto.routeRow, std::nullopt);
    if (!lead || routeRow != rec.run.step || rec.run.phase != DungeonRun::Phase::Walk ||
        veto.instance != lead->GetInstanceId() || nowMs - veto.lastMs > kVetoRecentMs)
        return {};
    return veto.door;
}

std::optional<RouteKeyGate> FindRouteKeyGate(RunRec const& rec, Player* lead, ai::PlanStep const& row,
    uint32 nowMs, ObjectGuid refused)
{
    if (refused.IsEmpty())
        return std::nullopt;
    GameObject* const door = lead->GetMap()->GetGameObject(refused);
    if (!ShutWithModel(door) || door->GetGoType() != GAMEOBJECT_TYPE_DOOR || !door->InSamePhase(lead) ||
        door->HasFlag(GO_FLAG_NOT_SELECTABLE))
        return std::nullopt;
    auto const spot = ReadNearDoor(door, lead->GetMapId(), lead->GetInstanceId());
    if (!DoorWatch::PlaneUsable(spot.box) ||
        lead->GetExactDist(spot.x, spot.y, spot.z) > kRouteKeyGateRangeYd || row.door == spot.entry)
        return std::nullopt;
    auto const planned = DungeonRun::LegWatchedDoors(rec.run);
    uint32 key = 0;
    bool opens = false;
    if (std::find(planned.begin(), planned.end(), spot.entry) != planned.end() ||
        !tasks::Locked(lead, door, key, opens) || (!key && !tasks::LockpickingNeeded(lead, door)))
        return std::nullopt;
    return RouteKeyGate{spot, rec.run.step, -GateSide(spot.box, *lead), nowMs};
}

void HoldRouteGatePosition(Player* bot)
{
    PlayerbotAI* const botAi = PlayerbotAIStorage::Instance().GetAI(bot);
    if (!botAi || !botAi->GetAiObjectContext() || !botAi->RunHoldActive())
        return;
    auto* const context = botAi->GetAiObjectContext();
    auto& movement = context->GetValue<ai::LastMovement&>("last movement")->Get();
    auto& stay = context->GetValue<ai::PositionMap&>("position")->Get()["stay"];
    if (bot->movespline && !bot->movespline->Finalized() &&
        bot->movespline->GetId() == movement.clickGateSplineId)
    {
        auto const end = bot->movespline->FinalDestination();
        stay.Set(end.x, end.y, end.z, bot->GetMapId());
    }
    else
        stay.Set(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), bot->GetMapId());
    StayWalkOrdered(movement.stayWalk);
}

bool ReadRouteKeyGate(RunRec& rec, Player* lead, DungeonRun::Facts& f, uint32 nowMs, ObjectGuid refused)
{
    auto const* row = DungeonRun::Current(rec.run);
    auto& gate = rec.routeKeyGate;
    if (!row || !lead->GetGroup() || !lead->GetMap()->IsNonRaidDungeon() || IsPlayerLed(rec) || rec.hasRealPlayer ||
        !f.players.empty() || !tuning::OwnStepsShutDoorsOn() || rec.run.state != DungeonRun::State::Running)
    {
        gate.reset();
        return false;
    }
    if (gate && (gate->row != rec.run.step || gate->spot.instance != lead->GetInstanceId() ||
        gate->spot.map != lead->GetMapId() ||
        lead->GetExactDist(gate->spot.x, gate->spot.y, gate->spot.z) > kRouteKeyGateRangeYd))
        gate.reset();
    if (!gate && DungeonRun::DoorWalkRow(*row) && ai::StepForTeam(*row, f.team))
        gate = FindRouteKeyGate(rec, lead, *row, nowMs, refused);
    if (!gate)
        return false;
    auto const& spot = gate->spot;
    bool const gateFight = f.anyInCombat &&
        std::any_of(f.members.begin(), f.members.end(), [&](DungeonRun::MemberFact const& member)
        {
            return member.inCombat && !member.offPlanMap && !member.otherCopy &&
                ai::PlanDistance(member.x, member.y, member.z, spot.x, spot.y, spot.z) <= kRouteKeyGateRangeYd;
        });
    if (gateFight || f.leadInCombat || f.leadHasAttacker || f.leadInWater || f.leadFalling ||
        f.leadOffFloor || f.leadOnTransport)
    {
        if (rec.run.clickGateHeld)
            gate->startedMs = nowMs;
        return false;
    }
    GameObject* const door = lead->GetMap()->GetGameObject(DoorGuid(spot));
    if (!door || !door->isSpawned() || !door->m_model)
    {
        gate.reset();
        return false;
    }
    auto const& box = spot.box;
    std::vector<Player*> waiting;
    Player* opener = nullptr;
    uint32 key = 0;
    bool allRead = true;
    bool const expired = nowMs - gate->startedMs >= kRouteKeyGateWaitMs;
    bool const open = door->GetGoState() != GO_STATE_READY && !door->m_model->IsCollisionEnabled();
    for (auto const& slot : lead->GetGroup()->GetMemberSlots())
    {
        if (slot.guid != rec.leader && !rec.bound.count(slot.guid))
            continue;
        Player* const member = ObjectAccessor::FindPlayer(slot.guid);
        if (!GateMemberHere(member, lead) || !member->GetSession() || !member->GetSession()->IsBot() ||
            !door->InSamePhase(member) ||
            member->GetExactDist(spot.x, spot.y, spot.z) > kRouteKeyGateRangeYd)
        {
            allRead = false;
            continue;
        }
        if (GateSide(box, *member) != gate->exitSide || DoorWatch::InDoorLeaf(box, AtGate(*member)))
            waiting.push_back(member);
        else if (rec.run.clickGateStayed && !expired)
            HoldRouteGatePosition(member);
        bool qualifies = false;
        if (!open && tasks::Locked(member, door, key, qualifies) && qualifies && (!opener || member == lead))
            opener = member;
    }
    if (waiting.empty() && allRead)
    {
        gate.reset();
        return false;
    }
    // Keep the expired record while the usual missing-member rules take over on this row.
    if (expired && !allRead)
        return false;
    if (!rec.run.clickGateHeld)
        gate->startedMs = nowMs;
    f.clickGateName = std::string(door->GetName()) + " (" + std::to_string(door->GetEntry()) + ")";
    f.clickGateRoute = true;
    f.clickGateExpired = nowMs - gate->startedMs >= kRouteKeyGateWaitMs;
    if (!open && !opener && allRead)
    {
        ItemTemplate const* const item = key ? sObjectMgr->GetItemTemplate(key) : nullptr;
        uint32 const pick = tasks::LockpickingNeeded(lead, door);
        std::string required = key ? (item ? std::string(item->GetName(LOCALE_enUS)) + " (item " +
            std::to_string(key) + ")" : "item " + std::to_string(key)) : "";
        if (pick)
            required += (key ? " or Lockpicking " : "Lockpicking ") + std::to_string(pick);
        f.clickGateMissingKey = f.clickGateName + " is shut. No living member can open it. Need " + required + ".";
    }
    if (!rec.run.clickGateStayed || f.clickGateExpired)
        return true;
    if (opener && ShutWithModel(door))
    {
        auto const at = AtGate(*opener);
        bool const atDoor = DoorWatch::GatePlaneDistance(box, at) <= 3.0f &&
            opener->GetGameObjectIfCanInteractWith(door->GetGUID()) == door;
        if (atDoor && tasks::ClickHeldGate(opener, door, lead, true))
        {
            if (door->GetGoState() != GO_STATE_READY && !door->m_model->IsCollisionEnabled())
                NoteTaskEvent(rec, nowMs, "open", int32(door->GetEntry()),
                    "door " + std::to_string(door->GetEntry()) + " opened by " + opener->GetName());
        }
        else if (!atDoor)
        {
            DoorWatch::Spot stand;
            if (DoorWatch::DoorOpenStand(box, at, 1.5f, stand) &&
                tasks::WalkHeldGate(opener, door, box, stand, false))
                HoldRouteGatePosition(opener);
        }
    }
    if (open)
        for (Player* member : waiting)
        {
            auto const at = AtGate(*member);
            bool const entering = GateSide(box, *member) != gate->exitSide;
            bool const approach = entering && DoorWatch::GatePlaneDistance(box, at) > 3.0f;
            auto const stand = DoorWatch::GatePoint(box, at, gate->exitSide * (approach ? -2.0f : 3.0f), 0.0f);
            if (tasks::WalkHeldGate(member, door, box, stand, entering && !approach))
                HoldRouteGatePosition(member);
        }
    return true;
}
}

void ReadClickGateHold(RunRec& rec, Player* lead, DungeonRun::Facts& f, uint32 nowMs)
{
    ObjectGuid const refused = TakeRouteKeyGateVeto(rec, lead, nowMs);
    if (!lead || !lead->IsAlive() || !f.leadAlive)
    {
        rec.routeKeyGate.reset();
        for (auto& [guid, gate] : rec.clickGates)
        {
            ClearGateFight(gate);
            ClearGateHold(gate);
        }
        return;
    }
    if (DungeonRun::ClickGateRecoveryDue(rec.run, f))
    {
        rec.routeKeyGate.reset();
        return;
    }
    if (ReadRouteKeyGate(rec, lead, f, nowMs, refused))
        return;
    int const sec = tuning::FollowShutDoorWaitSec();
    if (!sec || !f.players.empty())
        return;
    for (auto const& [guid, gate] : rec.clickGates)
    {
        if (gate.held.empty())
            continue;
        GameObject* const door = lead->GetMap()->GetGameObject(guid);
        if (!PlainClickGate(door))
            continue;
        f.clickGateName = std::string(door->GetName()) + " (" + std::to_string(door->GetEntry()) + ")";
        f.clickGateWaitMs = gate.holdMs.value_or(0);
        bool const shut = ShutWithModel(door);
        f.clickGateExpired = f.clickGateWaitMs >= uint32(sec) * 1000u;
        if (shut && f.clickGateWaitMs >= kLeadGateReopenMs && !f.leadInCombat && !f.leadHasAttacker &&
            (!gate.planeBlocked || nowMs - *gate.planeBlocked >= 2000) &&
            (!gate.lastClick || nowMs - *gate.lastClick >= 1000))
        {
            f.clickGateReopen = door->GetEntry();
            f.doorNeedRead = true;
            f.doorNeedState = 0;
            f.doorNeedX = gate.spot.x;
            f.doorNeedY = gate.spot.y;
            f.doorNeedZ = gate.spot.z;
        }
        if (rec.run.gateBackOrder.empty() && !f.leadInCombat && !f.leadHasAttacker &&
            lead->GetExactDist(gate.spot.x, gate.spot.y, gate.spot.z) > DungeonRun::kGateWaitBackYd)
            for (auto const& [member, held] : gate.held)
            {
                ai::ApproachPoint back;
                Player* const bot = ObjectAccessor::FindPlayer(member);
                float const radius = DungeonRun::kGateWaitBackYd - DungeonRun::kExactStayRangeYd - 0.25f;
                if (ai::FollowShutDoorLeadBack(bot, gate.spot, radius, back.x, back.y, back.z) &&
                    DoorApproachPacksClear(lead, {{f.leadX, f.leadY, f.leadZ}, back}))
                {
                    f.clickGateBack = back;
                    break;
                }
            }
        return;
    }
}

void DoorWatchTick(RunRec& rec, uint32 nowMs)
{
    DoorWatch::State& state = rec.doorWatch;
    if (rec.endedMs)
        return;
    if (!GuardPausedRunDoors(rec) && (IsPlayerLed(rec) || rec.run.state != DungeonRun::State::Running || !rec.run.plan))
    {
        state.last.clear();
        state.shutSince.clear();
        state.nearDoors.clear();
        state.nearGates.clear();
        return;
    }
    RefreshNearDoors(rec, nowMs);
    ClearOpenDoors(state);
    bool const raidVeto = tuning::OwnStepsShutDoorsOn() && tuning::OwnStepsShutDoorsRaidOn();

    struct Candidate
    {
        GameObject* go = nullptr;
        bool shutNow = false;
        bool shutPrev = false;
        std::uint32_t shutSinceMs = 0;
        DoorWatch::NearDoor spot;
    };
    std::vector<Candidate> candidates;
    candidates.reserve(state.nearDoors.size());
    for (DoorWatch::NearDoor const& spot : state.nearDoors)
    {
        Map* map = sMapMgr->FindMap(spot.map, spot.instance);
        ObjectGuid guid;
        guid.SetRawValue(spot.guidHi, spot.guidLo);
        GameObject* go = map ? map->GetGameObject(guid) : nullptr;
        bool const shut = ShutWithModel(go);
        DoorWatch::DoorKey const key{spot.guidHi, spot.guidLo};
        auto const prev = state.shutSince.find(key);
        bool const prevShut = prev != state.shutSince.end();
        std::uint32_t const shutSince = shut ? (prevShut ? prev->second : nowMs) : 0;
        candidates.push_back(Candidate{shut ? go : nullptr, shut, prevShut, shutSince, spot});
    }

    std::vector<ObjectGuid> members;
    members.push_back(rec.leader);
    for (auto const& entry : rec.bound)
        members.push_back(entry.first);
    std::set<DoorWatch::MemberId> present;
    for (ObjectGuid const guid : members)
    {
        DoorWatch::MemberId const id{guid.GetRawValue(1), guid.GetRawValue(0)};
        present.insert(id);
        Player* bot = ObjectAccessor::FindPlayer(guid);
        if (!bot || !bot->IsInWorld() || bot->IsBeingTeleported() || !bot->IsAlive())
        {
            state.last.erase(id);
            continue;
        }
        Map* map = bot->GetMap();
        if (!map)
        {
            state.last.erase(id);
            continue;
        }
        DoorWatch::Spot now;
        now.map = bot->GetMapId();
        now.instance = bot->GetInstanceId();
        now.x = bot->GetPositionX();
        now.y = bot->GetPositionY();
        now.z = bot->GetPositionZ();
        now.valid = true;
        DoorWatch::Track& track = state.last[id];
        DoorWatch::Steps const steps = DoorWatch::TakeSample(track, now, nowMs);
        std::map<DoorWatch::DoorKey, int> previousTouches;
        previousTouches.swap(track.planeTouches);
        if (!steps.raw && !steps.walked)
            continue;
        PhaseShift const phase = bot->GetPhaseShift();
        for (Candidate const& candidate : candidates)
        {
            if (!candidate.go)
                continue;
            if (candidate.spot.map != now.map || candidate.spot.instance != now.instance)
                continue;
            if (raidVeto && map->IsRaid() && !candidate.go->InSamePhase(bot))
                continue;
            DoorWatch::NearDoor const& spot = candidate.spot;
            DoorWatch::Spot from;
            auto const rays = [&candidate, &phase](DoorWatch::Spot const& a, DoorWatch::Spot const& b)
            {
                return DoorCrossedBySegment(candidate.go, phase, a, b);
            };
            DoorWatch::DoorKey const key{spot.guidHi, spot.guidLo};
            auto const touch = previousTouches.find(key);
            int touchSide = touch == previousTouches.end() ? 0 : touch->second;
            bool const crossed = DoorWatch::CrossedShutDoor(spot.box, candidate.shutNow, candidate.shutPrev,
                candidate.shutSinceMs, steps, rays, from, touchSide);
            if (touchSide)
                track.planeTouches.emplace(key, touchSide);
            if (!crossed)
                continue;
            DoorWatch::Spot const& to = steps.now;
            float const doorYd = DoorWatch::PointSegmentDistance(spot.x, spot.y, spot.z, from.x, from.y, from.z,
                to.x, to.y, to.z);
            if (!DoorWatch::ReportDue(state, spot.entry, spot.guidHi, spot.guidLo, now.map, now.instance, id, nowMs))
                continue;
            std::string const text = DoorWatch::EventText(spot.entry, bot->GetName(), rec.run.step + 1, doorYd);
            NoteTaskEvent(rec, nowMs, "door-walked-through", -1, text);
            // The watch writes only its own set; ReopenCrossedDoors still reads doorsWalkedThrough. The counter
            // counts each door once across both sets.
            if (DoorWatch::WatchNoteDoor(rec.run.doorsSeenShut, rec.run.doorsWalkedThrough, spot.entry))
                ++rec.run.doorWalkedThrough;
        }
    }
    for (Candidate const& candidate : candidates)
    {
        DoorWatch::DoorKey const key{candidate.spot.guidHi, candidate.spot.guidLo};
        if (candidate.shutNow)
            state.shutSince[key] = candidate.shutSinceMs;
        else
            state.shutSince.erase(key);
    }
    // A member no longer in the run (or its last spot) starts fresh if it comes back.
    for (auto it = state.last.begin(); it != state.last.end();)
        if (!present.count(it->first))
            it = state.last.erase(it);
        else
            ++it;
}
}
}

#endif
