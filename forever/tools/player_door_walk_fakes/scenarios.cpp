// The small world the door rules of a player's dungeon group are played in (forever/tools/test_player_door_walk_play.py
// cuts the module code into the .inc files). The fakes: one door as the line x = doorX, sight as a switch, a path that is
// a straight line and is counted.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <list>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "ai/playerbot/policy/combat/RangedApproachPolicy.h"
#include "runtime/OwnStepDoorVetoPolicy.h"

using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
namespace DoorWatch = TortoiseBots::DoorWatch;
namespace DoorVeto = TortoiseBots::DoorVeto;

static uint32 g_now = 100000;
struct WorldTimer { static uint32 getMSTime() { return g_now; } };

struct ObjectGuid
{
    uint64 id = 0;
    uint64 GetRawValue(int i) const { return i ? 0 : id; }
    bool IsEmpty() const { return !id; }
    void Clear() { id = 0; }
    bool operator==(ObjectGuid const& o) const { return id == o.id; }
    bool operator!=(ObjectGuid const& o) const { return id != o.id; }
    bool operator<(ObjectGuid const& o) const { return id < o.id; }
};

enum { LINEOFSIGHT_ALL_CHECKS = 1, GAMEOBJECT_TYPE_DOOR = 0 };
enum { POINT_MOTION_TYPE = 1, CHASE_MOTION_TYPE = 2, FOLLOW_MOTION_TYPE = 3 };
namespace G3D { struct Vector3 { float x = 0.0f, y = 0.0f, z = 0.0f; }; }

#define ATTACK_DISTANCE 5.0f
struct { float contactDistance = 0.5f; } sPlayerbotAIConfig;

struct World
{
    bool door = true;
    bool shut = true;
    float doorX = 25.0f;
    bool sight = false;
    bool botLed = false;
    bool paused = false;
    bool raid = false;
    int searches = 0;
    int scans = 0;
    int sights = 0;
    int stops = 0;
    int runDoorChecks = 0;
    std::vector<G3D::Vector3> running; // what is left of the walk under way
} g_world;

struct GameObject
{
    ObjectGuid guid;
    bool m_model = true;
    ObjectGuid GetGUID() const { return guid; }
    uint32 GetEntry() const { return 7; }
    float GetPositionX() const { return g_world.doorX; }
    float GetPositionY() const { return 0.0f; }
    float GetPositionZ() const { return 0.0f; }
} g_door{ ObjectGuid{ 99 }, true };

struct Map
{
    bool IsNonRaidDungeon() const { return !g_world.raid; }
    bool IsDungeon() const { return true; }
    bool IsRaid() const { return g_world.raid; }
    GameObject* GetGameObject(ObjectGuid guid) const { return g_world.door && guid == g_door.guid ? &g_door : nullptr; }
} g_map, g_otherMap;

struct Player;
struct Unit
{
    ObjectGuid guid;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    Map* map = &g_map;
    Map* GetMap() const { return map; }
    virtual Player* ToPlayer() { return nullptr; }
    ObjectGuid GetGUID() const { return guid; }
    float GetPositionX() const { return x; }
    float GetPositionY() const { return y; }
    float GetPositionZ() const { return z; }
    uint32 GetMapId() const { return 1; }
    bool IsInWorld() const { return true; }
    // Sight from a point: always on the same side of the door, and through it only when the door can be seen through.
    bool IsWithinLOS(float px, float, float, int) const
    {
        ++g_world.sights;
        return g_world.sight || !g_world.door || !g_world.shut || (px - g_world.doorX) * (x - g_world.doorX) > 0.0f;
    }
};

struct Group
{
    ObjectGuid leader;
    bool isRaidGroup() const { return g_world.raid; }
    ObjectGuid GetLeaderGUID() const { return leader; }
};

struct Spline
{
    uint32 id = 0;
    bool done = true;
    uint32 GetId() const { return id; }
    bool Finalized() const { return done; }
    G3D::Vector3 FinalDestination() const { return g_world.running.back(); }
};

