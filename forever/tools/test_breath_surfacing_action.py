#!/usr/bin/env python3
"""The breath watchdog's move and its flag, through the real functions.

ai::SurfaceForBreath (what the bot does under water) and ai::SurfacingForBreath (what makes its queued orders wait) are
cut out of MovementActions.cpp and compiled against a small stand-in bot, with the real BotSwimPolicy.h. The pure clock
(BreathWatchStep) has its own test; this is the code that reads the bot and orders the move.
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ACTIONS = ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp"
AI = ROOT / "ai/playerbot/PlayerbotAI.cpp"
ACTION_HEADER = ACTIONS.with_suffix(".h")
SWIM_STATE = ROOT / "forever/src/host/TbSwimState.cpp"


def func(path, signature):
    """The definition whose first line contains `signature`, up to its closing brace."""
    text = path.read_text(encoding="utf-8")
    i = text.index(signature)
    j = text.index("{", i)
    depth = 0
    for k in range(j, len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[i:k + 1]
    raise AssertionError(signature)


WORLD = r"""
#include "ai/playerbot/PlayerSwimFollowPolicy.h"
#include "ai/playerbot/policy/move/BotSwimPolicy.h"
#include "ai/playerbot/policy/death/ReclaimMovementPolicy.h"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <type_traits>

using uint32 = std::uint32_t;
using int32 = std::int32_t;

static uint32 gNowMs = 100000;
namespace WorldTimer { static uint32 getMSTime() { return gNowMs; } }

enum { BREATH_TIMER = 1, SPELL_AURA_WATER_BREATHING = 82, LIQUID_MAP_NO_WATER = 0, LIQUID_MAP_ABOVE_WATER = 1,
    LIQUID_MAP_IN_WATER = 4, LIQUID_MAP_UNDER_WATER = 8 };

namespace G3D { struct Vector3 { float x = 0.0f, y = 0.0f, z = 0.0f; }; }

enum { UNIT_FLAG_FLEEING = 1, UNIT_FLAG_CONFUSED = 2 };

enum class map_liquidHeaderTypeFlags { Water, Magma, Slime };
struct LiquidData
{
    struct Flags
    {
        map_liquidHeaderTypeFlags value = map_liquidHeaderTypeFlags::Water;
        bool HasFlag(map_liquidHeaderTypeFlags flag) const { return value == flag; }
    } type_flags;
    float level = 0.0f;
    float depth_level = -20.0f;
};

struct Map
{
    LiquidData data;
    bool readable = true;
    int GetLiquidStatus(int, float, float, float, int, LiquidData* liquid) const
    {
        if (!readable)
            return LIQUID_MAP_NO_WATER;
        *liquid = data;
        return LIQUID_MAP_UNDER_WATER;
    }
};

// The bot's motion master and spline in one. As on the server, MovePoint only
// queues the walk: its spline (a new id, its end) starts at the next movement update, Update().
struct MotionMaster
{
    int moves = 0;
    float z = 0.0f; // the last ordered z
    bool queued = false;
    G3D::Vector3 order;
    G3D::Vector3 end;
    uint32 id = 0;
    bool finalized = true;
    uint32 GetId() const { return id; }
    bool Finalized() const { return finalized; }
    G3D::Vector3 FinalDestination() const { return end; }
    void MovePoint(int, float x, float y, float to, bool)
    {
        ++moves;
        z = to;
        order = { x, y, to };
        queued = true;
    }
    void Update()
    {
        if (!queued)
            return;
        queued = false;
        ++id;
        end = order;
        finalized = false;
    }
    void Stop()
    {
        queued = false;
        finalized = true;
    }
    // A walk somebody else started, already running.
    void Foreign()
    {
        queued = false;
        ++id;
        end = { 40.0f, 50.0f, -9.0f };
        finalized = false;
    }
};

