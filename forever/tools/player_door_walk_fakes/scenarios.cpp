// The small world the door rules of a player's dungeon group are played in (forever/tools/test_player_door_walk_play.py
// cuts the module code into the .inc files). The fakes: one door as the line x = doorX, sight as a switch, a path that is
// a straight line and is counted.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <list>
#include <map>
#include <optional>
#include <string>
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

#define ATTACK_DISTANCE 5.0f
struct { float contactDistance = 0.5f; } sPlayerbotAIConfig;

struct World
{
    bool door = true;
    bool shut = true;
    float doorX = 25.0f;
    bool sight = false;
    bool botLed = false;
    bool raid = false;
    int searches = 0;
    int scans = 0;
    int sights = 0;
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
    GameObject* GetGameObject(ObjectGuid guid) const { return g_world.door && guid == g_door.guid ? &g_door : nullptr; }
} g_map;

struct Unit
{
    ObjectGuid guid;
    float x = 0.0f, y = 0.0f, z = 0.0f;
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

struct Player;
struct Group
{
    ObjectGuid leader;
    bool isRaidGroup() const { return g_world.raid; }
    ObjectGuid GetLeaderGUID() const { return leader; }
};

struct FindGameObjectOptions { int GameObjectType = 0; bool IsSpawned = false; };

struct Player : Unit
{
    Group* group = nullptr;
    bool realPlayer = false;
    bool alive = true;
    Group* GetGroup() const { return group; }
    Map* GetMap() const { return &g_map; }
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

namespace ai { enum class OwnerRunRole : std::uint8_t { None, BotLed }; }
namespace TortoiseBots { namespace run
{
    static ai::OwnerRunRole RunRoleOf(Player*) { return g_world.botLed ? ai::OwnerRunRole::BotLed : ai::OwnerRunRole::None; }
} }

struct LastMovement
{
#include "memory.inc"
};

struct PlayerbotAI
{
    LastMovement movement;
    bool ranged = false;
    bool IsRealPlayer() const { return false; }
    bool IsRealPlayer(Player* player) const { return player->realPlayer; }
    uint64 GetTransitionGeneration() const { return 1; }
    bool IsRanged(Player*) const { return ranged; }
    float GetRange(std::string const&) const { return 30.0f; }
};

static LastMovement* FollowDoorMemoryOf(PlayerbotAI* ai) { return &ai->movement; }
static bool FollowDoorShut(GameObject* go) { return go && g_world.shut; }
static GameObject* FollowDoorObject(Player*, DoorWatch::NearDoor const&) { return g_world.door ? &g_door : nullptr; }

static DoorWatch::NearDoor const* FirstShutDoorOnRoute(Player*, std::vector<DoorWatch::NearDoor> const* gates,
    std::vector<WorldPosition> const& route, WorldPosition const* = nullptr)
{
    if (gates && g_world.shut)
        for (DoorWatch::NearDoor const& spot : *gates)
            for (std::size_t i = 1; i < route.size(); ++i)
                if ((route[i - 1].x - g_world.doorX) * (route[i].x - g_world.doorX) < 0.0f)
                    return &spot;
    return nullptr;
}

namespace ai
{
    bool PlayerDungeonHasShutDoor(PlayerbotAI* ai, Player* bot, std::uint32_t* revision = nullptr);
    bool PlayerDungeonShutDoorOnWay(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const& route);
    bool PlayerDungeonEnemyBehindDoor(PlayerbotAI* ai, Player* bot, Unit* enemy, bool notedOnly = false,
        float reach = 0.0f);
}

#include "code.inc"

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
        bot.group = &group;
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
};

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

int main()
{
    NoDoorNearMeansNoSearch();
    ABotLedRunARaidAndABotsGroupAreUnchanged();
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
    if (g_fail)
    {
        std::printf("player door walk play: %d checks failed\n", g_fail);
        return 1;
    }
    std::printf("player door walk play: passed\n");
    return 0;
}
