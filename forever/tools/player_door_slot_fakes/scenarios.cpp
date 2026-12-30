// The real door checks for follow spots and crowd sidesteps run against a fake corridor and cage row.
//
// The corridor runs along y = 0 to the corner (20, 0) and then up along x = 20. A shut side door stands in the inner
// wall past the corner (x = 18), so the straight line from a bot before the corner to a spot past it goes through that
// door, while the way round the corner is free.

#include "ai/playerbot/FollowTrailPolicy.h"   // ai::OwnerRunRole
#include "ai/playerbot/FormationStationPolicy.h"
#include "ai/playerbot/policy/combat/MoveOutCollisionPolicy.h"
#include "runtime/OwnStepDoorVetoPolicy.h"

#include <functional>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <list>
#include <optional>
#include <string>
#include <vector>

using uint32 = std::uint32_t;
using uint64 = std::uint64_t;

namespace DoorWatch = TortoiseBots::DoorWatch;
namespace DoorVeto = TortoiseBots::DoorVeto;

static uint32 gNow = 10000;
static std::vector<uint32> gSearches; // the time of each path search
static bool gRunningBotLed = false;

struct WorldTimer
{
    static uint32 getMSTime() { return gNow; }
};

namespace G3D
{
struct Vector3
{
    float x, y, z;
};
struct AABox
{
    Vector3 lo, hi;
    Vector3 const& low() const { return lo; }
    Vector3 const& high() const { return hi; }
    bool contains(Vector3 const& p) const
    {
        return p.x >= lo.x && p.x <= hi.x && p.y >= lo.y && p.y <= hi.y && p.z >= lo.z && p.z <= hi.z;
    }
};
}

static std::optional<G3D::Vector3> gSidestep;

struct ObjectGuid
{
    uint64 hi = 0, lo = 0;
    uint64 GetRawValue(int part) const { return part ? hi : lo; }
    void SetRawValue(uint64 high, uint64 low) { hi = high; lo = low; }
    bool IsEmpty() const { return !hi && !lo; }
    void Clear() { hi = lo = 0; }
    bool operator==(ObjectGuid const& o) const { return hi == o.hi && lo == o.lo; }
    bool operator!=(ObjectGuid const& o) const { return !(*this == o); }
    bool operator<(ObjectGuid const& o) const { return hi != o.hi ? hi < o.hi : lo < o.lo; }
};

struct PhaseShift {};

struct Model
{
    G3D::AABox box;
    bool IsCollisionEnabled() const { return true; }
    G3D::AABox const& getBounds() const { return box; }
};

enum GOState { GO_STATE_ACTIVE, GO_STATE_READY };
constexpr uint32 GAMEOBJECT_TYPE_DOOR = 0;
struct Map;

// A door leaf is a piece of wall from (ax, ay) to (bx, by).
struct GameObject
{
    ObjectGuid guid;
    Map* map = nullptr;
    uint64 spawn = 0;
    float ax, ay, bx, by;
    float z;
    GOState state = GO_STATE_READY;
    Model model;
    Model* m_model = &model;

    GameObject(uint64 id, float fromX, float fromY, float toX, float toY, float height = 0.0f)
        : ax(fromX), ay(fromY), bx(toX), by(toY), z(height)
    {
        guid.SetRawValue(1, id);
        model.box = {{std::min(ax, bx), std::min(ay, by), z - 1.0f}, {std::max(ax, bx), std::max(ay, by), z + 5.0f}};
    }
    GameObject(GameObject const&) = delete;

    bool isSpawned() const { return true; }
    uint32 GetGoType() const { return GAMEOBJECT_TYPE_DOOR; }
    GOState GetGoState() const { return state; }
    uint32 GetEntry() const { return uint32(guid.lo); }
    ObjectGuid GetGUID() const { return guid; }
    float GetPositionX() const { return (ax + bx) / 2.0f; }
    float GetPositionY() const { return (ay + by) / 2.0f; }
    float GetPositionZ() const { return z; }
    float GetExactDist(GameObject const* other) const
    {
        return std::hypot(GetPositionX() - other->GetPositionX(), GetPositionY() - other->GetPositionY(), z - other->z);
    }
    GameObject* FindNearestGameObject(uint32 entry, float range) const;
};