struct MotionMaster
{
    int type = 0;
    int GetCurrentMovementGeneratorType() const { return type; }
};

struct FindGameObjectOptions { int GameObjectType = 0; bool IsSpawned = false; };

struct Player : Unit
{
    Group* group = nullptr;
    bool realPlayer = false;
    bool alive = true;
    Spline spline;
    Spline* movespline = &spline;
    MotionMaster motion;
    MotionMaster* GetMotionMaster() { return &motion; }
    Group* GetGroup() const { return group; }
    Player* ToPlayer() override { return this; }
    bool IsAlive() const { return alive; }
    bool IsBeingTeleported() const { return false; }
    bool InBattleground() const { return false; }
    void* GetTransport() const { return nullptr; }
    uint32 GetInstanceId() const { return 1; }
    float GetCollisionHeight() const { return 2.0f; }
    float GetDistance(Unit const* o) const { return std::hypot(x - o->x, y - o->y); }
    bool IsWithinMeleeRange(Unit const* o) const { return GetDistance(o) <= 5.0f; }
    bool IsWithinLOSInMap(Unit const*, int) const { return g_world.sight; }
    void GetGameObjectListWithOptionsInGrid(std::list<GameObject*>& found, float, FindGameObjectOptions const&) const
    {
        ++g_world.scans;
        if (g_world.door)
            found.push_back(&g_door);
    }
};

namespace ObjectAccessor
{
    static Player* g_leader = nullptr;
    static Player* FindPlayer(ObjectGuid guid) { return g_leader && g_leader->guid == guid ? g_leader : nullptr; }
}

struct WorldPosition
{
    uint32 map = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    WorldPosition() = default;
    WorldPosition(uint32 m, float px, float py, float pz) : map(m), x(px), y(py), z(pz) {}
    WorldPosition(Unit const* unit) : map(1), x(unit->x), y(unit->y), z(unit->z) {}
    float distance(WorldPosition const& o) const { return std::hypot(std::hypot(x - o.x, y - o.y), z - o.z); }
    std::vector<WorldPosition> GetPathTo(WorldPosition end, Unit const*) const
    {
        ++g_world.searches;
        return { *this, end };
    }
};

enum class FormationSlotRead : std::uint8_t { Clear };

namespace ai
{
    enum class BotState { BOT_STATE_NON_COMBAT };
    enum class OwnerRunRole : std::uint8_t { None, BotLed };
    enum class StandLeashSource : std::uint8_t { SupportWalk, HostileReach, PointMove };
}
namespace TortoiseBots { namespace run
{
    static ai::OwnerRunRole RunRoleOf(Player*) { return g_world.botLed ? ai::OwnerRunRole::BotLed : ai::OwnerRunRole::None; }
    static bool BotInRunningRun(Player*) { return g_world.botLed && !g_world.paused; }
    static ObjectGuid BotRunOpenGateTarget(Player*) { return {}; }
    static std::vector<DoorWatch::NearDoor> const* BotRunNearGates(Player*, bool allowPaused)
    {
        static std::vector<DoorWatch::NearDoor> const gates(1);
        return g_world.paused && allowPaused ? &gates : nullptr;
    }
    namespace tuning { static bool OwnStepsShutDoorsOn() { return true; } }
    static bool PlainClickGate(GameObject*) { return false; }
    static void NotePlayerGateShut(ObjectGuid, DoorWatch::NearDoor const&) {}
    static void NoteClickGateVeto(Player*, DoorWatch::NearDoor const&) {}
    static DoorWatch::DoorBox ReadBossDoorBox(GameObject const& door)
    {
        DoorWatch::DoorBox box;
        box.known = true;
        box.x = door.GetPositionX();
        box.low[0] = -0.1f;
        box.high[0] = 0.1f;
        box.low[1] = -2.0f;
        box.high[1] = 2.0f;
        box.high[2] = 3.0f;
        return box;
    }
} }
namespace TortoiseBots { namespace BotCommands
{
    static std::vector<DoorWatch::NearDoor> const* RunNearGates(Player* bot) { return run::BotRunNearGates(bot, false); }
} }

