"""The ranged sight walk and player-led healing target selection compiled against doubles.

Cannon Master Willey (find-willey-L-1224): a hunter stood 52 s without sight of the boss, "reach spell" useless because
the boss was in range. The cold review of 12-24: the walk must keep inside what the run holds the bot to (a stand's
stand-pull row, a "stay") and may change no target.
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
REACH_H = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
REACH_CPP = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()


def block(source, start):
    """The definition that begins at `start`, to the brace that closes it (and a following semicolon)."""
    begin = source.index(start)
    depth = 0
    for i in range(source.index("{", begin), len(source)):
        depth += {"{": 1, "}": -1}.get(source[i], 0)
        if depth == 0:
            end = i + 1
            return source[begin:end + 1] if source[end:end + 1] == ";" else source[begin:end]
    raise AssertionError("unbalanced: " + start)


STUBS = r"""
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <list>
#include <string>
#include <vector>
#include "playerbot/AvoidAoePolicy.h"
#include "playerbot/HealReachPolicy.h"
#include "playerbot/policy/death/PartyRaisePolicy.h"
#include "playerbot/policy/heal/HealSightWalkPolicy.h"
#include "playerbot/policy/combat/StandPullLeashPolicy.h"
#include "playerbot/policy/combat/LedgeHoldPolicy.h"
#include "playerbot/policy/combat/OwnSideReachPolicy.h"
#include "playerbot/strategy/values/HealerCoverage.h"
#include "playerbot/DungeonPlanPolicy.h"

using uint32 = std::uint32_t;
using uint64 = std::uint64_t;

// ---- the world: the bot at (0,0), its target at (10,0), a wall between them that ends at y = 5
struct Seg { float ax, ay, bx, by; };
static std::vector<Seg> gWalls;
static float Side(float ax, float ay, float bx, float by, float cx, float cy) { return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax); }
static bool Open(float ax, float ay, float bx, float by)
{
    for (Seg const& w : gWalls)
        if (Side(ax, ay, bx, by, w.ax, w.ay) * Side(ax, ay, bx, by, w.bx, w.by) < 0 &&
            Side(w.ax, w.ay, w.bx, w.by, ax, ay) * Side(w.ax, w.ay, w.bx, w.by, bx, by) < 0)
            return false;
    return true;
}