struct Map
{
    std::vector<GameObject*> objects;
    uint32 id = 36;
    bool raid = false;
    uint32 GetId() const { return id; }
    bool IsDungeon() const { return true; }
    bool IsRaid() const { return raid; }
    bool IsNonRaidDungeon() const { return !raid; }
    GameObject* GetGameObject(ObjectGuid guid) const
    {
        for (GameObject* object : objects)
            if (object->guid == guid)
                return object;
        return nullptr;
    }
    GameObject* GetGameObjectBySpawnId(uint64 spawn) const
    {
        for (auto* door : objects)
            if (door->spawn == spawn)
                return door;
        return nullptr;
    }
    bool FindClosedDoorOnSegment(PhaseShift const&, G3D::Vector3 const& from, G3D::Vector3 const& to,
        G3D::Vector3& hit) const;
};

GameObject* GameObject::FindNearestGameObject(uint32 entry, float range) const
{
    for (auto* door : map->objects)
        if (door->GetEntry() == entry && GetExactDist(door) <= range)
            return door;
    return nullptr;
}

struct FindGameObjectOptions
{
    uint32 GameObjectType = 0;
    bool IsSpawned = false;
};

struct Group
{
    ObjectGuid leader;
    bool isRaidGroup() const { return false; }
    ObjectGuid GetLeaderGUID() const { return leader; }
    unsigned GetMembersCount() const { return 5; }
};
static constexpr unsigned MAX_GROUP_SIZE = 5;

class PlayerbotAI;
struct Player;

struct Unit
{
    Map* map = nullptr;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    bool IsInWorld() const { return true; }
    Map* GetMap() const { return map; }
    Map* FindMap() const { return map; }
    uint32 GetMapId() const { return map->GetId(); }
    virtual Player* ToPlayer() { return nullptr; }
};

struct Player : Unit
{
    ObjectGuid guid;
    Group* group = nullptr;
    PhaseShift phase;
    bool moving = false;

    Player* ToPlayer() override { return this; }
    bool IsAlive() const { return true; }
    bool IsBeingTeleported() const { return false; }
    bool GetTransport() const { return false; }
    bool InBattleground() const { return false; }
    uint32 GetInstanceId() const { return 1; }
    ObjectGuid GetGUID() const { return guid; }
    Group* GetGroup() const { return group; }
    PhaseShift const& GetPhaseShift() const { return phase; }
    float GetPositionX() const { return x; }
    float GetPositionY() const { return y; }
    float GetPositionZ() const { return z; }
    float GetExactDist(float px, float py, float pz) const
    {
        return std::hypot(std::hypot(x - px, y - py), GetPositionZ() - pz);
    }
    float GetExactDist(Player const* other) const
    {
        return GetExactDist(other->GetPositionX(), other->GetPositionY(), other->GetPositionZ());
    }
    void GetGameObjectListWithOptionsInGrid(std::list<GameObject*>& out, float, FindGameObjectOptions const&) const
    {
        out.assign(map->objects.begin(), map->objects.end());
    }
};

static Player* gLeader = nullptr;

struct
{
    bool isMoving(Player const* player) const { return player->moving; }
} sServerFacade;

namespace ObjectAccessor
{
Player* FindPlayer(ObjectGuid) { return gLeader; }
}

enum class PlayerbotSecurityLevel { PLAYERBOT_SECURITY_ALLOW_ALL };