struct LastMovement
{
    uint32 splineId = 0;
    std::string runDoorAction = "move";
    uint32 clickGateSplineId = 0;
    ObjectGuid clickGateGuid;
    bool clickGateCrossing = false;
#include "memory.inc"
};

struct PlayerbotAI
{
    struct FollowTargetValue
    {
        Unit* target = nullptr;
        Unit* Get() const { return target; }
    } followTarget;
    struct
    {
        std::optional<uint32> spline;
    } ownerShore;
    LastMovement movement;
    bool ranged = false;
    Player* master = nullptr;
    Player* GetLiveMaster() { return master; }
    bool IsRealPlayer() const { return false; }
    bool IsRealPlayer(Unit* unit) const
    {
        Player* const player = unit->ToPlayer();
        return player && player->realPlayer;
    }
    uint64 GetTransitionGeneration() const { return 1; }
    bool IsRanged(Player*) const { return ranged; }
    float GetRange(std::string const&) const { return 30.0f; }
    bool RunHoldActive() const { return false; }
    bool HasStrategy(char const*, ai::BotState) const { return false; }
    PlayerbotAI* GetAiObjectContext() { return this; }
    auto& GetOwnerShoreTrail() { return ownerShore; }
    template<class T> auto* GetValue(char const*)
    {
        if constexpr (std::is_same_v<T, Unit*>)
            return &followTarget;
        else
            return this;
    }
    LastMovement& Get() { return movement; }
};

struct PlayerbotAIStorage
{
    PlayerbotAI* active = nullptr;
    PlayerbotAI* GetAI(Player*) const { return active; }
    static PlayerbotAIStorage& Instance() { static PlayerbotAIStorage storage; return storage; }
};

static bool OwnStepDoorGate(bool enabled, bool) { return enabled; }
static LastMovement* FollowDoorMemoryOf(PlayerbotAI* ai) { return &ai->movement; }
static bool FollowDoorShut(GameObject* go) { return go && g_world.shut; }
static GameObject* FollowDoorObject(Player*, DoorWatch::NearDoor const&) { return g_world.door ? &g_door : nullptr; }
namespace ai { bool IgnoreBrdFakeDoor(Player*, GameObject*) { return false; } }

static DoorWatch::NearDoor const* FirstShutDoorOnRoute(Player*, std::vector<DoorWatch::NearDoor> const* gates,
    std::vector<WorldPosition> const& route, WorldPosition const* = nullptr, ObjectGuid except = ObjectGuid(),
    bool = false)
{
    if (gates && g_world.door && g_world.shut && g_door.guid != except)
        for (DoorWatch::NearDoor const& spot : *gates)
            for (std::size_t i = 1; i < route.size(); ++i)
                if ((route[i - 1].x - g_world.doorX) * (route[i].x - g_world.doorX) < 0.0f)
                    return &spot;
    return nullptr;
}

static DoorWatch::NearDoor const* FirstShutDoorOnRoute(Player*, std::vector<WorldPosition> const&)
{
    ++g_world.runDoorChecks;
    return nullptr;
}

static bool LeadDoorWalkPrefix(Player*, DoorWatch::NearDoor const&, std::vector<WorldPosition> const&,
    std::vector<G3D::Vector3>&) { return false; }
static void NoteRunRouteDoorVeto(PlayerbotAI*, Player*, DoorWatch::NearDoor const&, char const*, bool) {}

struct FollowDoorWorld
{
    Player* bot;
    LastMovement& movement;
    void* target;
    void* dest;
    std::vector<G3D::Vector3> Running(bool) const { return g_world.running; }
};

static struct
{
    Unit* GetChaseTarget(Player*) const { return nullptr; }
    bool IsFriendlyTo(Player*, Unit*) const { return false; }
} sServerFacade;

static void FollowDoorStop(PlayerbotAI*, Player* bot)
{
    ++g_world.stops;
    bot->spline.done = true;
}