struct Player
{
    bool alive = true;
    bool underWater = true;
    bool overPool = true;
    bool waterBreathing = false;
    Map map;
    float positionZ = -9.0f;
    int32 breathMs = 60000;
    MotionMaster motion;
    MotionMaster* movespline = &motion;
    bool IsAlive() const { return alive; }
    bool GetTransport() const { return false; }
    bool IsInFlight() const { return false; }
    bool IsFlying() const { return false; }
    bool IsStopped() const { return motion.finalized; }
    bool HasUnitFlag(int) const { return false; }
    uint32 GetMapId() const { return 48; }
    bool IsUnderWater() const { return underWater; }
    int32 GetMirrorTimerLeft(int) const { return breathMs; }
    bool HasAuraType(int) const { return waterBreathing; }
    Map const* FindMap() const { return &map; }
    int GetPhaseShift() const { return 0; }
    int GetLiquidStatus() const
    {
        if (!overPool)
            return LIQUID_MAP_NO_WATER;
        if (underWater)
            return LIQUID_MAP_UNDER_WATER;
        return positionZ < map.data.level ? LIQUID_MAP_IN_WATER : LIQUID_MAP_ABOVE_WATER;
    }
    std::string GetName() const { return "Bot"; }
    float GetPositionX() const { return 1.0f; }
    float GetPositionY() const { return 2.0f; }
    float GetPositionZ() const { return positionZ; }
    float GetCollisionHeight() const { return 2.0f; }
    MotionMaster* GetMotionMaster() { return &motion; }
};

using Unit = Player;

static bool gPlayerLedDungeon = false;
namespace TortoiseBots { namespace aoe
{
    static bool PlayerLedDungeon(Player*) { return gPlayerLedDungeon; }
} }

struct LastMovement
{
    uint32 breathSurfaceSinceMs = 0;
    uint32 breathUnderwaterSinceMs = 0;
    uint32 breathRetrySinceMs = 0;
};

struct Value
{
    LastMovement& last;
    LastMovement& Get() { return last; }
};

struct AvoidAoeAction
{
    bool OwnsHazardWalk() const { return false; }
};

struct TargetValue
{
    Player* target = nullptr;
    Player* Get() { return target; }
};

struct Context
{
    LastMovement last;
    Value value{ last };
    TargetValue followTarget;
    template <class T> auto* GetValue(char const*)
    {
        if constexpr (std::is_same_v<T, Unit*>)
            return &followTarget;
        else
            return &value;
    }
    AvoidAoeAction* GetAction(char const*) { return nullptr; }
};

struct PlayerbotAI
{
    enum class MovePurpose { Ordinary, PartyRaise, Hazard, Breath };
    Player* bot;
    Context context;
    Context* aiObjectContext = &context;
    bool waiting = false;
    bool blocked = false;
    bool runHeld = false;
    struct { bool const& active; bool Started() const { return active; } } partyReclaimHold_{ waiting };
    ai::ReclaimBreathWatch reclaimBreath_;
    ai::ReclaimEscapeWalk reclaimMagmaWalk_;
    uint32 partyRaiseSpline_ = 0;
    explicit PlayerbotAI(Player* b) : bot(b) {}
    Context* GetAiObjectContext() { return &context; }
    Player* GetBot() { return bot; }
    ai::PlayerSwimTrail playerSwimTrail;
    ai::PlayerSwimTrail* GetPlayerSwimTrail(Unit* target) { return target ? &playerSwimTrail : nullptr; }
    ai::ReclaimBreathWatch* ReclaimBreathForWait() { return waiting ? &reclaimBreath_ : nullptr; }
    bool PartyReclaimHeld() const { return waiting; }
    bool CanMove(bool ignoreReturnHold, MovePurpose purpose) const
    {
        return !blocked && (ignoreReturnHold || (!runHeld && (!waiting || purpose == MovePurpose::Breath)));
    }
    MovePurpose CurrentReclaimWalkPurpose();
    bool CanSurfaceForBreath();
    bool IsJumping() const { return false; }
    void StopMoving() { bot->motion.Stop(); }
    void ServerUpdate(); // the real UpdateAI lines from the force stop to the breath watch
};

static struct { void logEvent(PlayerbotAI*, char const*, char const*, std::string const&) {} } sPlayerbotAIConfig;
#define TB_LOG_DETAIL(...) ((void)0)

// The terrain-only probe can miss liquid that the map reports.
static bool gProbeSaysDeep = true;
static bool gRunSwimOn = true;
static bool gExitLatch = false;