namespace TortoiseBots
{
namespace aoe
{
bool PlayerLedDungeon(Player* bot) { return gLeader && !gRunningBotLed && bot->GetMap()->IsNonRaidDungeon(); }
}
namespace run
{
ai::OwnerRunRole RunRoleOf(Player*) { return gRunningBotLed ? ai::OwnerRunRole::BotLed : ai::OwnerRunRole::None; }
bool BotInRunningRun(Player*) { return gRunningBotLed; }
std::vector<DoorWatch::NearDoor> const* BotRunNearGates(Player*, bool) { return nullptr; }
ObjectGuid BotRunOpenGateTarget(Player*) { return {}; }
DoorWatch::DoorBox ReadBossDoorBox(GameObject const&) { return {}; }
bool PlainClickGate(GameObject*) { return false; }
void NotePlayerGateShut(ObjectGuid, DoorWatch::NearDoor const&) {}
void NoteClickGateVeto(Player*, DoorWatch::NearDoor const&) {}
namespace tuning
{
bool OwnStepsShutDoorsOn() { return true; }
}
}
}

namespace ai
{
struct WorldPosition
{
    uint32 mapId = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;

    WorldPosition() = default;
    WorldPosition(uint32 map, float px, float py, float pz) : mapId(map), x(px), y(py), z(pz) {}
    WorldPosition(Unit const* unit) : mapId(unit->GetMapId()), x(unit->x), y(unit->y), z(unit->z) {}

    uint32 GetMapId() const { return mapId; }
    float getX() const { return x; }
    float getY() const { return y; }
    float getZ() const { return z; }
    float distance(WorldPosition const& to) const { return std::hypot(std::hypot(x - to.x, y - to.y), z - to.z); }

    bool GetReachableRandomPointOnGround(Player*, float)
    {
        if (!gSidestep)
            return false;
        *this = WorldPosition(mapId, gSidestep->x, gSidestep->y, gSidestep->z);
        gSidestep.reset();
        return true;
    }

    std::vector<WorldPosition> GetPathTo(WorldPosition const& to, Player*) const
    {
        gSearches.push_back(gNow);
        return {*this, to};
    }
};

class LastMovement
{
public:
#include "doors.inc"
    FormationPlayerStand formationStand;
};

Player* PlayerDungeonRealPlayer(PlayerbotAI* ai, Player* bot, bool leaderOnly = false);
bool PlayerDungeonHasShutDoor(PlayerbotAI* ai, Player* bot, uint32* revision = nullptr, Unit* followed = nullptr);
FormationSlotRead PlayerDungeonFollowSpot(PlayerbotAI* ai, Player* bot, WorldPosition& goal, bool station);
bool PlayerDungeonFollowRouteBlocked(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& points,
    WorldPosition const& goal);
bool PlayerDungeonShutDoorOnWay(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const& route,
    Unit* followed = nullptr);
bool FollowFindClosedDoorOnSegment(Player* bot, G3D::Vector3 const& from, G3D::Vector3 const& to, G3D::Vector3& hit);
}

using namespace ai;

class PlayerbotAI
{
public:
    Player* real = nullptr;
    LastMovement memory;
    std::vector<std::string> said;

    Player* GetLiveMaster() { return real; }
    PlayerbotAI* GetAiObjectContext() { return this; }
    template <class T>
    PlayerbotAI* GetValue(char const*) { return this; }
    LastMovement& Get() { return memory; }
    bool IsRealPlayer() const { return false; }
    bool IsRealPlayer(Unit* unit) const { return unit->ToPlayer() && unit->ToPlayer() == real; }
    uint64 GetTransitionGeneration() const { return 1; }
    float GetRange(char const*) const { return 4.0f; }
    void TellPlayerNoFacing(Player*, std::string const& line, PlayerbotSecurityLevel, bool, bool) { said.push_back(line); }
};

static LastMovement* FollowDoorMemoryOf(PlayerbotAI* ai) { return &ai->memory; }

// Two straight pieces cross each other.
static bool Cuts(float px, float py, float qx, float qy, float ax, float ay, float bx, float by)
{
    auto const side = [](float ox, float oy, float ux, float uy, float vx, float vy) {
        return (ux - ox) * (vy - oy) - (uy - oy) * (vx - ox);
    };
    return side(px, py, qx, qy, ax, ay) * side(px, py, qx, qy, bx, by) < 0.0f &&
        side(ax, ay, bx, by, px, py) * side(ax, ay, bx, by, qx, qy) < 0.0f;
}