namespace ai
{
    bool RunWalkDoorGate(PlayerbotAI*, Player*);
    bool RunWalkDoorGate(PlayerbotAI*, Player*, char const*);
    bool RunWalkDoorVetoed(PlayerbotAI*, Player*, std::vector<G3D::Vector3> const&, char const*,
        bool recover = true, std::vector<G3D::Vector3>* approach = nullptr);
    void RunWalkDoorNet(Player*);
    static void FightTetherWalkHeld(Player*) {}
    bool PlayerDungeonFollowRouteBlocked(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& points,
        WorldPosition const& goal);
    Player* PlayerDungeonRealPlayer(PlayerbotAI* ai, Player* bot, bool leaderOnly = false);
    bool PlayerDungeonHasShutDoor(PlayerbotAI* ai, Player* bot, std::uint32_t* revision = nullptr,
        Unit* followed = nullptr);
    bool PlayerDungeonShutDoorOnWay(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const& route,
        Unit* followed = nullptr);
    bool PlayerDungeonLeapShut(PlayerbotAI* ai, Player* bot, Unit* target);
    bool PlayerDungeonEnemyBehindDoor(PlayerbotAI* ai, Player* bot, Unit* enemy, bool notedOnly = false,
        float reach = 0.0f);
}

#include "code.inc"
#include "walk.inc" // CheckedWalk: which walks MoveTo2 checks

static int g_fail = 0;
#define CHECK(cond) do { if (!(cond)) { ++g_fail; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

struct Stage
{
    Player bot, leader;
    Group group;
    PlayerbotAI ai;
    Unit behind, beside; // an enemy behind the door, and one on the bot's side
    Stage()
    {
        g_world = World();
        g_now += 100000;
        bot.guid.id = 1;
        leader.guid.id = 2;
        leader.realPlayer = true;
        group.leader = leader.guid;
        bot.group = leader.group = &group;
        ai.master = &leader;
        PlayerbotAIStorage::Instance().active = &ai;
        ObjectAccessor::g_leader = &leader;
        behind.guid.id = 3;
        behind.x = 50.0f;
        beside.guid.id = 4;
        beside.x = 15.0f;
    }
    bool Refused(Unit& enemy, float reach = 0.0f)
    {
        return ai::PlayerDungeonEnemyBehindDoor(&ai, &bot, &enemy, false, reach);
    }
    // What the target list asks (PossibleAttackTargetsValue::IsValid).
    bool SetAside(Unit& enemy) { return ai::PlayerDungeonEnemyBehindDoor(&ai, &bot, &enemy, true); }
    // A walk along the x axis to `endX`, launched as MoveTo2 does: a checked walk is refused at a shut door and its spline
    // is kept for the door net.
    bool Walk(float endX, char const* site = "move_reach",
        ai::StandLeashSource source = ai::StandLeashSource::HostileReach, std::string const& action = "reach pull")
    {
        std::vector<G3D::Vector3> const points{ { bot.x, 0.0f, 0.0f }, { endX, 0.0f, 0.0f } };
        bool const checked = CheckedWalk(action, site, source);
        if (checked && ai::PlayerDungeonFollowRouteBlocked(&ai, &bot, points, WorldPosition(1, endX, 0.0f, 0.0f)))
            return false;
        if (ai::RunWalkDoorVetoed(&ai, &bot, points, action.c_str()))
            return false;
        ++bot.spline.id;
        ai.movement.splineId = bot.spline.id;
        bot.spline.done = false;
        bot.motion.type = POINT_MOTION_TYPE;
        g_world.running = points;
        if (checked)
            ai.movement.playerDungeonDoors.splineId = bot.spline.id;
        return true;
    }
    void Tick()
    {
        g_now += 1500;
        PlayerDungeonFollowDoorNet(&ai, &bot, ai.movement);
    }
};