namespace ai
{
    static bool DungeonRunSwimOn(uint32) { return gRunSwimOn; }
    static bool ExitLatchBlocks(PlayerbotAI*, Player*) { return gExitLatch; }
    static bool DeepWaterUnder(Player* bot, float& level, float& groundZ)
    {
        level = bot->map.data.level;
        groundZ = bot->map.data.depth_level;
        return gProbeSaysDeep;
    }
    static void LogMovementReason(PlayerbotAI*, Player*, char const*, char const*, uint32, float, float, float) {}
    static bool RunDoorPoint(PlayerbotAI*, Player* bot, uint32 id, float x, float y, float z, bool generatePath, char const*)
    {
        bot->GetMotionMaster()->MovePoint(id, x, y, z, generatePath);
        return true;
    }
    bool SurfaceForBreath(PlayerbotAI* ai, Player* bot);
    bool SurfacingForBreath(PlayerbotAI* ai);
}
"""

CASES = r"""
static int failed = 0;
#define CHECK(x, what) do { if (!(x)) { std::cout << "FAIL line " << __LINE__ << ": " << what << "\n"; ++failed; } } while (0)

static void SurfacesAndComesBack()
{
    Player bot;
    bot.positionZ = -65.0f;
    bot.map.data.level = -56.0f;
    bot.map.data.depth_level = -66.0f;
    PlayerbotAI ai(&bot);
    bot.breathMs = 60000;
    CHECK(!ai::SurfaceForBreath(&ai, &bot) && !bot.motion.moves, "air enough: left alone");
    bot.breathMs = 5000;
    CHECK(ai::SurfaceForBreath(&ai, &bot), "low breath: the watchdog takes the move");
    CHECK(bot.motion.moves == 1 && std::fabs(bot.motion.z + 57.2f) < 0.001f, "swim height " << bot.motion.z);
    CHECK(ai::SurfacingForBreath(&ai), "its queued orders wait");
    bot.positionZ = bot.motion.z;
    bot.underWater = bot.map.data.level - bot.positionZ > bot.GetCollisionHeight();
    CHECK(bot.GetLiquidStatus() == LIQUID_MAP_IN_WATER, "head out with feet still in the pool");
    bot.breathMs = 20000; // the head is out, the timer still fills
    gNowMs += 1000;
    CHECK(ai::SurfaceForBreath(&ai, &bot) && bot.motion.moves == 1, "held at the surface, no new move");
    bot.breathMs = -1; // full: the core stops the timer
    gNowMs += 1000;
    CHECK(!ai::SurfaceForBreath(&ai, &bot), "done");
    CHECK(!ai::SurfacingForBreath(&ai), "the orders flow again");

    Player breather;
    breather.breathMs = -1;
    breather.waterBreathing = true;
    PlayerbotAI other(&breather);
    for (int i = 0; i < 40; ++i, gNowMs += 1000)
        CHECK(!ai::SurfaceForBreath(&other, &breather), "water breathing never surfaces");
    CHECK(!breather.motion.moves, "no move");
}

static void SurfacingUsesTheMapOrRisesEightYards()
{
    gProbeSaysDeep = false;
    for (bool read : { true, false })
    {
        Player bot;
        bot.map.readable = read;
        bot.breathMs = 5000;
        PlayerbotAI ai(&bot);
        CHECK(ai::SurfaceForBreath(&ai, &bot), "low breath always orders a move, map read " << read);
        CHECK(bot.motion.moves == 1 && ai::SurfacingForBreath(&ai), "the ascent was ordered before waiting");
        float const expectedZ = read ? -1.2f : bot.positionZ + 8.0f;
        CHECK(std::fabs(bot.motion.z - expectedZ) < 0.001f, "target z " << bot.motion.z);
    }
    gProbeSaysDeep = true;

    Player gatherer;
    gatherer.map.readable = false;
    CHECK(TortoiseBots::swim::BreathSurfaceZ(gatherer, true) == gatherer.positionZ + 8.0f, "gatherer on a miss");
    gatherer.map.readable = true;
    gatherer.map.data.type_flags.value = map_liquidHeaderTypeFlags::Magma;
    CHECK(TortoiseBots::swim::BreathSurfaceZ(gatherer, true) == gatherer.positionZ + 8.0f, "gatherer in magma");
}