enum LineOfSightChecks { LINEOFSIGHT_ALL_CHECKS, LINEOFSIGHT_CHECK_GOBJECT };
namespace VMAP { enum class ModelIgnoreFlags { Nothing, M2 }; }
struct PhaseShift {};
struct ObjectGuid
{
    uint64 v = 0;
    bool IsEmpty() const { return !v; }
    bool operator==(ObjectGuid const& o) const { return v == o.v; }
    bool operator!=(ObjectGuid const& o) const { return v != o.v; }
};
static uint64 GuidKeyCompat(ObjectGuid const& g) { return g.v; }
struct Position
{
    float x, y, z;
    Position(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    float GetPositionX() const { return x; }
    float GetPositionY() const { return y; }
    float GetPositionZ() const { return z; }
};
struct Map
{
    bool dungeon = true;
    float floorZ = 0.0f;
    bool IsDungeon() const { return dungeon; }
    float GetHeight(PhaseShift const&, float, float, float, bool) const { return floorZ; }
    bool isInLineOfSight(PhaseShift const&, float ax, float ay, float, float bx, float by, float, LineOfSightChecks,
        VMAP::ModelIgnoreFlags) const { return Open(ax, ay, bx, by); }
};
struct Spline
{
    bool finished = true;
    bool Finalized() const { return finished; }
    uint32 GetId() const { return 1; }
};
struct Creature;
struct Unit;
struct CombatRef
{
    Unit* enemy;
    bool suppressed = false;
    Unit* GetOther(Unit const*) const { return enemy; }
    bool IsSuppressedFor(Unit const*) const { return suppressed; }
};
struct CombatManager
{
    std::vector<std::pair<int, CombatRef*>> pve, pvp;
    auto const& GetPvECombatRefs() const { return pve; }
    auto const& GetPvPCombatRefs() const { return pvp; }
};
struct Unit
{
    float x = 0, y = 0, z = 0;
    float health = 100;
    ObjectGuid guid;
    bool alive = true, combat = true, friendly = false;
    Unit* victim = nullptr;
    CombatManager combatRefs;
    PhaseShift phase;
    virtual ~Unit() = default;
    float GetPositionX() const { return x; }
    float GetPositionY() const { return y; }
    float GetPositionZ() const { return z; }
    ObjectGuid GetGUID() const { return guid; }
    bool IsAlive() const { return alive; }
    bool IsInCombat() const { return combat; }
    CombatManager const& GetCombatManager() const { return combatRefs; }
    float GetHealthPct() const { return health; }
    bool InSamePhase(Unit const*) const { return true; }
    std::list<Unit*> getAttackers() const { return {}; }
    bool IsFriendlyTo(Unit const*) const { return friendly; }
    bool IsHostileTo(Unit const* other) const { return !other->friendly; }
    Unit* GetVictim() const { return victim; }
    float GetCombatReach() const { return 1.0f; }
    float GetCollisionHeight() const { return 2.0f; }
    PhaseShift const& GetPhaseShift() const { return phase; }
    Position GetHitSpherePointFor(Position const&) const { return Position(x, y, z); }
    bool IsWithinLOSInMap(Unit const* o, LineOfSightChecks = LINEOFSIGHT_ALL_CHECKS,
        VMAP::ModelIgnoreFlags = VMAP::ModelIgnoreFlags::Nothing) const { return Open(x, y, o->x, o->y); }
    virtual Creature* ToCreature() { return nullptr; }
};
struct Creature : Unit
{
    float m_CombatDistance = 0;
    float GetAttackDistance(Unit const*) const { return 20.0f; }
    Creature* ToCreature() override { return this; }
};
enum { POWER_MANA = 0, CLASS_HUNTER = 3, CLASS_MAGE = 8 };
enum class Role { Ranged, Healer, Tank, Melee };
struct Player : Unit
{
    Map map;
    Spline spline;
    Spline* movespline = &spline;
    int cls = CLASS_MAGE;
    uint32 mana = 100;
    Role role = Role::Ranged;
    Map* GetMap() { return &map; }
    uint32 GetMapId() const { return 329; }
    int GetClass() const { return cls; }
    uint32 GetPower(int) const { return mana; }
    void* GetTransport() const { return nullptr; }
    bool IsStopped() const { return true; }
    float GetDistance(Unit const* o) const { return std::hypot(x - o->x, y - o->y) - 2.0f; }
    float GetExactDist(float ox, float oy, float oz) const { return std::hypot(x - ox, y - oy, z - oz); }
    float GetExactDist(Unit const* o) const { return GetExactDist(o->x, o->y, o->z); }
    bool IsValidAttackTarget(Unit const* o) const { return !o->friendly; }
    bool IsNonMeleeSpellCast(bool, bool, bool) const { return false; }
};

enum class SizeFactor { CombatReach, CombatReachWithMelee };
namespace tbhost
{
static float Distance(Player const* bot, Unit const* target, SizeFactor size)
{
    float const minimum = size == SizeFactor::CombatReachWithMelee ? 1.5f : 0.0f;
    return std::max(0.0f, bot->GetExactDist(target) -
        std::max(minimum, bot->GetCombatReach()) - std::max(minimum, target->GetCombatReach()));
}
}

enum class BotState { BOT_STATE_COMBAT };
struct LastMovement
{
    uint32 reachWalkSplineId = 0;
    float reachWalkRange = 0;
    ObjectGuid reachWalkTarget;
    std::string reachWalkSpell;
    bool reachWalkOwnSide = false;
    bool reachWalkSight = false, reachWalkHostile = false, reachWalkLedge = false;
    enum class HealPick { None, Triage, Urgent } reachWalkHealPick = HealPick::None;
    float reachWalkEndX = 0, reachWalkEndY = 0, reachWalkEndZ = 0;
    ai::RangedSightClock sightClock;
    ai::RangedSightClock ledgeSightClock;
};
static LastMovement gMove;
static Unit* gTarget = nullptr;
struct LastMovementValue { LastMovement& Get() { return gMove; } };
struct UnitValue { Unit* Get() { return gTarget; } };
template <class T> struct ValueOf;
template <> struct ValueOf<LastMovement&> { static LastMovementValue* Get() { static LastMovementValue v; return &v; } };
template <> struct ValueOf<Unit*> { static UnitValue* Get() { static UnitValue v; return &v; } };
struct PartyMemberToHeal : UnitValue
{
    std::vector<Player*> eligible;
    Unit* unhealable = nullptr;
    std::vector<Player*> const& GetPartyMembers() const { return eligible; }
    bool Check(Unit* member) const { return member->IsAlive() && member != unhealable; }
};
struct Context
{
    PartyMemberToHeal heals;
    PartyMemberToHeal* GetUntypedValue(char const*) { return &heals; }
    template <class T> auto GetValue(char const*) { return ValueOf<T>::Get(); }
    template <class T> auto GetValue(std::string const&) { return ValueOf<T>::Get(); }
};

struct Event
{
    std::string source, param;
    Event() = default;
    Event(char const* s) : source(s) {}
    Event(std::string s, std::string p) : source(std::move(s)), param(std::move(p)) {}
    std::string getParam() const { return param; }
    std::string getSource() const { return source; }
};
static std::vector<Event> gQueued;
struct Engine { void QueueAction(char const* name, float, Event const& e) { gQueued.push_back(e); } };
static bool gStay = false;
struct PlayerbotAI
{
    Player* bot;
    Context context;
    Engine engine;
    Unit* walkTarget = nullptr;
    bool stopped = false, clockCleared = false;
    Context* GetAiObjectContext() { return &context; }
    Engine* GetEngineByState(BotState) { return &engine; }
    BotState GetState() const { return BotState::BOT_STATE_COMBAT; }
    bool HasStrategy(char const* name, BotState) { return std::string(name) == "stay" ? gStay : std::string(name) == "ranged"; }
    bool IsRanged(Player* member) { return member->role == Role::Ranged; }
    static bool IsTank(Player* member, bool = false) { return member->role == Role::Tank; }
    static bool IsHeal(Player* member, bool = false) { return member->role == Role::Healer; }
    float GetRange(char const*) { return 30.0f; }
    bool GetSpellRange(char const*, float* max, float* min) { *max = 35.0f; *min = 8.0f; return true; }
    bool CanMove() { return true; }
    bool IsSafe(Unit*) { return true; }
    Unit* GetUnit(ObjectGuid const& guid) { return walkTarget && walkTarget->GetGUID() == guid ? walkTarget : nullptr; }
    void StopMoving() { stopped = true; }
    void ClearActionClock() { clockCleared = true; }
};
struct ServerFacade
{
    bool IsHostileTo(Unit*, Unit* o) { return !o->friendly; }
    bool IsAlive(Unit* u) { return u->alive; }
} sServerFacade;
struct WorldTimer { static uint32 now; static uint32 getMSTime() { return now; } };
uint32 WorldTimer::now = 100000;

// ---- what the run says
static bool gKey = true, gBotLed = true, gSightPull = false, gLedge = false, gAnchorOn = false;
static bool gLedgeKey = true;
static std::uint32_t gRowFlags = 0;
static float gAnchorX = 0, gAnchorY = 0;
namespace TortoiseBots
{
namespace run
{
namespace tuning
{
static bool RangedWalkForSightOn() { return gKey; }
static bool LedgeHoldOn() { return gLedgeKey; }
}
static std::uint32_t RowFlagsOfMember(Player*) { return gRowFlags; }
static bool SightPullOfMember(Player*) { return gSightPull; }
static bool BotInLiveRun(Player*) { return gBotLed; }
static bool LedgeHoldRowOfMember(Player*, ai::LedgeHold& line)
{
    return gLedge && gBotLed && gLedgeKey && ai::LedgeHoldFromText("190 115 215 115", line);
}
static bool TankFightAnchorOfMember(Player*, float& x, float& y, float& z)
{
    x = gAnchorX;
    y = gAnchorY;
    z = 0;
    return gAnchorOn;
}
}
namespace BotCommands { static ObjectGuid BotLedRunLead(Player*) { return ObjectGuid{ gBotLed ? 1u : 0u }; } }
namespace bg { static bool BgObjectiveWalkHolds(Player*) { return false; } }
}

namespace ai
{
struct WorldPosition
{
    float x = 0, y = 0, z = 0;
    WorldPosition() = default;
    WorldPosition(Unit* u) : x(u->x), y(u->y), z(u->z) {}
    WorldPosition(uint32, float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    float getX() const { return x; }
    float getY() const { return y; }
    float getZ() const { return z; }
    std::vector<WorldPosition> getPathStepFrom(WorldPosition const&, Player*) const;
};
static std::vector<WorldPosition> gPath;
static int gSightSearches = 0;
static float gSearchGoalY = 0.0f;
std::vector<WorldPosition> WorldPosition::getPathStepFrom(WorldPosition const&, Player*) const
{
    ++gSightSearches;
    gSearchGoalY = y;
    return gPath;
}
static void CollectDamagingDynObjHazards(PlayerbotAI*, Player*, std::vector<AoeHazardCircle>&, bool) {}
static bool IsHazardNearPosition(WorldPosition const&) { return false; }
static float AggroWakeRangeYd(float a, float, float, float) { return a; }
static bool StandLeashSummonInFight(Player*, Creature const*) { return false; }
static bool FightTetherAllowsPoint(PlayerbotAI*, Player*, float, float, float) { return true; }
static bool MoveBlockedByCast(bool casting, bool) { return casting; }
static bool BossSeatVetoesReach(PlayerbotAI*, Player*) { return false; }
static bool BossOwnerHoldsCasterReach(PlayerbotAI*, Player*, Unit*) { return false; }
static bool LedgeHoldReachHeld(PlayerbotAI*, Player*, Unit*) { return false; }
static bool OpeningHoldFor(PlayerbotAI*, Player*, Unit*, bool = false) { return false; }
static bool LedgeHoldReachBlocked(PlayerbotAI*, Player* bot, Unit* target, char const*, LedgeHold* line)
{
    return TortoiseBots::run::LedgeHoldRowOfMember(bot, *line) && LedgeHoldBeyond(*line, target->x, target->y);
}
constexpr float ACTION_MOVE = 30.0f;
}
namespace G3D { struct Vector3 { float x = 0, y = 0, z = 0; }; }
namespace ai
{
static bool gSleepers = false, gShutDoor = false;
static bool HealSightWalkWakes(PlayerbotAI*, Player*, WorldPosition const&, std::vector<G3D::Vector3> const* route)
{
    return gSleepers && route && route->size() > 1;
}
static bool RouteCrossesShutDoor(Player*, std::vector<WorldPosition> const& route, WorldPosition const&)
{
    return gShutDoor && route.size() > 1;
}

static bool gWalked = false;
static bool gLaunchOverEdge = false;
static int gDispatchSearches = 0;
static float gToX = 0, gToY = 0;
static struct { float targetPosRecalcDistance = 0.1f, almostFullHealth = 95.0f; } sPlayerbotAIConfig;

static bool ReachTargetInRange(PlayerbotAI*, Player*, Unit*, std::string const&, float) { return false; }
static bool ExitLatchBlocks(PlayerbotAI*, Player*) { return false; }

static Unit* gRefused = nullptr;
static Unit* gCovered = nullptr;
static std::vector<AoeHazardCircle> gGroundClouds, gDistantClouds;
static std::vector<float> gDistantScans;
static bool GroundReachHeld(PlayerbotAI*, Unit* target) { return gRefused && target == gRefused; }
static bool PlayerDungeonHealer(PlayerbotAI*, Player* bot) { return gKey && !gBotLed && bot->role == Role::Healer; }
static bool InWaterForApproach(Unit*) { return false; }
static bool SideRoomWalkRefused(PlayerbotAI*, Player*, float x, float, float) { return gShutDoor && x == 24.0f; }
float HealReachLimit(PlayerbotAI*) { return 30.0f; }
bool AnotherHealerCoversAlly(PlayerbotAI*, Unit* target, float)
{
    return target == gCovered && CoverApplies(target->GetHealthPct(), 20.0f);
}
static void CollectDamagingDynObjHazardsAt(PlayerbotAI*, Player* bot, float x, float y, float z,
    std::vector<AoeHazardCircle>& out, bool creatureCastersOnly)
{
    assert(creatureCastersOnly);
    out = gGroundClouds;
    if (std::hypot(bot->x - x, bot->y - y, bot->z - z) <= kTrapScanRangeYd - 15.0f)
        return;
    gDistantScans.push_back(x);
    for (AoeHazardCircle const& ring : gDistantClouds)
        if (std::hypot(ring.x - x, ring.y - y, ring.z - z) <= kTrapScanRangeYd)
            out.push_back(ring);
}

class MovementAction
{
public:
    bool playerOrder = false;
    MovementAction(PlayerbotAI* ai) : ai(ai), bot(ai->bot), context(&ai->context) {}
    PlayerbotAI* ai;
    Player* bot;
    Context* context;
    StandLeashSource leashSource = StandLeashSource();
    struct LeashSourceScope { LeashSourceScope(MovementAction&, StandLeashSource) {} };
    std::function<bool(std::vector<G3D::Vector3> const&)> launchGuard;
    bool MoveTo(uint32, float x, float y, float z, bool, bool, bool, bool, char const*)
    {
        ++gDispatchSearches;
        std::vector<G3D::Vector3> path{{bot->x, bot->y, bot->z}};
        path.push_back({x, y, z});
        return Launch(path);
    }
    bool MoveTo2(WorldPosition const&, bool, bool, bool, bool, std::nullptr_t, char const*,
        std::vector<WorldPosition> const* route, bool, bool, Unit* followTarget, bool fixedSpline)
    {
        if (followTarget || !fixedSpline)
            return false;
        std::vector<G3D::Vector3> path;
        for (auto const& p : *route)
            path.push_back({p.getX(), p.getY(), p.getZ()});
        return Launch(path);
    }
    bool Launch(std::vector<G3D::Vector3> path)
    {
        if (gLaunchOverEdge)
            path.insert(path.begin() + 1, {bot->x, 112.0f, bot->z});
        if (launchGuard && !launchGuard(path))
            return false;
        gWalked = true;
        gToX = path.back().x;
        gToY = path.back().y;
        return true;
    }
};

static bool LedgeHoldRouteRefused(Player* bot, LedgeHold const& line, std::vector<G3D::Vector3> const& path)
{
    std::vector<LedgeHoldXY> route{{bot->x, bot->y}};
    for (auto const& p : path)
        route.push_back({p.x, p.y});
    return LedgeHoldRouteCrosses(line, route);
}

static bool LedgeHoldRouteRefused(PlayerbotAI*, Player* bot, std::vector<G3D::Vector3> const& path)
{
    LedgeHold line;
    return TortoiseBots::run::LedgeHoldRowOfMember(bot, line) && LedgeHoldRouteRefused(bot, line, path);
}

#define AI_VALUE(type, name) AiValue<type>(name)
static std::list<ObjectGuid> gPossible;
template <class T> T AiValue(char const*);
template <> std::list<ObjectGuid> AiValue<std::list<ObjectGuid>>(char const*) { return gPossible; }
template <> LastMovement& AiValue<LastMovement&>(char const*) { return gMove; }
template <> Unit* AiValue<Unit*>(char const*) { return gTarget; }

class ReachTargetAction : public MovementAction
{
public:
    ReachTargetAction(PlayerbotAI* ai, char const*, float range) : MovementAction(ai), range(range) {}
    virtual Unit* GetTarget() { return gTarget; }
    virtual bool isUseful() { return true; }
    bool HunterMeleeBlocksRangedReach(Unit*) const { return false; }  // no hunter in melee here: test_ranged_chase_wiring.py
    bool Execute(Event& event) { return ExecuteReach(event); }
    virtual bool ExecuteReach(Event&) { return false; }
    uint32 healSightFailMs = 0;
    float range;
    @WALK@
};
@FUNCTIONS@
}
using namespace ai;

// One scene: the wall from (5,-40) to (5,5); the path goes round its north end.
static Player gBot;
static Creature gBoss;
static PlayerbotAI gAi;
static void Scene()
{
    gWalls = { { 5, -40, 5, 5 } };
    gBot = Player();
    gBot.guid = { 7 };
    gBot.movespline = &gBot.spline;
    gBoss = Creature();
    gBoss.x = 10;
    gBoss.guid = { 10997 };
    gAi.bot = &gBot;
    gTarget = &gBoss;
    gMove = LastMovement();
    ai::gPath = { WorldPosition(0, 0, 12, 0), WorldPosition(0, 10, 12, 0), WorldPosition(0, 10, 0, 0) };
    gKey = gBotLed = true;
    gLedgeKey = true;
    gSightPull = gLedge = gAnchorOn = gStay = false;
    gRowFlags = 0;
    gAnchorX = gAnchorY = 0;
    ai::gWalked = false;
    ai::gLaunchOverEdge = ai::gSleepers = ai::gShutDoor = false;
    ai::gDispatchSearches = 0;
    ai::gSightSearches = 0;
    gQueued.clear();
}
// The supervise at two times 2.1 s apart, then the queued action: whether the bot walked.
static bool Walks()
{
    WorldTimer::now = 100000;
    ai::RangedSightSupervise(&gAi, &gBot);
    WorldTimer::now = 102100;
    ai::RangedSightSupervise(&gAi, &gBot);
    if (gQueued.empty())
        return false;
    RangedSightWalkAction action(&gAi);
    Event event = gQueued.back();
    if (action.isUseful())
        action.Execute(event);
    return ai::gWalked;
}
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failed; } } while (0)
static int HealingCases()
{
    int failed = 0;
    Scene();
    gBotLed = false;
    gBot.role = Role::Healer;
    gBot.combat = false;
    gBot.mana = 88;
    Player tank, first, second;
    tank.x = 2;
    first.x = 24;
    second.x = 19;
    second.z = 8;
    first.victim = second.victim = &gBoss;
    first.health = 55;
    second.health = 79;
    auto& roster = gAi.context.heals.eligible;
    roster = {&tank, &second};
    gTarget = nullptr;
    CHECK(HealSightTarget(&gAi, &gBot, true) == &second);
    gTarget = &tank;
    tank.health = 15;
    CHECK(HealSightTarget(&gAi, &gBot, false) == &tank);
    CHECK(HealSightTarget(&gAi, &gBot, true) == nullptr);
    tank.health = 85;
    roster = {&first, &second, &tank};
    gShutDoor = true;
    CHECK(HealSightTarget(&gAi, &gBot, false) == &second);
    gShutDoor = false;
    CHECK(HealSightTarget(&gAi, &gBot, false) == &first);
    gRefused = &first;
    CHECK(HealSightTarget(&gAi, &gBot, true) == &second);
    gRefused = nullptr;

    first.health = 35;
    second.health = 55;
    CHECK(HealSightTarget(&gAi, &gBot, true) == &first);
    gCovered = &first;
    CHECK(HealSightTarget(&gAi, &gBot, true) == &second);
    gCovered = nullptr;
    gGroundClouds = {{first.x, first.y, first.z, 12.0f}};
    gGroundClouds.front().effectRadius = 2.0f;
    CHECK(HealSightTarget(&gAi, &gBot, true) == &second);
    gGroundClouds.clear();

    first.x = 29;
    first.health = 55;
    second.x = 12;
    second.health = 65;
    gDistantClouds = {{35.0f, first.y, first.z, 10.0f}};
    gDistantScans.clear();
    CHECK(HealSightTarget(&gAi, &gBot, false) == &second);
    CHECK(gDistantScans == std::vector<float>{29.0f});

    first.x = 45;
    gDistantScans.clear();
    gDistantClouds = {{first.x, first.y, first.z, 2.0f}};
    CHECK(HealSightTarget(&gAi, &gBot, false) == &second);
    CHECK(gDistantScans == std::vector<float>{45.0f});
    gDistantScans.clear();
    roster = {&second, &first, &tank};
    first.health = 70;
    CHECK(HealSightTarget(&gAi, &gBot, false) == &second);
    CHECK(gDistantScans.empty());
    gDistantClouds.clear();

    roster = {&tank};
    CHECK(HealSightTarget(&gAi, &gBot, false) == &tank);
    CHECK(HealSightTarget(&gAi, &gBot, true) == nullptr);

    // The fallback must yield to a badly hurt healer regardless of spell availability.
    roster = {&tank, &second};
    second.health = 75;
    gBot.health = 15;
    CHECK(HealSightTarget(&gAi, &gBot, false) == &tank);
    CHECK(HealSightTarget(&gAi, &gBot, true) == nullptr);
    gBot.health = 50;
    CHECK(HealSightTarget(&gAi, &gBot, true) == &second);

    // A spellcaster can be fighting without an auto-attack victim or attackers.
    second.victim = nullptr;
    CombatRef ref{&gBoss};
    second.combatRefs.pve = {{1, &ref}};
    CHECK(HealSightTarget(&gAi, &gBot, true) == &second);
    ref.suppressed = true;
    CHECK(HealSightTarget(&gAi, &gBot, true) == nullptr);
    ref.suppressed = false;
    gBoss.alive = false;
    CHECK(HealSightTarget(&gAi, &gBot, true) == nullptr);
    gBoss.alive = true;

    // Start with a hidden patient at 55 and the ordinary patient at 85.
    second.guid = {9};
    second.health = 55;
    gAi.walkTarget = &second;
    gBot.spline.finished = false;
    gMove.reachWalkSight = true;
    gMove.reachWalkHealPick = LastMovement::HealPick::Urgent;
    gMove.reachWalkTarget = second.guid;
    gMove.reachWalkEndX = 10;
    gMove.reachWalkRange = 30;
    auto const supervise = [&](bool stops)
    {
        gMove.reachWalkSplineId = gBot.spline.GetId();
        gAi.stopped = gAi.clockCleared = false;
        RangedReachWalkSupervise(&gAi, &gBot);
        CHECK(gAi.stopped == stops);
        CHECK(gAi.clockCleared == stops);
        CHECK((gMove.reachWalkSplineId == 0) == stops);
    };
    supervise(false);
    gCovered = &second;
    second.health = 20;
    supervise(false);
    second.health = 55;
    supervise(true);
    gCovered = nullptr;
    roster = {&tank};
    supervise(true);
    roster = {&tank, &second};
    gAi.context.heals.unhealable = &second;
    supervise(true);
    gAi.context.heals.unhealable = nullptr;
    gAi.walkTarget = nullptr;
    supervise(true);
    gAi.walkTarget = &second;
    supervise(false);
    tank.health = 80;
    supervise(false);
    tank.health = 50;
    supervise(true);
    tank.health = 85;
    second.combat = false;
    supervise(true);
    second.combat = true;
    second.health = 80;
    supervise(true);
    second.health = 45;
    gBot.health = 49;
    supervise(true);
    gAi.walkTarget = nullptr;
    return failed;
}