static void APausedRunChecksTheNewWalk()
{
    Stage s;
    g_world.botLed = g_world.paused = true;
    s.ai.ranged = true;
    s.ai.movement.runDoorAction = "follow";
    s.beside.x = -34.0f;
    CHECK(!s.Refused(s.beside, 28.0f));
    CHECK(s.Walk(-10.0f, "move_reach", ai::StandLeashSource::HostileReach, "reach spell"));
    ai::RunWalkDoorNet(&s.bot);
    CHECK(g_world.runDoorChecks == 0);
    CHECK(!s.bot.spline.done);
    s.bot.x = g_world.running.back().x;
    CHECK(s.bot.GetDistance(&s.beside) <= 28.0f && s.beside.IsWithinLOS(s.bot.x, 0.0f, 0.0f, 0));
    CHECK(s.Refused(s.behind, 28.0f));
    CHECK(!s.Walk(27.0f, "move_reach", ai::StandLeashSource::HostileReach, "reach spell"));
    s.ai.movement.runDoorAction = "follow";
    CHECK(s.Walk(-8.0f, "move_reach", ai::StandLeashSource::SupportWalk, "reach party member to heal"));
    ai::RunWalkDoorNet(&s.bot);
    CHECK(g_world.runDoorChecks == 0);
    CHECK(!s.Walk(27.0f, "move_follow", ai::StandLeashSource::PointMove, "follow"));
    CHECK(s.Walk(0.0f, "move_follow", ai::StandLeashSource::PointMove, "follow"));
    g_world.running.back().x = 27.0f;
    ai::RunWalkDoorNet(&s.bot);
    CHECK(s.bot.spline.done);
}

static void NoDoorNearMeansNoSearch()
{
    for (int round = 0; round < 2; ++round)
    {
        Stage s;
        if (round)
            g_world.shut = false;
        else
            g_world.door = false;
        CHECK(!s.Refused(s.behind));
        CHECK(!s.SetAside(s.behind));
        CHECK(!ai::PlayerDungeonShutDoorOnWay(&s.ai, &s.bot, { WorldPosition(&s.bot), WorldPosition(&s.behind) }));
        CHECK(g_world.searches == 0);
    }
}

static void ABotLedRunARaidAndABotsGroupAreUnchanged()
{
    for (int round = 0; round < 3; ++round)
    {
        Stage s;
        g_world.botLed = round == 0;
        g_world.raid = round == 1;
        s.leader.realPlayer = round != 2;
        CHECK(!s.Refused(s.behind));
        CHECK(!ai::PlayerDungeonShutDoorOnWay(&s.ai, &s.bot, { WorldPosition(&s.bot), WorldPosition(&s.behind) }));
        CHECK(g_world.searches == 0);
        CHECK(g_world.scans == 0);
    }
}

// A bot holds the crown: the doors are asked for the real master still, alive or dead.
static void ABotWithTheCrownDoesNotOpenTheDoors()
{
    for (int round = 0; round < 2; ++round)
    {
        Stage s;
        s.group.leader = s.bot.guid;
        s.leader.alive = round == 0;
        CHECK(s.Refused(s.behind));
        CHECK(!s.Refused(s.beside));
        CHECK(!s.Walk(50.0f));
        CHECK(s.Walk(15.0f));
    }
}

// Two real players: the master left this copy and the other one leads here, the doors are still asked. A master here
// comes before the leader; with neither here nothing is asked.
static void TheLeaderHereCountsWhenTheMasterIsAway()
{
    {
        Stage s;
        Player other;
        other.guid.id = 9;
        other.realPlayer = true;
        other.group = &s.group;
        other.map = &g_otherMap;
        s.ai.master = &other;
        CHECK(ai::PlayerDungeonRealPlayer(&s.ai, &s.bot) == &s.leader);
        CHECK(s.Refused(s.behind));
        other.map = &g_map;
        CHECK(ai::PlayerDungeonRealPlayer(&s.ai, &s.bot) == &other);
        CHECK(ai::PlayerDungeonRealPlayer(&s.ai, &s.bot, true) == &s.leader);
    }
    Stage s;
    Player away;
    away.guid.id = 9;
    away.realPlayer = true;
    away.group = &s.group;
    away.map = &g_otherMap;
    s.ai.master = &away;
    s.leader.realPlayer = false;
    CHECK(!ai::PlayerDungeonRealPlayer(&s.ai, &s.bot));
    CHECK(!s.Refused(s.behind));
}