// A surfacing that can no longer end (the bot died, or left the water) stops holding its orders.
static void StaleFlagIsDropped()
{
    for (bool died : { true, false })
    {
        Player bot;
        bot.breathMs = 5000;
        PlayerbotAI ai(&bot);
        CHECK(ai::SurfaceForBreath(&ai, &bot), "surfacing");
        gNowMs += 1000;
        CHECK(ai::SurfacingForBreath(&ai), "still in the water: held");
        if (died)
            bot.alive = false;
        else
            bot.overPool = bot.underWater = false;
        CHECK(!ai::SurfacingForBreath(&ai), (died ? "dead: released" : "out of the water: released"));
        CHECK(!ai.context.last.breathSurfaceSinceMs, "the flag is cleared");
    }
}

// The walk starts only at the next movement update: the swim must still be the bot's own when it does.
static void SwimGoesOnAfterItsSplineStarts()
{
    gRunSwimOn = false; // outdoors: only the reclaim wait runs the watch
    Player bot;
    bot.breathMs = 5000;
    PlayerbotAI ai(&bot);
    ai.waiting = true;
    ai.ServerUpdate();
    CHECK(bot.motion.moves == 1 && bot.motion.finalized, "ordered, not started yet");
    CHECK(ai::SurfaceForBreath(&ai, &bot), "the action asks again in the same update");
    bot.motion.Update();
    uint32 const swim = bot.motion.id;
    int const orders = bot.motion.moves;
    for (int i = 0; i < 3; ++i, gNowMs += 200, bot.motion.Update())
    {
        ai.ServerUpdate();
        CHECK(!bot.motion.finalized && bot.motion.id == swim, "still swimming, update " << i);
    }
    CHECK(bot.motion.moves == orders, "no new order while the swim runs");

    bot.underWater = false; // the head is out, the rest of the walk goes on
    bot.breathMs = 20000;
    ai.ServerUpdate();
    CHECK(!bot.motion.finalized && bot.motion.id == swim, "the swim reaches its end");

    bot.underWater = true; // a walk of somebody else is stopped, and the swim is ordered again
    bot.breathMs = 5000;
    bot.motion.Foreign();
    ai.ServerUpdate();
    CHECK(bot.motion.finalized && bot.motion.queued && bot.motion.moves == orders + 1, "foreign walk stopped");
    bot.motion.Update();
    ai.ServerUpdate();
    CHECK(!bot.motion.finalized, "the new swim goes on");

    bot.underWater = false;
    bot.breathMs = -1; // full: the watch ends, and a walk to the same spot is no longer the swim
    ai.ServerUpdate();
    bot.motion.finalized = false;
    CHECK(ai.CurrentReclaimWalkPurpose() == PlayerbotAI::MovePurpose::Ordinary, "the surfacing is over");
    gRunSwimOn = true;
}