static int LedgeCases()
{
    int failed = 0;
    enum class Route { Clear, NoSight, OverEdge, LaunchOverEdge, WrongFloor, ShutDoor, Sleepers };
    struct Case
    {
        char const* name;
        Role role;
        bool hunter, sightBlocked, botLed, key;
        float enemyY;
        Route route;
        bool searches, walks;
    };
    Case const cases[] = {
        {"Auto Shot minimum", Role::Ranged, true, false, true, true, 116.1f, Route::Clear, true, true},
        {"Auto Shot minimum and no sight", Role::Ranged, true, true, true, true, 116.1f, Route::Clear, true, true},
        {"no sight in range", Role::Ranged, false, true, true, true, 116.1f, Route::Clear, true, true},
        {"enemy across the line", Role::Ranged, false, true, true, true, 114.0f, Route::Clear, true, true},
        {"healer", Role::Healer, false, true, true, true, 116.1f, Route::Clear, true, true},
        {"no spot", Role::Ranged, false, true, true, true, 116.1f, Route::NoSight, true, false},
        {"path goes over the edge", Role::Ranged, false, true, true, true, 116.1f, Route::OverEdge, true, false},
        {"launch goes over the edge", Role::Ranged, false, true, true, true, 116.1f, Route::LaunchOverEdge, true, false},
        {"different floor", Role::Ranged, false, true, true, true, 116.1f, Route::WrongFloor, true, false},
        {"shut door", Role::Ranged, false, true, true, true, 116.1f, Route::ShutDoor, true, false},
        {"sleeping group", Role::Ranged, false, true, true, true, 116.1f, Route::Sleepers, true, false},
        {"player led", Role::Ranged, false, true, false, true, 116.1f, Route::Clear, false, false},
        {"disabled", Role::Ranged, false, true, true, false, 116.1f, Route::Clear, false, false},
        {"cast already possible", Role::Ranged, false, false, true, true, 116.1f, Route::Clear, false, false},
        {"tank", Role::Tank, false, true, true, true, 116.1f, Route::Clear, false, false},
        {"melee", Role::Melee, false, true, true, true, 116.1f, Route::Clear, false, false},
    };
    for (Case const& c : cases)
    {
        int const before = failed;
        Scene();
        gKey = false;
        gLedge = true;
        gLedgeKey = c.key;
        gBotLed = c.botLed;
        gRowFlags = kPlanFlagStandPull;
        gBot.cls = c.hunter ? CLASS_HUNTER : CLASS_MAGE;
        gBot.role = c.role;
        gBot.x = 200.2f; gBot.y = 125.0f; gBot.z = gBot.map.floorZ = 109.8f;
        gBoss.x = 200.8f; gBoss.y = c.enemyY; gBoss.z = 107.9f;
        gWalls.clear();
        if (c.sightBlocked)
        {
            float const bottom = c.route == Route::NoSight || c.route == Route::OverEdge ? 112.0f : 118.0f;
            gWalls.push_back({200.5f, bottom, 200.5f, c.hunter ? 121.0f : 127.0f});
        }
        ai::gPath = c.hunter
            ? std::vector<WorldPosition>{{0, 200.2f, 125, 109.8f}, {0, 200.2f, 137, 109.8f}}
            : std::vector<WorldPosition>{{0, 198, 121, 109.8f}, {0, 198, 117.5f, 109.8f}};
        if (c.route == Route::OverEdge)
            ai::gPath.insert(ai::gPath.begin(), WorldPosition(0, 200.2f, 112.0f, 109.8f));
        ai::gLaunchOverEdge = c.route == Route::LaunchOverEdge;
        ai::gShutDoor = c.route == Route::ShutDoor;
        ai::gSleepers = c.route == Route::Sleepers;
        if (c.route == Route::WrongFloor)
            for (WorldPosition& point : ai::gPath)
                point.z -= 4.0f;

        WorldTimer::now = 100000;
        RangedSightSupervise(&gAi, &gBot);
        WorldTimer::now = 102999;
        RangedSightSupervise(&gAi, &gBot);
        CHECK(gQueued.empty());
        WorldTimer::now = 103000;
        RangedSightSupervise(&gAi, &gBot);
        CHECK(gQueued.size() == (c.searches ? 1u : 0u));
        if (!gQueued.empty())
        {
            RangedSightWalkAction action(&gAi);
            Event event = gQueued.back();
            CHECK(action.isUseful());
            CHECK(action.Execute(event) == c.walks);
            gQueued.clear();
            WorldTimer::now = 105999;
            RangedSightSupervise(&gAi, &gBot);
            CHECK(gQueued.empty());
            WorldTimer::now = 106000;
            RangedSightSupervise(&gAi, &gBot);
            CHECK(gQueued.size() == 1);
        }
        CHECK(ai::gSightSearches == (c.searches ? 1 : 0));
        CHECK(ai::gDispatchSearches == 0);
        CHECK(ai::gWalked == c.walks);
        if (c.walks)
        {
            CHECK(ai::gToY >= 117.0f);
            if (c.hunter)
            {
                CHECK(ai::gSearchGoalY > gBot.y);
                CHECK(ai::gToY > gBot.y && ai::gToY < gBot.y + 2.0f);
            }
        }
        if (failed != before)
            std::printf("Case: %s\n", c.name);
    }
    return failed;
}