static void AnotherTargetIsTaken()
{
    Stage s;
    CHECK(!s.SetAside(s.behind)); // nothing is set aside before a walk was refused, and nothing is searched
    CHECK(g_world.searches == 0);
    CHECK(s.Refused(s.behind));
    CHECK(!s.Refused(s.beside));
    CHECK(s.SetAside(s.behind));
    CHECK(!s.SetAside(s.beside));
}

static void WithoutAnotherTargetTheBotDoesNotRunAtTheDoor()
{
    Stage s;
    for (int i = 0; i < 20; ++i)
    {
        CHECK(s.Refused(s.behind));
        CHECK(s.SetAside(s.behind));
        g_now += 500;
    }
    CHECK(g_world.searches <= 11); // one search a second
}

static void AnEnemyThatComesThroughIsFought()
{
    Stage s;
    CHECK(s.Refused(s.behind));
    s.behind.x = 10.0f;
    CHECK(!s.SetAside(s.behind));
    CHECK(!s.Refused(s.behind));
}

static void TheDoorOpens()
{
    Stage s;
    CHECK(s.Refused(s.behind));
    g_world.shut = false;
    g_now += 1500;
    CHECK(!s.SetAside(s.behind));
    CHECK(!s.Refused(s.behind));
    CHECK(s.ai.movement.playerDungeonDoors.enemies.empty());
}

// Seen through a grate and in casting range: the caster keeps it as a target. It is still not walked to.
static void ACasterWhoSeesItMayCast()
{
    Stage s;
    s.behind.x = 30.0f;
    s.ai.ranged = true;
    CHECK(s.Refused(s.behind));
    CHECK(s.SetAside(s.behind));
    g_world.sight = true;
    CHECK(!s.SetAside(s.behind));
    CHECK(s.Refused(s.behind));
    s.ai.ranged = false;
    CHECK(s.SetAside(s.behind)); // a fighter cannot hit it from here
}

// A caster with a spell reach of 28 yd and an enemy 34 yd away: its walk ends 24.5 yd from the enemy.
static Unit& FarEnemy(Stage& s, float doorX, bool seeThrough)
{
    s.ai.ranged = true;
    s.behind.x = 34.0f;
    g_world.doorX = doorX;
    g_world.sight = seeThrough;
    return s.behind;
}

static void ADoorPastTheFiringPointDoesNotRefuse()
{
    Stage s;
    Unit& enemy = FarEnemy(s, 14.0f, true); // a grate 20 yd before the enemy
    CHECK(!s.Refused(enemy, 28.0f));
    CHECK(!s.SetAside(enemy));
}

static void ADoorThatHidesTheEnemyRefuses()
{
    Stage s;
    CHECK(s.Refused(FarEnemy(s, 14.0f, false), 28.0f));
}

static void ADoorBeforeTheFiringPointRefuses()
{
    Stage s;
    CHECK(s.Refused(FarEnemy(s, 5.0f, true), 28.0f));
    // In casting range at this door, but the walk goes on to 24.5 yd from the enemy: still before its end.
    Stage t;
    CHECK(t.Refused(FarEnemy(t, 9.0f, true), 28.0f));
}

static void AFighterAndAMeleeReachTakeTheWholeWay()
{
    Stage s;
    Unit& enemy = FarEnemy(s, 14.0f, true);
    s.ai.ranged = false;
    CHECK(s.Refused(enemy, 28.0f));
    CHECK(g_world.sights == 0);
    Stage t;
    CHECK(t.Refused(FarEnemy(t, 14.0f, true)));
    Stage u;
    CHECK(u.Refused(FarEnemy(u, 14.0f, true), ATTACK_DISTANCE));
    CHECK(g_world.sights == 0);
}

