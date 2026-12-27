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
#include "host/run/TbRunTuning.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "playerbot/strategy/values/PositionValue.h"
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
#include "PlayerbotAIStorage.h"
#include "SharedDefines.h"
#include "WorldModel.h"

#include <algorithm>
#include <cmath>
#include <list>
#include <map>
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
        (IsPlayerLed(rec) || rec.hasRealPlayer || rec.bindingPlayerInParty);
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