static bool OwnStepDoorCrossed(GameObject* door, PhaseShift const&, WorldPosition const& from, WorldPosition const& to)
{
    return Cuts(from.x, from.y, to.x, to.y, door->ax, door->ay, door->bx, door->by);
}

static bool OwnStepDoorHitAt(GameObject* door, PhaseShift const& phase, WorldPosition const& from,
    WorldPosition const& to, float)
{
    return OwnStepDoorCrossed(door, phase, from, to);
}

bool Map::FindClosedDoorOnSegment(PhaseShift const& phase, G3D::Vector3 const& from, G3D::Vector3 const& to,
    G3D::Vector3& hit) const
{
    for (auto* door : objects)
        if (door->GetGoState() == GO_STATE_READY && OwnStepDoorHitAt(door, phase,
            {id, from.x, from.y, from.z}, {id, to.x, to.y, to.z}, 0.0f))
        {
            float const t = (door->ax - from.x) / (to.x - from.x);
            hit = {door->ax, from.y + (to.y - from.y) * t, from.z + (to.z - from.z) * t};
            return true;
        }
    return false;
}

// The way through the corridor: by the corner when the two ends are on different legs.
static std::vector<G3D::Vector3> Way(float fromX, float fromY, float toX, float toY)
{
    std::vector<G3D::Vector3> way{{fromX, fromY, 0.0f}};
    if ((fromY < 0.5f && toY >= 0.5f) || (fromY >= 0.5f && toY < 0.5f))
        way.push_back({20.0f, 0.0f, 0.0f});
    way.push_back({toX, toY, 0.0f});
    return way;
}

namespace FollowDoorWait
{
struct Point
{
    float x, y, z;
};
}

struct FollowDoorWorld
{
    Player* bot;
    LastMovement const& memory;
    Unit* target;
    FollowDoorWait::Point const* dest;

    std::vector<FollowDoorWait::Point> RoundPathTo(FollowDoorWait::Point const& end) const
    {
        gSearches.push_back(gNow);
        std::vector<FollowDoorWait::Point> way;
        for (G3D::Vector3 const& p : Way(bot->x, bot->y, end.x, end.y))
            way.push_back({p.x, p.y, end.z});
        return way;
    }
};

static bool FinalizeFollowSpot(Player*, Map*, float, float, float, float&, float&, float&) { return true; }
static bool ExitRefusesSpot(Player*, Map*, float, float, float) { return false; }

GameObject* FollowDoorObject(Player* bot, DoorWatch::NearDoor const& spot);
bool FollowDoorShut(GameObject* go);

#include "helpers.inc"
#include "spots.inc"

namespace ai
{
Player* PlayerDungeonGroundLeader(PlayerbotAI*, Player*, Unit* = nullptr) { return nullptr; }
bool FormationSpotRiseAllowed(PlayerbotAI*, Player*, Player*, float, float, float) { return true; }
Player* DungeonFollowGuardLeader(PlayerbotAI*, Player*, Unit* = nullptr)
{
    return gRunningBotLed ? nullptr : gLeader;
}
bool DungeonFollowPointRefused(Player* leader, WorldPosition const& point, bool standing,
    std::vector<StandPullIdlePack> const&)
{
    return standing && leader->GetExactDist(point.x, point.y, point.z) > 5.0f;
}
FormationSlotRead PlayerDungeonFormationSpot(PlayerbotAI*, Player*, Unit*, WorldPosition&, bool = false)
{
    return FormationSlotRead::Clear;
}
void CollisionIdlePacksRead(PlayerbotAI*, Player*, std::vector<StandPullIdlePack>&) {}
bool WalkWakesIdlePack(Player*, WorldPosition const&, WorldPosition const&, std::vector<StandPullIdlePack> const&)
{
    return false;
}
bool SpotInExitTrigger(Player*, Map*, float, float, float) { return false; }
bool OwnStepShutDoorPathVetoed(PlayerbotAI*, Player*, float, float, float, char const*) { return false; }
}