static void AMeleeAndARangedAskGetTheirOwnAnswers()
{
    Stage s;
    Unit& enemy = FarEnemy(s, 14.0f, true);
    CHECK(s.Refused(enemy));
    CHECK(!s.Refused(enemy, 28.0f));
    CHECK(s.Refused(enemy));
    CHECK(g_world.searches == 3);
    CHECK(s.Refused(enemy, 0.5f)); // as melee: the kept read
    CHECK(g_world.searches == 3);
}

// The walk ends at its exact stop: a door just past it does not cut it, though a step of 3 yd goes beyond.
static void TheExactStopBeforeTheDoorIsTested()
{
    {
        Stage s;
        Unit& enemy = FarEnemy(s, 10.0f, true); // the walk ends at x = 9.5, before the door
        CHECK(!s.Refused(enemy, 28.0f));
    }
    Stage s;
    Unit& enemy = FarEnemy(s, 9.0f, true); // the door is before the stop
    CHECK(s.Refused(enemy, 28.0f));
}

static void OneSearchAndFewSightTests()
{
    Stage s;
    Unit& enemy = FarEnemy(s, 14.0f, true);
    CHECK(!s.Refused(enemy, 28.0f));
    CHECK(!s.Refused(enemy, 28.0f));
    CHECK(g_world.searches == 1);
    CHECK(g_world.sights > 0 && g_world.sights <= 12);

    Stage longWay; // a long way with no sight in range: the tests stop at 12 and the whole way is judged
    longWay.ai.ranged = true;
    longWay.behind.x = 60.0f;
    g_world.doorX = 59.0f;
    CHECK(longWay.Refused(longWay.behind, 60.0f));
    CHECK(g_world.searches == 1);
    CHECK(g_world.sights == 12);

    Stage open;
    open.ai.ranged = true;
    g_world.door = false;
    CHECK(!open.Refused(open.behind, 28.0f));
    CHECK(g_world.searches == 0);
    CHECK(g_world.sights == 0);
}

// A point of the way exactly on the range border is looked from once, not twice.
static void APointOnTheRangeBorderIsTestedOnce()
{
    Stage s;
    Unit enemy;
    enemy.x = 40.0f;
    g_world.doorX = 20.0f; // no point of this way sees the enemy
    g_world.sights = 0;
    std::vector<WorldPosition> const way = { WorldPosition(1, 0.0f, 0.0f, 0.0f), WorldPosition(1, 12.0f, 0.0f, 0.0f) };
    std::vector<WorldPosition> part;
    CHECK(!WayToFiringPoint(&s.bot, &enemy, way, 31.0f, part));
    CHECK(g_world.sights == 2); // at x = 9, on the border, and at x = 12
}

// The door can be seen through, so the question finds a free firing point; the walk to the enemy's own place goes on
// through it: out of sight on a pull, or past a corner without sight.
static void AWalkToTheEnemyStopsAtItsStart()
{
    Stage s;
    Unit& enemy = FarEnemy(s, 14.0f, true);
    CHECK(!s.Refused(enemy, 28.0f));
    CHECK(!s.Walk(enemy.x));
    CHECK(!s.Walk(enemy.x, "move_reach", ai::StandLeashSource::PointMove, "ranged sight walk"));
    CHECK(s.Walk(10.0f)); // on its own side of the door
}

static void ADoorThatShutsStopsTheWalkToTheEnemy()
{
    Stage s;
    g_world.shut = false;
    CHECK(s.Walk(50.0f));
    s.Tick();
    CHECK(g_world.stops == 0);
    g_world.shut = true;
    s.Tick();
    CHECK(g_world.stops == 1);
    CHECK(!s.Walk(50.0f));
}

static void AnOpenDoorChangesNothing()
{
    Stage s;
    g_world.shut = false;
    CHECK(s.Walk(50.0f));
    s.Tick();
    s.Tick();
    CHECK(g_world.stops == 0);
}