static void ReclaimWait()
{
    enum Walk { None, Swim, Other };
    struct Case
    {
        bool waiting, submerged, overPool;
        int32 breathMs;
        Walk walk;
        bool mayKeepWalk, action, launches;
    };
    Case const cases[] = {
        { false, true,  true,   5000, Other, true,  false, false },
        { false, false, false,    -1, Other, true,  false, false },
        { true,  true,  true,  60000, None,  false, false, false },
        { true,  true,  true,   5000, None,  false, true,  true  },
        { true,  true,  true,      0, Swim,  true,  true,  false },
        { true,  true,  true,   5000, Other, false, true,  true  },
        { true,  false, true,  25000, Swim,  true,  true,  false },
        { true,  false, true,  25000, Other, false, true,  false },
        { true,  false, true,     -1, Other, false, false, false },
        { true,  false, false,    -1, Other, false, false, false },
    };
    gRunSwimOn = false;
    int row = 0;
    for (Case const& test : cases)
    {
        ++row;
        Player bot;
        PlayerbotAI ai(&bot);
        ai.waiting = test.waiting;
        bot.overPool = test.overPool;
        if (test.walk == Swim) // the rule's own order, started by the next movement update
        {
            bot.underWater = true;
            bot.breathMs = 5000;
            CHECK(ai::SurfaceForBreath(&ai, &bot), "swim ordered, row " << row);
            bot.motion.Update();
        }
        bot.underWater = test.submerged;
        bot.breathMs = test.breathMs;
        if (test.walk == Other)
            bot.motion.Foreign();
        if (test.walk != Swim && test.overPool && !test.submerged)
            ai.reclaimBreath_.surfaceSinceMs = gNowMs;
        int const movesBefore = bot.motion.moves;
        CHECK(ai.CanMove(false, ai.CurrentReclaimWalkPurpose()) == test.mayKeepWalk, "keep walk, row " << row);
        CHECK(ai::SurfaceForBreath(&ai, &bot) == test.action, "action result, row " << row);
        CHECK(bot.motion.moves - movesBefore == test.launches, "new launch, row " << row);
        if (test.launches)
        {
            bot.motion.Update();
            CHECK(ai.CurrentReclaimWalkPurpose() == PlayerbotAI::MovePurpose::Breath, "ordered swim known, row " << row);
        }
        if (test.waiting && test.overPool && test.action)
            CHECK(ai::SurfacingForBreath(&ai), "watch remains active until full");
        ai.waiting = false; // A player's order clears the wait before dispatch.
        CHECK(!ai::SurfacingForBreath(&ai), "a player's order ends the reclaim watch");
    }
    Player bot;
    bot.breathMs = 0;
    PlayerbotAI ai(&bot);
    ai.waiting = ai.blocked = true;
    CHECK(!ai::SurfaceForBreath(&ai, &bot) && !bot.motion.moves, "movement restrictions still block the swim");
    ai.blocked = false;
    ai.runHeld = true;
    CHECK(!ai.CanSurfaceForBreath(), "the reclaim exception does not bypass a run's hold");
    ai.waiting = false;
    CHECK(ai.CanSurfaceForBreath(), "the existing action can still surface during a run's hold");
    ai.waiting = true;
    ai.runHeld = false;
    gExitLatch = true;
    CHECK(!ai::SurfaceForBreath(&ai, &bot) && !bot.motion.moves, "the magma exit keeps its move");
    gExitLatch = false;
    bot.motion.id = 5;
    bot.motion.finalized = false;
    ai.reclaimMagmaWalk_.Note(4, 5, true);
    CHECK(!ai::SurfaceForBreath(&ai, &bot) && !bot.motion.moves, "a known magma exit can outlast its latch");
    gRunSwimOn = true;

    ai::ReclaimEscapeWalk escape;
    escape.Note(3, 3, true);
    CHECK(!escape.Owns(3, true), "no new spline to record");
    escape.Note(3, 4, false);
    CHECK(!escape.Owns(4, true), "a failed launch is not recorded");
    escape.Note(3, 4, true);
    CHECK(escape.Owns(4, true) && !escape.Owns(4, false) && !escape.Owns(5, true), "only the live escape spline");
}

// A bot that goes up for air from the player's swim track remembers the place, to dive back to it. So does one who waits
// beside the player or fights; after a fight the recorded leg is dropped.
static void RemembersTheSwimTrackPlace()
{
    enum { ON_TRACK, WAITING, FIGHTING };
    for (int state : { ON_TRACK, WAITING, FIGHTING })
    {
        gPlayerLedDungeon = true;
        Player bot;
        bot.breathMs = 5000;
        bot.motion.id = 7;
        PlayerbotAI ai(&bot);
        ai.context.followTarget.target = &bot;
        ai.playerSwimTrail.swimOnTrail = state != WAITING;
        if (state != WAITING)
        {
            ai.playerSwimTrail.swimSpline = bot.motion.id - (state == FIGHTING ? 1 : 0);
            ai.playerSwimTrail.swimWaypoint = 0;
        }
        CHECK(ai::SurfaceForBreath(&ai, &bot), "low breath: surfacing");
        CHECK(ai.playerSwimTrail.breathReturn.has_value(), "the place is remembered, state " << state);
        CHECK(ai.playerSwimTrail.swimWaypoint.has_value() == (state == ON_TRACK), "recorded leg, state " << state);
        if (ai.playerSwimTrail.breathReturn)
            CHECK(ai.playerSwimTrail.breathReturn->x == 1.0f &&
                ai.playerSwimTrail.breathReturn->y == 2.0f &&
                ai.playerSwimTrail.breathReturn->z == -9.0f, "the takeoff place is kept");
    }
    gPlayerLedDungeon = false;
}

