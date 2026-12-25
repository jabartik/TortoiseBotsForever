// The world thread samples while the maps are idle, so the bot positions and door collision models agree.
#include "host/TbCoreGlue.h"
#include "host/run/TbRunDoorWatch.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/run/TbRun.h"
#include "runtime/RunDoorWatchPolicy.h"

#include "Cell.h"
#include "CellImpl.h"
#include "GameObject.h"
#include "GameObjectModel.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Map.h"
#include "MapManager.h"
#include "ModelIgnoreFlags.h"
#include "ObjectAccessor.h"
#include "Phasing/PhaseShift.h"
#include "Player.h"
#include "SharedDefines.h"
#include "WorldModel.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <list>
#include <map>
#include <set>
#include <string>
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
    float heightYd, bool shortStep = false)
{
    if (!door || !door->m_model)
        return false;
    float const ax = from.x, ay = from.y, az = from.z + heightYd;
    float const bx = to.x, by = to.y, bz = to.z + heightYd;
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (length == 0.0f || (!shortStep && length < 0.01f))
        return false;
    G3D::Ray const ray(G3D::Vector3(ax, ay, az), G3D::Vector3(dx / length, dy / length, dz / length));
    float const limit = shortStep ? std::nextafter(length, std::numeric_limits<float>::infinity()) : length;
    float dist = limit;
    return door->m_model->IntersectRay(ray, dist, true, phaseShift, VMAP::ModelIgnoreFlags::Nothing) && dist <= limit;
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

void AddNearDoor(std::vector<DoorWatch::NearDoor>& out, GameObject* go, std::uint32_t map, std::uint32_t instance)
{
    ObjectGuid const guid = go->GetGUID();
    std::uint64_t const hi = guid.GetRawValue(1), lo = guid.GetRawValue(0);
    for (DoorWatch::NearDoor const& door : out)
        if (door.guidHi == hi && door.guidLo == lo && door.map == map && door.instance == instance)
            return;
    DoorWatch::NearDoor door;
    door.entry = go->GetEntry();
    door.guidHi = hi;
    door.guidLo = lo;
    door.map = map;
    door.instance = instance;
    door.x = go->GetPositionX();
    door.y = go->GetPositionY();
    door.z = go->GetPositionZ();
    if (go->m_model)
        door.box = ReadDoorBox(*go->m_model);
    out.push_back(door);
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
        if (WatchDoorType(go) && go->m_model && go->GetMapId() == map && go->GetInstanceId() == instance)
            AddNearDoor(out, go, map, instance);
}

// Keep open doors in the list so one that shuts can be observed on the next watch sample.
void RefreshNearDoors(RunRec& rec, std::uint32_t nowMs)
{
    DoorWatch::State& state = rec.doorWatch;
    if (state.nearDoorsMs && nowMs >= state.nearDoorsMs && nowMs - state.nearDoorsMs < 1000u)
        return;
    state.nearDoorsMs = nowMs ? nowMs : 1u;
    std::vector<DoorWatch::NearDoor> doors;
    CollectNearDoors(ObjectAccessor::FindPlayer(rec.leader), doors);
    for (auto const& entry : rec.bound)
        CollectNearDoors(ObjectAccessor::FindPlayer(entry.first), doors);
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
    state.nearGates = std::move(doors);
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

void DoorWatchTick(RunRec& rec, uint32 nowMs)
{
    DoorWatch::State& state = rec.doorWatch;
    if (rec.endedMs)
        return;
    // Bot-led runs only (no event in a player-led group), running only: a paused run's walks are not judged.
    if (IsPlayerLed(rec) || rec.run.state != DungeonRun::State::Running || !rec.run.plan)
    {
        state.last.clear();
        state.shutBoxes.clear();
        state.nearDoors.clear();
        state.nearDoorsMs = 0;
        state.nearGates.clear();
        return;
    }
    RefreshNearDoors(rec, nowMs);
    ClearOpenDoors(state);

    struct Candidate
    {
        GameObject* go;
        DoorWatch::NearDoor const& spot;
        DoorWatch::DoorKey key;
        DoorWatch::DoorBox box;
    };
    std::vector<Candidate> candidates;
    candidates.reserve(state.nearGates.size());
    std::map<DoorWatch::DoorKey, DoorWatch::DoorBox> shutBoxes;
    state.nearDoors.clear();
    for (DoorWatch::NearDoor const& spot : state.nearGates)
    {
        Map* map = sMapMgr->FindMap(spot.map, spot.instance);
        ObjectGuid guid;
        guid.SetRawValue(spot.guidHi, spot.guidLo);
        GameObject* go = map ? map->GetGameObject(guid) : nullptr;
        if (!ShutWithModel(go))
            continue;
        state.nearDoors.push_back(spot);
        DoorWatch::DoorBox const box = ReadDoorBox(*go->m_model);
        if (!box.known)
            continue;
        DoorWatch::DoorKey const key{spot.guidHi, spot.guidLo, spot.map, spot.instance};
        auto const previous = state.shutBoxes.find(key);
        if (previous != state.shutBoxes.end() && DoorWatch::SameBox(previous->second, box))
            candidates.push_back(Candidate{go, spot, key, box});
        shutBoxes.emplace(key, box);
    }
    state.shutBoxes = std::move(shutBoxes);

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
        DoorWatch::Spot const previous = DoorWatch::TakeSample(track, now, nowMs);
        if (!previous.valid)
            continue;
        PhaseShift const& phase = bot->GetPhaseShift();
        std::map<DoorWatch::DoorKey, DoorWatch::Transit> transits;
        for (Candidate const& candidate : candidates)
        {
            DoorWatch::NearDoor const& spot = candidate.spot;
            if (spot.map != now.map || spot.instance != now.instance || !candidate.go->InSamePhase(bot))
                continue;
            auto const prior = track.transits.find(candidate.key);
            DoorWatch::Transit transit = prior == track.transits.end() ? DoorWatch::Transit{} : prior->second;
            auto const hit = [&candidate, &phase](DoorWatch::Spot const& a, DoorWatch::Spot const& b, float height)
            {
                return DoorHitAt(candidate.go, phase, a, b, height, true) ||
                    DoorHitAt(candidate.go, phase, b, a, height, true);
            };
            auto const low = DoorWatch::CrossedShutDoor(candidate.box, previous, now,
                DoorWatch::kLowHeightYd, transit.low, hit);
            auto const high = DoorWatch::CrossedShutDoor(candidate.box, previous, now,
                DoorWatch::kHighHeightYd, transit.high, hit);
            if (transit.Active())
                transits.emplace(candidate.key, transit);
            if (!low && !high)
                continue;

            DungeonRun::NoteDoorCrossing(rec.run, spot.entry);
            if (!DoorWatch::ReportDue(state, spot.entry, spot.guidHi, spot.guidLo, now.map, now.instance, id, nowMs))
                continue;
            float const distance = low ? *low : *high;
            std::string text = DoorWatch::EventText(spot.entry, bot->GetName(), rec.run.step + 1, distance);
            if (guid == rec.leader && rec.run.doorLetGo.object == spot.entry)
                text += ": " + rec.run.doorLetGo.why;
            NoteTaskEvent(rec, nowMs, "door-walked-through", -1, text);
        }
        track.transits = std::move(transits);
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