// The tank's rescue walk is checked like a reach (at its start and while it runs), and no leap crosses a shut door.
static void TheRescueWalkAndTheLeapStopAtAShutDoor()
{
    auto const source = ai::StandLeashSource::PointMove;
    {
        Stage s;
        CHECK(!s.Walk(50.0f, "tank assist", source, "tank assist"));
        CHECK(s.Walk(15.0f, "tank assist", source, "tank assist"));
        CHECK(ai::PlayerDungeonLeapShut(&s.ai, &s.bot, &s.behind));
        CHECK(!ai::PlayerDungeonLeapShut(&s.ai, &s.bot, &s.beside));
    }
    Stage s;
    g_world.shut = false;
    CHECK(!ai::PlayerDungeonLeapShut(&s.ai, &s.bot, &s.behind));
    CHECK(s.Walk(50.0f, "tank assist", source, "tank assist"));
    g_world.shut = true;
    s.Tick();
    CHECK(g_world.stops == 1);
}

static void AHealWalkAndABotLedRunAreNotChecked()
{
    Stage s;
    CHECK(s.Walk(50.0f, "move_reach", ai::StandLeashSource::SupportWalk, "reach party member to heal"));
    s.Tick();
    CHECK(g_world.stops == 0);
    Stage t;
    g_world.botLed = true;
    CHECK(t.Walk(50.0f));
    t.Tick();
    CHECK(g_world.stops == 0);
}

static void ACreatureTargetKeepsThePartyDoorRule()
{
    Stage s;
    CHECK(ai::PlayerDungeonHasShutDoor(&s.ai, &s.bot, nullptr, &s.behind));
    CHECK(ai::PlayerDungeonShutDoorOnWay(&s.ai, &s.bot, {WorldPosition(&s.bot), WorldPosition(&s.behind)}, &s.behind));

    g_world.shut = false;
    CHECK(s.Walk(s.behind.x, "move_follow", ai::StandLeashSource::PointMove, "follow"));
    s.ai.ownerShore.spline = s.bot.spline.GetId();
    s.ai.followTarget.target = &s.behind;
    g_world.shut = true;
    s.Tick();
    CHECK(g_world.stops == 1 && s.bot.spline.done);
}

static void AClickGateThatClosesStopsTheCrossing()
{
    Stage s;
    g_world.shut = false;
    CHECK(s.Walk(28.0f));
    s.bot.x = 22.0f;
    s.ai.movement.clickGateSplineId = s.bot.spline.GetId();
    s.ai.movement.clickGateGuid = g_door.GetGUID();
    s.ai.movement.clickGateCrossing = true;
    s.Tick();
    CHECK(g_world.stops == 0);
    g_world.shut = true;
    s.Tick();
    CHECK(g_world.stops == 1 && s.bot.spline.done);
}

int main()
{
    NoDoorNearMeansNoSearch();
    ABotLedRunARaidAndABotsGroupAreUnchanged();
    ABotWithTheCrownDoesNotOpenTheDoors();
    TheRescueWalkAndTheLeapStopAtAShutDoor();
    TheLeaderHereCountsWhenTheMasterIsAway();
    AnotherTargetIsTaken();
    WithoutAnotherTargetTheBotDoesNotRunAtTheDoor();
    AnEnemyThatComesThroughIsFought();
    TheDoorOpens();
    ACasterWhoSeesItMayCast();
    ADoorPastTheFiringPointDoesNotRefuse();
    ADoorThatHidesTheEnemyRefuses();
    ADoorBeforeTheFiringPointRefuses();
    AFighterAndAMeleeReachTakeTheWholeWay();
    AMeleeAndARangedAskGetTheirOwnAnswers();
    OneSearchAndFewSightTests();
    TheExactStopBeforeTheDoorIsTested();
    APointOnTheRangeBorderIsTestedOnce();
    AWalkToTheEnemyStopsAtItsStart();
    ADoorThatShutsStopsTheWalkToTheEnemy();
    ACreatureTargetKeepsThePartyDoorRule();
    AClickGateThatClosesStopsTheCrossing();
    AnOpenDoorChangesNothing();
    AHealWalkAndABotLedRunAreNotChecked();
    APausedRunChecksTheNewWalk();
    if (g_fail)
    {
        std::printf("player door walk play: %d checks failed\n", g_fail);
        return 1;
    }
    std::printf("player door walk play: passed\n");
    return 0;
}