int main()
{
    SurfacesAndComesBack();
    SurfacingUsesTheMapOrRisesEightYards();
    StaleFlagIsDropped();
    SwimGoesOnAfterItsSplineStarts();
    ReclaimWait();
    RemembersTheSwimTrackPlace();
    return failed ? 1 : 0;
}
"""


def server_update():
    """The real UpdateAI lines from the force stop to the breath watch, as a member of the stand-in."""
    update = func(AI, "void PlayerbotAI::UpdateAI(uint32 elapsed, bool minimal)")
    lines = update.split("// force stop if moving but should not", 1)[1].split("// land after knockback/jump", 1)[0]
    return "void PlayerbotAI::ServerUpdate()\n{\n    //" + lines + "}"


def build_source():
    """The stand-ins, the real functions and the cases as one translation unit."""
    real = "\n\n".join([
        "namespace TortoiseBots::swim {\n" + func(SWIM_STATE, "float BreathSurfaceZ(") + "\n}",
        func(AI, "PlayerbotAI::MovePurpose PlayerbotAI::CurrentReclaimWalkPurpose()"),
        func(AI, "bool PlayerbotAI::CanSurfaceForBreath()"),
        func(ACTIONS, "bool ai::SurfacingForBreath(PlayerbotAI* ai)"),
        func(ACTIONS, "bool ai::SurfaceForBreath(PlayerbotAI* ai, Player* bot)"),
        server_update(),
    ])
    # Inside the namespace, as in the source file (`using namespace ai` there).
    return WORLD + "\nusing namespace ai;\n" + real + "\n" + CASES


class BreathSurfacingAction(unittest.TestCase):
    def test_reclaim_swim_uses_the_same_movement_gate(self):
        update = func(AI, "void PlayerbotAI::UpdateAI(uint32 elapsed, bool minimal)").split("// force stop", 1)[1]
        update = update.split("// land after knockback/jump", 1)[0]
        self.assertIn("CanMove(false, CurrentReclaimWalkPurpose())", update)
        self.assertIn("SurfaceForBreath(this, bot)", update)
        current = func(AI, "PlayerbotAI::MovePurpose PlayerbotAI::CurrentReclaimWalkPurpose()")
        self.assertIn("reclaimBreath_.OwnsSwim(end.x, end.y, end.z)", current)
        watch = func(ACTIONS, "bool ai::SurfaceForBreath(PlayerbotAI* ai, Player* bot)")
        self.assertIn("reclaim->OwnsSwim(end.x, end.y, end.z)", watch)
        self.assertIn("reclaim->OrderSwim(bot->GetPositionX(), bot->GetPositionY(), surfaceZ)", watch)
        self.assertIn("MovePurpose::Breath", current)
        action = ACTION_HEADER.read_text().split("class SurfaceForBreathAction", 1)[1].split("\n    };", 1)[0]
        self.assertIn("ai->CanSurfaceForBreath()", action)
        allowed = func(AI, "bool PlayerbotAI::CanSurfaceForBreath()")
        self.assertIn("reclaimHeld = PartyReclaimHeld()", allowed)
        self.assertIn("CanMove(!reclaimHeld, MovePurpose::Breath)", allowed)
        gate = func(AI, "bool PlayerbotAI::CanMove(bool ignoreReturnHold, MovePurpose purpose)")
        self.assertLess(gate.index("purpose != MovePurpose::Breath"), gate.index("ReturnHeld()"))

    def test_surfacing(self):
        if shutil.which("g++") is None:
            raise unittest.SkipTest("no g++")
        with tempfile.TemporaryDirectory() as tmp:
            source = Path(tmp) / "breath_surfacing.cpp"
            binary = Path(tmp) / "breath_surfacing"
            source.write_text(build_source(), encoding="utf-8")
            built = subprocess.run(["g++", "-std=c++17", "-O0", "-I", str(ROOT), str(source), "-o", str(binary)],
                                   capture_output=True, text=True, timeout=120)
            self.assertEqual(built.returncode, 0, "compile failed:\n" + built.stderr[:6000])
            ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)


if __name__ == "__main__":
    unittest.main()
