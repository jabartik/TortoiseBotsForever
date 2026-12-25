// The door watch of a bot-led dungeon run: a run reports every shut door a member walked through, named in
// the plan or not. The rules (moved enough, teleport, both heights, once per member and door) are pure and
// table-tested in runtime/RunDoorWatchPolicy.h; this file reads the world and reports.
//
// Threading: world thread only, from run::Update in WorldScript::OnBeforeMapsUpdate, when every map is idle
// (the same place the run tick and ReadFacts run: no map thread changes the bots' positions or the dynamic
// tree meanwhile). The dynamic tree of the map is asked through Map::isInLineOfSight with LINEOFSIGHT_CHECK_GOBJECT
// only: no static vmap, so a wall or a stair never counts, only the SHUT doors' own collision models.
#include "host/TbCoreGlue.h"
#include "host/run/TbRunDoorWatch.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/run/TbRun.h"
#include "runtime/RunDoorWatchPolicy.h"

#include "GameObject.h"
#include "Map.h"
#include "MapManager.h"
#include "ModelIgnoreFlags.h"
#include "ObjectAccessor.h"
#include "PhasingHandler.h"
#include "Player.h"
#include "SharedDefines.h"

#include <list>
#include <set>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace
{
// A tracked door is open (or gone): its members may be reported again at the next crossing.
void ClearOpenDoors(DoorWatch::State& state)
{
    for (auto it = state.doors.begin(); it != state.doors.end();)
    {
        Map* map = sMapMgr->FindMap(it->second.map, it->second.instance);
        ObjectGuid guid;
        guid.SetRawValue(it->second.guidHi, it->second.guidLo);
        GameObject* go = map ? map->GetGameObject(guid) : nullptr;
        if (!go || !go->isSpawned() || go->GetGoType() != GAMEOBJECT_TYPE_DOOR || go->GetGoState() != GO_STATE_READY)
            it = state.doors.erase(it);
        else
            ++it;
    }
}

// The nearest spawned shut DOOR game object within kDoorReachYd of the walked segment, with a collision model.
GameObject* NearestShutDoor(Player* bot, DoorWatch::Spot const& from, DoorWatch::Spot const& to, float movedYd, float& outYd)
{
    std::list<GameObject*> nearby;
    FindGameObjectOptions options;
    options.GameObjectType = GAMEOBJECT_TYPE_DOOR;
    options.IsSpawned = true;
    bot->GetGameObjectListWithOptionsInGrid(nearby, DoorWatch::kDoorReachYd + movedYd, options);
    GameObject* best = nullptr;
    float bestYd = DoorWatch::kDoorReachYd;
    for (GameObject* go : nearby)
    {
        if (!go || !go->isSpawned() || go->GetGoType() != GAMEOBJECT_TYPE_DOOR)
            continue;
        if (go->GetGoState() != GO_STATE_READY || !go->m_model)
            continue;
        float const yd = DoorWatch::PointSegmentDistance(go->GetPositionX(), go->GetPositionY(), go->GetPositionZ(),
            from.x, from.y, from.z, to.x, to.y, to.z);
        if (yd > DoorWatch::kDoorReachYd)
            continue;
        if (!best || yd < bestYd)
        {
            best = go;
            bestYd = yd;
        }
    }
    outYd = bestYd;
    return best;
}

bool BlockedAt(Map* map, DoorWatch::Spot const& from, DoorWatch::Spot const& to, float heightYd)
{
    return !map->isInLineOfSight(PhasingHandler::GetEmptyPhaseShift(),
        from.x, from.y, from.z + heightYd, to.x, to.y, to.z + heightYd,
        LINEOFSIGHT_CHECK_GOBJECT, VMAP::ModelIgnoreFlags::Nothing);
}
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
        return;
    }
    ClearOpenDoors(state);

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
        auto last = state.last.find(id);
        if (last == state.last.end())
        {
            state.last[id] = now;
            continue;
        }
        DoorWatch::Spot const from = last->second;
        last->second = now;
        if (DoorWatch::ClassifyMove(from, now) != DoorWatch::MoveKind::Judge)
            continue;
        // The dynamic tree only, at 0.5 and 1.5 yd above the feet: both blocked = crossed.
        bool const lowBlocked = BlockedAt(map, from, now, DoorWatch::kLowHeightYd);
        bool const highBlocked = BlockedAt(map, from, now, DoorWatch::kHighHeightYd);
        if (!DoorWatch::Crossed(lowBlocked, highBlocked))
            continue;
        float const movedYd = DoorWatch::Distance3d(from.x, from.y, from.z, now.x, now.y, now.z);
        float doorYd = 0.0f;
        GameObject* door = NearestShutDoor(bot, from, now, movedYd, doorYd);
        if (!door)
            continue;
        std::uint32_t const object = door->GetEntry();
        ObjectGuid const doorGuid = door->GetGUID();
        if (!DoorWatch::ReportDue(state, object, doorGuid.GetRawValue(1), doorGuid.GetRawValue(0), now.map, now.instance, id, nowMs))
            continue;
        std::string const text = DoorWatch::EventText(object, bot->GetName(), rec.run.step + 1, doorYd);
        NoteTaskEvent(rec, nowMs, "door-walked-through", -1, text);
        // The leg-door report of DoorLetGoTick for the same object and this watch count as ONE door.
        if (rec.run.doorsWalkedThrough.insert(object).second)
            ++rec.run.doorWalkedThrough;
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