struct Event {};

namespace Movement
{
struct RoutePoint { float x, y, z; };
using PointsArray = std::vector<RoutePoint>;
}
struct MoveOutOfCollisionAction
{
    PlayerbotAI* ai;
    Player* bot;
    std::function<bool(Movement::PointsArray const&)> launchGuard;
    bool wakeRetrySet = false;
    uint32 wakeRetryMs = 0;

    bool Execute(Event& event);
    bool EndPointInCreatureAuraKeepout(float, float, float) { return false; }
    bool MoveTo(uint32, float, float, float) { return true; }
};

static uint32 urand(uint32 first, uint32) { return first; }
// These scenes stand on dry land: the sight check of a swimming bot is never asked.
namespace ai { static bool InSwimmableWater(Unit*, bool = false) { return false; } }
static bool SwimStepSightClear(Player*, WorldPosition const&, WorldPosition const&) { std::abort(); }
static bool SameLevelFloorHeight(Map*, float, float, float, float&) { return false; }

#define AI_VALUE(type, name) ai->GetAiObjectContext()->GetValue<type>(name)->Get()
#include "sidestep.inc"
#undef AI_VALUE

static int checks = 0;
#define CHECK(x) do { \
    ++checks; \
    if (!(x)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s (at %u ms)\n", __FILE__, __LINE__, #x, unsigned(gNow - 10000)); \
        std::exit(1); \
    } \
} while (0)

// A player who leads and one bot behind him, walking the station spot 2 yd behind the player.
struct Party
{
    Map map;
    Group group;
    Player leader, bot;
    PlayerbotAI brain;
    GameObject side{1, 18.0f, 2.0f, 18.0f, 12.0f};
    GameObject across{2, 18.0f, 10.0f, 22.0f, 10.0f};
    FormationSlotRead before = FormationSlotRead::Clear;
    FormationSlotRead read = FormationSlotRead::Clear;
    WorldPosition goal;
    int ends = 0;

    explicit Party(bool withAcross)
    {
        map.objects.push_back(&side);
        if (withAcross)
        {
            across.state = GO_STATE_ACTIVE; // open until the case shuts it
            map.objects.push_back(&across);
        }
        leader.guid.SetRawValue(0, 100);
        bot.guid.SetRawValue(0, 101);
        group.leader = leader.guid;
        leader.map = bot.map = &map;
        leader.group = bot.group = &group;
        leader.x = 20.0f;
        brain.real = &leader;
        gLeader = &leader;
        gSearches.clear();
        gNow = 10000;
    }

    // One engine tick of 100 ms: the player walks on, the bot comes along toward the corner.
    void Tick(int i)
    {
        gNow = 10000 + 100 * i;
        leader.y = 8.0f + 0.2f * i;
        bot.x = 6.0f + 0.2f * i;
        goal = WorldPosition(map.GetId(), 20.0f, leader.y - 2.0f, 0.0f);
        CHECK(ai::PlayerDungeonHasShutDoor(&brain, &bot));
        before = read;
        read = ai::PlayerDungeonFollowSpot(&brain, &bot, goal, true);
        if (FormationStationDropsSlot(before, read))
            ++ends;
    }

    bool LaunchRefused()
    {
        return ai::PlayerDungeonFollowRouteBlocked(&brain, &bot, Way(bot.x, bot.y, goal.x, goal.y), goal);
    }
};

static void TestSideDoorOnTheInnerCorner()
{
    Party party(false);
    int throughDoor = 0;
    for (int i = 0; i < 60; ++i)
    {
        party.Tick(i);
        if (Cuts(party.bot.x, party.bot.y, party.goal.x, party.goal.y, 18.0f, 2.0f, 18.0f, 12.0f))
            ++throughDoor;
        CHECK(party.read == FormationSlotRead::Clear);
        CHECK(party.ends == 0);
        CHECK(!party.LaunchRefused());
    }
    CHECK(throughDoor >= 55); // the straight line from the bot went through the door nearly all the way
    CHECK(gSearches.size() >= 2);
    for (std::size_t k = 2; k < gSearches.size(); ++k)
        CHECK(gSearches[k] - gSearches[k - 2] >= 1000); // at most 2 path searches a second
    CHECK(party.brain.said.empty());
}

static void TestDoorAcrossTheWay()
{
    Party party(true);
    for (int i = 0; i < 60; ++i)
    {
        // The player and his spot are past it: the door shuts between them and the bot.
        if (i == 21)
            party.across.state = GO_STATE_READY;
        party.Tick(i);
        if (i < 21)
            CHECK(party.read == FormationSlotRead::Clear);
        else
            CHECK(party.LaunchRefused()); // also while the kept read still holds
        if (i >= 30)
            CHECK(party.read != FormationSlotRead::Clear);
    }
    CHECK(party.ends == 1);
    CHECK(party.brain.said.size() == 1 && party.brain.said[0] == "I am waiting for the door to open.");
}

static void TestCreatureTargetKeepsThePartyDoorRule()
{
    Party party(true);
    party.across.state = GO_STATE_READY;
    party.bot.x = 20.0f;
    Unit creature;
    creature.map = &party.map;
    creature.x = 20.0f;
    creature.y = 14.0f;

    CHECK(ai::PlayerDungeonHasShutDoor(&party.brain, &party.bot, nullptr, &creature));
    CHECK(ai::PlayerDungeonShutDoorOnWay(&party.brain, &party.bot,
        {WorldPosition(&party.bot), WorldPosition(&creature)}, &creature));
    creature.y = 8.0f;
    CHECK(!ai::PlayerDungeonShutDoorOnWay(&party.brain, &party.bot,
        {WorldPosition(&party.bot), WorldPosition(&creature)}, &creature));
}

static void TestBlackrockDepthsReturnLeg()
{
    Party party(false);
    party.map.id = 230;
    GameObject visible{157923, 723.1f, -109.9f, 723.1f, -101.9f, -71.5f};
    GameObject collision{161462, 723.1f, -109.9f, 723.1f, -101.9f, -71.5f};
    GameObject other{12345, 726.1f, -108.9f, 726.1f, -102.9f, -71.5f};
    party.map.objects = {&collision, &visible, &other};
    collision.map = &party.map;
    collision.spawn = 30015640;
    visible.state = other.state = GO_STATE_ACTIVE;
    party.bot.x = 711.0f;
    party.bot.y = -96.0f;
    party.bot.z = party.leader.z = -71.0f;
    party.leader.x = 734.0f;
    party.leader.y = -113.0f;
    WorldPosition const start(&party.bot), end(&party.leader);
    auto const canWalk = [&] {
        return !ai::PlayerDungeonShutDoorOnWay(&party.brain, &party.bot, {start, end}) &&
            !ai::PlayerDungeonFollowRouteBlocked(&party.brain, &party.bot,
                {{start.x, start.y, start.z}, {end.x, end.y, end.z}}, end);
    };
    auto const coreBlocks = [&] {
        G3D::Vector3 hit{};
        return ai::FollowFindClosedDoorOnSegment(&party.bot, {start.x, start.y, start.z + 1.0f},
            {end.x, end.y, end.z + 1.0f}, hit);
    };
    CHECK(canWalk());
    CHECK(!coreBlocks());

    visible.state = GO_STATE_READY;
    uint32 revision = 0;
    CHECK(ai::PlayerDungeonHasShutDoor(&party.brain, &party.bot, &revision, &party.leader));
    CHECK(party.brain.memory.playerDungeonDoors.shut.size() == 2);
    CHECK(!canWalk());
    CHECK(coreBlocks());
    auto goal = end;
    CHECK(ai::PlayerDungeonFollowSpot(&party.brain, &party.bot, goal, false) == FormationSlotRead::NoSpot);
    CHECK(party.brain.said.size() == 1 && party.brain.said.back() == "I am waiting for the door to open.");

    visible.state = GO_STATE_ACTIVE;
    other.state = GO_STATE_READY;
    CHECK(!canWalk());
    CHECK(coreBlocks());
    other.state = GO_STATE_ACTIVE;
    CHECK(canWalk());

    gRunningBotLed = true;
    auto const* shut = FirstShutDoorOnRoute(&party.bot, &party.brain.memory.playerDungeonDoors.nearby, {start, end});
    CHECK(shut && shut->entry == 161462);
    CHECK(coreBlocks());
    gRunningBotLed = false;

    party.map.raid = true;
    CHECK(coreBlocks());
    party.map.raid = false;

    party.map.id = 229;
    WorldPosition const otherStart(&party.bot), otherEnd(&party.leader);
    CHECK(ai::PlayerDungeonShutDoorOnWay(&party.brain, &party.bot, {otherStart, otherEnd}));
}

static void TestCageRowSidestep()
{
    Party party(false);
    party.map.id = 209;
    GameObject cages[] = {
        {141071, 1880.33f, 1297.46f, 1882.33f, 1297.46f},
        {141074, 1882.33f, 1298.99f, 1884.33f, 1298.99f},
        {141073, 1885.88f, 1298.94f, 1887.88f, 1298.94f},
        {141072, 1888.76f, 1297.68f, 1890.76f, 1297.68f},
        {141070, 1889.96f, 1294.47f, 1891.96f, 1294.47f},
    };
    cages[2].state = GO_STATE_ACTIVE;
    party.map.objects.clear();
    for (GameObject& cage : cages)
        party.map.objects.push_back(&cage);
    party.bot.x = 1882.2f;
    party.bot.y = 1296.5f;
    party.leader.x = 1886.88f;
    party.leader.y = 1296.5f;

    auto const sidestep = [&](float x, float y) {
        gSidestep = G3D::Vector3{x, y, 0.0f};
        Event event;
        MoveOutOfCollisionAction action{&party.brain, &party.bot};
        return action.Execute(event);
    };
    CHECK(!sidestep(1882.6f, 1300.5f));
    CHECK(sidestep(1882.2f, 1294.0f));
    CHECK(gSearches.size() == 2);

    gRunningBotLed = true;
    gNow += 1000;
    CHECK(sidestep(1882.6f, 1300.5f));
    CHECK(gSearches.size() == 2);
    CHECK(party.brain.memory.playerDungeonDoors.scannedMs == gNow - 1000);
    gRunningBotLed = false;
}

static void TestOneSidestepBesideStandingPlayer()
{
    Party party(false);
    party.bot.x = 19.0f;
    auto& stand = party.brain.memory.formationStand;
    FormationPlayerStandTick(stand, party.leader.x, party.leader.y, false, gNow);
    gNow += kFormationPlayerStillMs;
    CHECK(FormationPlayerStandTick(stand, party.leader.x, party.leader.y, false, gNow));
    Event event;
    MoveOutOfCollisionAction action{&party.brain, &party.bot};

    gSidestep = G3D::Vector3{19.0f, 1.0f, 0.0f};
    party.bot.moving = true;
    CHECK(!action.Execute(event) && gSidestep && !stand.steppedAside);
    party.bot.moving = false;
    CHECK(action.Execute(event));
    CHECK(stand.placed && stand.steppedAside);
    party.bot.y = 1.0f;

    gNow += kMoveOutCollisionRetryMs;
    gSidestep = G3D::Vector3{19.0f, -1.0f, 0.0f};
    CHECK(!action.Execute(event) && gSidestep);
}

int main()
{
    TestSideDoorOnTheInnerCorner();
    TestDoorAcrossTheWay();
    TestCreatureTargetKeepsThePartyDoorRule();
    TestBlackrockDepthsReturnLeg();
    TestCageRowSidestep();
    TestOneSidestepBesideStandingPlayer();
    std::printf("RESULT: PASS (%d checks)\n", checks);
    return 0;
}
