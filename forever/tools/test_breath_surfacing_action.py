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
#include "ai/playerbot/policy/move/BotSwimPolicy.h"

#include <cstdint>
#include <iostream>
#include <string>

using uint32 = std::uint32_t;
using int32 = std::int32_t;

static uint32 gNowMs = 100000;
namespace WorldTimer { static uint32 getMSTime() { return gNowMs; } }

enum { BREATH_TIMER = 1, SPELL_AURA_WATER_BREATHING = 82, LIQUID_MAP_NO_WATER = 0, LIQUID_MAP_ABOVE_WATER = 1,
    LIQUID_MAP_UNDER_WATER = 8 };

// The bot as the two functions read it: one pool whose surface is at z 0.
struct MotionMaster
{
    int moves = 0;
    float z = 0.0f;
    void MovePoint(int, float, float, float to, bool) { ++moves; z = to; }
};

struct Player
{
    bool alive = true;
    bool underWater = true;
    bool overPool = true;
    bool waterBreathing = false;
    int32 breathMs = 60000;
    MotionMaster motion;
    bool IsAlive() const { return alive; }
    bool GetTransport() const { return false; }
    bool IsInFlight() const { return false; }
    bool IsFlying() const { return false; }
    uint32 GetMapId() const { return 48; }
    bool IsUnderWater() const { return underWater; }
    int32 GetMirrorTimerLeft(int) const { return breathMs; }
    bool HasAuraType(int) const { return waterBreathing; }
    int GetLiquidStatus() const { return !overPool ? LIQUID_MAP_NO_WATER : underWater ? LIQUID_MAP_UNDER_WATER : LIQUID_MAP_ABOVE_WATER; }
    std::string GetName() const { return "Bot"; }
    float GetPositionX() const { return 1.0f; }
    float GetPositionY() const { return 2.0f; }
    float GetPositionZ() const { return underWater ? -9.0f : -1.0f; }
    MotionMaster* GetMotionMaster() { return &motion; }
};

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

struct Context
{
    LastMovement last;
    Value value{ last };
    template <class T> Value* GetValue(char const*) { return &value; }
};

struct PlayerbotAI
{
    Player* bot;
    Context context;
    explicit PlayerbotAI(Player* b) : bot(b) {}
    Context* GetAiObjectContext() { return &context; }
    Player* GetBot() { return bot; }
};

static struct { void logEvent(PlayerbotAI*, char const*, char const*, std::string const&) {} } sPlayerbotAIConfig;
#define TB_LOG_DETAIL(...) ((void)0)

// The deep-water probe and the bot's own liquid read, as the pool answers them.
static bool gProbeSaysDeep = true;
static bool gLiquidRead = true;

namespace ai
{
    static bool DungeonRunSwimOn(uint32) { return true; }
    static bool DeepWaterUnder(Player*, float& level, float& groundZ)
    {
        level = 0.0f;
        groundZ = -20.0f;
        return gProbeSaysDeep;
    }
    static bool BotLiquidRead(Player*, float& level, float& floorZ, bool& hazard)
    {
        level = 0.0f;
        floorZ = -20.0f;
        hazard = false;
        return gLiquidRead;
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

// Low breath: up to a yard above the surface, held until the timer is full again; then the bot is free.
static void SurfacesAndComesBack()
{
    Player bot;
    PlayerbotAI ai(&bot);
    bot.breathMs = 60000;
    CHECK(!ai::SurfaceForBreath(&ai, &bot) && !bot.motion.moves, "air enough: left alone");
    bot.breathMs = 5000;
    CHECK(ai::SurfaceForBreath(&ai, &bot), "low breath: the watchdog takes the move");
    CHECK(bot.motion.moves == 1 && bot.motion.z == 1.0f, "ordered above the surface, z " << bot.motion.z);
    CHECK(ai::SurfacingForBreath(&ai), "its queued orders wait");
    bot.underWater = false;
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

// The head is under water though the deep-water probe says no: the bot still comes up, by its own liquid read, and well
// above itself when even that gives nothing.
static void SurfacesWhereTheProbeSaysShallow()
{
    gProbeSaysDeep = false;
    for (bool read : { true, false })
    {
        gLiquidRead = read;
        Player bot;
        bot.breathMs = 5000;
        PlayerbotAI ai(&bot);
        CHECK(ai::SurfaceForBreath(&ai, &bot), "under water with low breath");
        CHECK(bot.motion.z == (read ? 1.0f : -1.0f), "target z " << bot.motion.z);
    }
    gProbeSaysDeep = true;
    gLiquidRead = true;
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

int main()
{
    SurfacesAndComesBack();
    SurfacesWhereTheProbeSaysShallow();
    StaleFlagIsDropped();
    return failed ? 1 : 0;
}
"""


def build_source():
    """The stand-ins, the real functions and the cases as one translation unit."""
    real = "\n\n".join([
        func(ACTIONS, "bool ai::SurfacingForBreath(PlayerbotAI* ai)"),
        func(ACTIONS, "bool ai::SurfaceForBreath(PlayerbotAI* ai, Player* bot)"),
    ])
    # Inside the namespace, as in the source file (`using namespace ai` there).
    return WORLD + "\nusing namespace ai;\n" + real + "\n" + CASES


class BreathSurfacingAction(unittest.TestCase):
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
