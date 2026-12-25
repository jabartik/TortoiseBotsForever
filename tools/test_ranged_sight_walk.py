"""TortoiseBots.Run.RangedWalkForSight: the real supervise, fence, action and walk, compiled against doubles.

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
#include "playerbot/policy/heal/HealSightWalkPolicy.h"
#include "playerbot/policy/combat/StandPullLeashPolicy.h"
#include "playerbot/policy/combat/LedgeHoldPolicy.h"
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
    bool IsDungeon() const { return dungeon; }
    bool isInLineOfSight(PhaseShift const&, float ax, float ay, float, float bx, float by, float, LineOfSightChecks,
        VMAP::ModelIgnoreFlags) const { return Open(ax, ay, bx, by); }
};
struct Spline { bool Finalized() const { return true; } uint32 GetId() const { return 1; } };
struct Creature;
struct Unit
{
    float x = 0, y = 0, z = 0;
    ObjectGuid guid;
    bool alive = true, combat = true, friendly = false;
    Unit* victim = nullptr;
    PhaseShift phase;
    virtual ~Unit() = default;
    float GetPositionX() const { return x; }
    float GetPositionY() const { return y; }
    float GetPositionZ() const { return z; }
    ObjectGuid GetGUID() const { return guid; }
    bool IsAlive() const { return alive; }
    bool IsInCombat() const { return combat; }
    bool IsFriendlyTo(Unit const*) const { return friendly; }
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
enum { CLASS_HUNTER = 3, CLASS_MAGE = 8 };
struct Player : Unit
{
    Map map;
    Spline spline;
    Spline* movespline = &spline;
    int cls = CLASS_MAGE;
    Map* GetMap() { return &map; }
    uint32 GetMapId() const { return 329; }
    int GetClass() const { return cls; }
    void* GetTransport() const { return nullptr; }
    bool IsStopped() const { return true; }
    float GetDistance(Unit const* o) const { return std::hypot(x - o->x, y - o->y) - 2.0f; }
    bool IsNonMeleeSpellCast(bool, bool, bool) const { return false; }
};

enum class BotState { BOT_STATE_COMBAT };
struct LastMovement
{
    uint32 reachWalkSplineId = 0;
    float reachWalkRange = 0;
    ObjectGuid reachWalkTarget;
    bool reachWalkSight = false, reachWalkHealPick = false, reachWalkHostile = false;
    float reachWalkEndX = 0, reachWalkEndY = 0, reachWalkEndZ = 0;
    ai::RangedSightClock sightClock;
};
static LastMovement gMove;
static Unit* gTarget = nullptr;
struct LastMovementValue { LastMovement& Get() { return gMove; } };
struct UnitValue { Unit* Get() { return gTarget; } };
template <class T> struct ValueOf;
template <> struct ValueOf<LastMovement&> { static LastMovementValue* Get() { static LastMovementValue v; return &v; } };
template <> struct ValueOf<Unit*> { static UnitValue* Get() { static UnitValue v; return &v; } };
struct Context
{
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
};
static std::vector<Event> gQueued;
struct Engine { void QueueAction(char const* name, float, Event const& e) { gQueued.push_back(e); } };
static bool gStay = false;
struct PlayerbotAI
{
    Player* bot;
    Context context;
    Engine engine;
    Context* GetAiObjectContext() { return &context; }
    Engine* GetEngineByState(BotState) { return &engine; }
    BotState GetState() const { return BotState::BOT_STATE_COMBAT; }
    bool HasStrategy(char const* name, BotState) { return std::string(name) == "stay" ? gStay : std::string(name) == "ranged"; }
    bool IsRanged(Player*) { return true; }
    static bool IsTank(Player*) { return false; }
    static bool IsHeal(Player*, bool = false) { return false; }
    float GetRange(char const*) { return 30.0f; }
    bool GetSpellRange(char const*, float* max, float* min) { *max = 35.0f; *min = 8.0f; return true; }
    bool CanMove() { return true; }
    bool IsSafe(Unit*) { return true; }
    Unit* GetUnit(ObjectGuid const&) { return nullptr; }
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
static std::uint32_t gRowFlags = 0;
static float gAnchorX = 0, gAnchorY = 0;
namespace TortoiseBots
{
namespace run
{
namespace tuning { static bool RangedWalkForSightOn() { return gKey; } }
static std::uint32_t RowFlagsOfMember(Player*) { return gRowFlags; }
static bool SightPullOfMember(Player*) { return gSightPull; }
static bool LedgeHoldRowOfMember(Player*, ai::LedgeHold&) { return gLedge; }
static bool TankFightAnchorOfMember(Player*, float& x, float& y, float& z)
{
    x = gAnchorX;
    y = gAnchorY;
    z = 0;
    return gAnchorOn;
}
}
namespace BotCommands { static ObjectGuid BotLedRunLead(Player*) { return ObjectGuid{ gBotLed ? 1u : 0u }; } }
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
std::vector<WorldPosition> WorldPosition::getPathStepFrom(WorldPosition const&, Player*) const { return gPath; }
struct AoeHazardCircle {};
static void CollectDamagingDynObjHazards(PlayerbotAI*, Player*, std::vector<AoeHazardCircle>&, bool) {}
static bool InsideAoeEffect(AoeHazardCircle const&, float, float, float) { return false; }
static bool InsideAoeHazard(AoeHazardCircle const&, float, float, float) { return false; }
static bool IsHazardNearPosition(WorldPosition const&) { return false; }
static float AggroWakeRangeYd(float a, float, float, float) { return a; }
static bool StandLeashSummonInFight(Player*, Creature const*) { return false; }
static bool FightTetherAllowsPoint(PlayerbotAI*, Player*, float, float, float) { return true; }
static bool MoveBlockedByCast(bool casting, bool) { return casting; }
static bool BossSeatVetoesReach(PlayerbotAI*, Player*) { return false; }
static bool BossOwnerHoldsCasterReach(PlayerbotAI*, Player*, Unit*) { return false; }
static bool LedgeHoldReachHeld(PlayerbotAI*, Player*, Unit*) { return false; }
constexpr float ACTION_MOVE = 30.0f;
}
namespace G3D { struct Vector3 { float x = 0, y = 0, z = 0; }; }
namespace ai
{
// No sleeping pack in these scenes: the healer walk's sleeper check (HealSightWalkWakes) lets every spot pass.
static bool HealSightWalkWakes(PlayerbotAI*, Player*, WorldPosition const&, std::vector<G3D::Vector3> const*) { return false; }

static bool gWalked = false;
static float gToX = 0, gToY = 0;

class MovementAction
{
public:
    MovementAction(PlayerbotAI* ai) : ai(ai), bot(ai->bot), context(&ai->context) {}
    PlayerbotAI* ai;
    Player* bot;
    Context* context;
    StandLeashSource leashSource = StandLeashSource();
    struct LeashSourceScope { LeashSourceScope(MovementAction&, StandLeashSource) {} };
    std::function<bool(std::vector<G3D::Vector3> const&)> launchGuard;
    bool MoveTo(uint32, float x, float y, float, bool, bool, bool, bool, char const*)
    {
        gWalked = true;
        gToX = x;
        gToY = y;
        return true;
    }
};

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
    virtual bool Execute(Event&) { return false; }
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
    gSightPull = gLedge = gAnchorOn = gStay = false;
    gRowFlags = 0;
    gAnchorX = gAnchorY = 0;
    ai::gWalked = false;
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
int main()
{
    int failed = 0;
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
        walk = block(REACH_H, "bool WalkIntoSight(Unit* target, bool hostile)")
        functions = "\n".join([
            block(REACH_H, "inline float RangedSightRange(PlayerbotAI* ai, Player* bot)"),
            block(REACH_H, "class RangedSightWalkAction"),
            block(REACH_CPP, "bool ai::SightCastSees(Player* bot, Unit* target)").replace("ai::SightCastSees", "SightCastSees"),
            block(REACH_CPP, "ai::SightWalkFence ai::SightWalkFenceOf(PlayerbotAI* ai, Player* bot)")
            .replace("ai::SightWalkFence ai::SightWalkFenceOf", "SightWalkFence SightWalkFenceOf"),
            block(REACH_CPP, "void ai::RangedSightSupervise(PlayerbotAI* ai, Player* bot)")
            .replace("ai::RangedSightSupervise", "RangedSightSupervise"),
        ])
        # The action and the walk call helpers defined after them in the sources.
        ahead = ("static float RangedSightRange(PlayerbotAI* ai, Player* bot);\n"
                 "static bool SightCastSees(Player* bot, Unit* target);\n"
                 "static SightWalkFence SightWalkFenceOf(PlayerbotAI* ai, Player* bot);\n")
        functions = functions.replace("inline float RangedSightRange", "static float RangedSightRange")
        functions = functions.replace("\nbool SightCastSees", "\nstatic bool SightCastSees")
        functions = functions.replace("\nSightWalkFence SightWalkFenceOf", "\nstatic SightWalkFence SightWalkFenceOf")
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