int main()
{
    int failed = LedgeCases() + HealingCases();
    Scene();
    CHECK(Walks());                               // no hold: round the corner
    CHECK(ai::gToY > 9.0f);
    CHECK(gTarget == &gBoss);

    Scene(); gKey = false;
    CHECK(!Walks());                              // off: nothing queued, nothing kept
    CHECK(gQueued.empty());
    CHECK(gMove.sightClock.target == 0);

    // Every stand row is closed.
    Scene(); gRowFlags = kPlanFlagStandPull;
    CHECK(!Walks());
    Scene(); gRowFlags = kPlanFlagStandPull | kPlanFlagStandPullFightBack;
    CHECK(!Walks());                              // Scholomance 76: behind the corner on purpose

    Scene(); gStay = true;
    CHECK(!Walks());
    Scene(); gSightPull = true;
    CHECK(!Walks());
    Scene(); gLedge = true;
    CHECK(!Walks());
    Scene(); gAnchorOn = true; gAnchorY = -20; gWalls.push_back({ -40, -10, 4, -10 });
    CHECK(!Walks());                              // a fight point on the other side

    Scene(); ai::gPath = { WorldPosition(0, 0, 40, 0), WorldPosition(0, 10, 40, 0) };
    gWalls = { { 5, -40, 5, 38 } };               // the corner is 38 yd of walking away
    CHECK(!Walks());
    CHECK(gTarget == &gBoss);                     // and the target stays
    Scene(); gBotLed = false;
    CHECK(!Walks());

    // The queued walk is bound to its target's guid: after a target switch it does not walk for the new one.
    Scene();
    WorldTimer::now = 100000;
    ai::RangedSightSupervise(&gAi, &gBot);
    WorldTimer::now = 102100;
    ai::RangedSightSupervise(&gAi, &gBot);
    CHECK(gQueued.size() == 1);
    {
        Creature other;
        other.x = 10;
        other.guid = { 11054 };
        gTarget = &other;
        RangedSightWalkAction action(&gAi);
        Event event = gQueued.back();
        ai::gWalked = false;
        CHECK(action.isUseful());
        CHECK(!action.Execute(event));
        CHECK(!ai::gWalked);
        CHECK(gTarget == &other);
    }

    // The key off when the queued walk runs: it does not walk.
    Scene();
    WorldTimer::now = 100000;
    ai::RangedSightSupervise(&gAi, &gBot);
    WorldTimer::now = 102100;
    ai::RangedSightSupervise(&gAi, &gBot);
    CHECK(gQueued.size() == 1);
    {
        gKey = false;
        RangedSightWalkAction action(&gAi);
        Event event = gQueued.back();
        ai::gWalked = false;
        CHECK(!action.Execute(event));
        CHECK(!ai::gWalked);
    }

    // The wait time is asked again when it runs: a clock reset since the queue holds the walk.
    Scene();
    WorldTimer::now = 100000;
    ai::RangedSightSupervise(&gAi, &gBot);
    WorldTimer::now = 102100;
    ai::RangedSightSupervise(&gAi, &gBot);
    CHECK(gQueued.size() == 1);
    {
        gMove.sightClock.sinceMs = WorldTimer::now;
        RangedSightWalkAction action(&gAi);
        Event event = gQueued.back();
        ai::gWalked = false;
        CHECK(!action.Execute(event));
        CHECK(!ai::gWalked);
    }
    std::printf("%d failed\n", failed);
    return failed ? 1 : 0;
}
"""


class RangedSightWalkTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_the_walk_keeps_inside_what_the_run_holds(self):
        walk = block(REACH_H, "bool WalkIntoSight(Unit* target, bool hostile,")
        functions = "\n".join([
            block(REACH_CPP, "static bool HealSightFighting("),
            block(REACH_CPP, "Unit* ai::HealSightTarget(").replace("ai::HealSightTarget", "HealSightTarget"),
            block(REACH_H, "inline float RangedSightRange(PlayerbotAI* ai, Player* bot)"),
            block(REACH_H, "class RangedSightWalkAction"),
            block(REACH_CPP, "bool ai::SightCastSees(Player* bot, Unit* target)").replace("ai::SightCastSees", "SightCastSees"),
            block(REACH_CPP, "ai::SightWalkFence ai::SightWalkFenceOf(PlayerbotAI* ai, Player* bot, bool ledgeWalk)")
            .replace("ai::SightWalkFence ai::SightWalkFenceOf", "SightWalkFence SightWalkFenceOf"),
            block(REACH_CPP, "bool ai::LedgeSightWalkWanted(").replace("ai::LedgeSightWalkWanted", "LedgeSightWalkWanted"),
            block(REACH_CPP, "void ai::RangedSightSupervise(PlayerbotAI* ai, Player* bot)")
            .replace("ai::RangedSightSupervise", "RangedSightSupervise"),
            block(REACH_CPP, "void ai::RangedReachWalkSupervise(PlayerbotAI* ai, Player* bot)")
            .replace("ai::RangedReachWalkSupervise", "RangedReachWalkSupervise"),
        ])
        # The action and the walk call helpers defined after them in the sources.
        ahead = ("static float RangedSightRange(PlayerbotAI* ai, Player* bot);\n"
                 "static bool SightCastSees(Player* bot, Unit* target);\n"
                 "static SightWalkFence SightWalkFenceOf(PlayerbotAI* ai, Player* bot, bool ledgeWalk = false);\n"
                 "static bool LedgeSightWalkWanted(PlayerbotAI* ai, Player* bot, Unit* target, LedgeHold& ledge);\n")
        functions = functions.replace("inline float RangedSightRange", "static float RangedSightRange")
        functions = functions.replace("\nbool SightCastSees", "\nstatic bool SightCastSees")
        functions = functions.replace("\nSightWalkFence SightWalkFenceOf", "\nstatic SightWalkFence SightWalkFenceOf")
        functions = functions.replace("\nbool LedgeSightWalkWanted", "\nstatic bool LedgeSightWalkWanted")
        source = STUBS.replace("class ReachTargetAction : public MovementAction", ahead + "class ReachTargetAction : public MovementAction")
        source = source.replace("@WALK@", walk).replace("@FUNCTIONS@", functions)
        with tempfile.TemporaryDirectory(prefix="ranged-sight-") as folder:
            cpp = pathlib.Path(folder) / "test.cpp"
            exe = pathlib.Path(folder) / "test"
            cpp.write_text(source)
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT / "ai"), "-I", str(ROOT), str(cpp), "-o", str(exe)],
                                   capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr[:6000])
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout)


if __name__ == "__main__":
    unittest.main()
