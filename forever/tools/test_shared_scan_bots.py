#!/usr/bin/env python3
"""AiPlayerbot.SharedEnemyScan with several lists and bots in one tick, through the real functions.

The bodies of PossibleTargetsValue (Calculate, SharedUnits, NoteCopy, Refresh), the value cache's own Refresh, and
PlayerbotAI's NewEnemyScanRead and NoteTeleportAcked are cut out of the sources and compiled against small stand-ins for
the world, with the real SharedEnemyScanPolicy.h. The grid visit is the stand-in that counts searches.

The stored scan is one bot's own: its lists share it, no other bot reads it. (That the store is a member of PlayerbotAI,
and so one per bot, is not something these stand-ins can prove.)
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TARGETS = ROOT / "ai/playerbot/strategy/values/PossibleTargetsValue.cpp"
ACTIVITY = ROOT / "ai/playerbot/PlayerbotAIActivity.cpp"
PLAYERBOT = ROOT / "ai/playerbot/PlayerbotAI.cpp"
VALUE = ROOT / "ai/playerbot/strategy/Value.h"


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
#include "ai/playerbot/SharedEnemyScanPolicy.h"
#include "ai/playerbot/policy/move/OwnerShorePolicy.h"
#include "ai/playerbot/PlayerSwimFollowPolicy.h"
#include "ai/playerbot/policy/death/PartyRaisePolicy.h"
#include "ai/playerbot/strategy/ValueRefreshPolicy.h"
#include "ai/playerbot/policy/combat/StandPullLeashPolicy.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <list>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

using namespace ai;
using uint32 = std::uint32_t;

static uint32 gNowMs = 100000;
static std::time_t FakeTime() { return static_cast<std::time_t>(gNowMs / 1000); }
namespace WorldTimer
{
    static uint32 getMSTime() { return gNowMs; }
    static uint32 getMSTimeDiff(uint32 from, uint32 to) { return to - from; }
}

struct ObjectGuid
{
    uint32 low = 0;
    uint32 GetCounter() const { return low; }
    bool operator==(ObjectGuid const& o) const { return low == o.low; }
};

struct Unit
{
    uint32 id, map, instance;
    float x;
    bool alive = true;
    ObjectGuid GetGUID() const { return ObjectGuid{ id }; }
    bool IsInWorld() const { return true; }
    bool InSamePhase(int const&) const { return true; }
};

static std::vector<Unit*> gWorld;

struct Player
{
    uint32 guid, map, instance;
    float x = 0.0f;
    bool teleporting = false;
    bool IsInWorld() const { return true; }
    bool IsBeingTeleported() const { return teleporting; }
    bool IsAlive() const { return true; }
    uint32 GetMapId() const { return map; }
    uint32 GetInstanceId() const { return instance; }
    ObjectGuid GetGUID() const { return ObjectGuid{ guid }; }
    int GetPhaseShift() const { return 0; }
};

namespace MaNGOS
{
    struct AnyUnfriendlyUnitInObjectRangeCheck
    {
        Player* at;
        float range;
        AnyUnfriendlyUnitInObjectRangeCheck(Player* at, Player*, float range) : at(at), range(range) {}
        bool operator()(Unit* u) const
        {
            return u->alive && u->map == at->map && u->instance == at->instance && std::fabs(u->x - at->x) <= range;
        }
    };
}

struct Config
{
    bool sharedEnemyScan = true;
    bool perfMonEnabled = false;
    bool reactionMetrics = false;
    float sightDistance = 60.0f;
} sPlayerbotAIConfig;

struct PlayerbotAI
{
    struct EnemyScanStore
    {
        ai::EnemyScanStamp stamp;
        std::vector<ObjectGuid> guids;
    };

    Player* bot;
    bool fighting = false;
    uint32 aiUpdateTick = 1;
    uint32 m_enemyScanFullRateUpdate = UINT32_MAX;
    std::uint64_t transitionGeneration = 0;
    std::optional<int> deferredFollow;
    std::optional<int> playerChasePackTick;
    ai::PlayerSwimTrail playerSwimTrail;
    struct { struct { int ground = 0; } trail; } ownerSteps; // the teleport drops the remembered ground track
    ai::OwnerShoreTrail ownerShore;
    EnemyScanStore m_enemyScan;
    std::tuple<std::optional<uint32>, std::vector<ai::StandPullIdlePack>, std::map<ObjectGuid, bool>> openingRead;

    explicit PlayerbotAI(Player* b) : bot(b) {}
    EnemyScanStore& EnemyScan() { return m_enemyScan; }
    ai::EnemyScanRead NewEnemyScanRead(float range);
    void NoteTeleportAcked();
    void NoteReactionHazardTeleport() {}
    bool SpatialScanNeedsFullRate() const { return fighting; }
    bool IsSpatialScanIdle() const { return false; }
    bool ShouldReuseSpatialScan() const { return false; }
    void NoteSpatialScan() {}
    std::uint64_t GetTransitionGeneration() const { return transitionGeneration; }
    Unit* GetUnit(ObjectGuid const& guid) const
    {
        for (Unit* u : gWorld)
            if (u->id == guid.low && u->map == bot->map && u->instance == bot->instance)
                return u;
        return nullptr;
    }
};

struct Qualified
{
    std::string qualifier;
    static int getMultiQualifierInt(std::string const& q, int part, std::string const& sep)
    {
        std::size_t const at = q.find(sep);
        return std::stoi(part == 0 ? q.substr(0, at) : q.substr(at + 1));
    }
};

// The value cache: the real CalculatedValue::Refresh.
struct NearestUnitsValue
{
    virtual ~NearestUnitsValue() {}
    int checkInterval = 2;
    std::time_t lastCheckTime = 0;
    bool keepLegacyRefresh = true;
    std::list<ObjectGuid> value;

    virtual std::list<ObjectGuid> Calculate() = 0;
    void Set(std::list<ObjectGuid> v) { value = v; }
    std::list<ObjectGuid> Get() { Refresh(); return value; }
    std::list<ObjectGuid> LazyGet() { return lastCheckTime ? value : Get(); }
#define time(x) FakeTime()
    CACHE_REFRESH
#undef time
};

static uint32 gSearches = 0;

struct PossibleTargetsValue : NearestUnitsValue, Qualified
{
    PlayerbotAI* ai;
    Player* bot;
    float range = 60.0f;
    ai::EnemyScanCopy copy;
    bool refilter = false;

    PossibleTargetsValue(PlayerbotAI* a, std::string q = "") : ai(a), bot(a->bot) { qualifier = q; copy.dataMs = gNowMs; }
    std::list<ObjectGuid> Calculate() override;
    void SharedUnits(float rangeCheck, std::list<Unit*>& targets);
    void NoteCopy(uint32 dataMs);
    void Refresh() override;
    ai::EnemyScanList ListKind() const { return ai::EnemyScanList::Targets; }
    bool AcceptUnit(Unit*) const { return true; }
    // The grid visit.
    static void FindPossibleTargets(Player* player, std::list<Unit*>& targets, float range)
    {
        ++gSearches;
        MaNGOS::AnyUnfriendlyUnitInObjectRangeCheck check(player, player, range);
        for (Unit* u : gWorld)
            if (check(u))
                targets.push_back(u);
    }
};
"""

CASES = r"""
static int failed = 0;
#define CHECK(x, what) do { if (!(x)) { std::cout << "FAIL line " << __LINE__ << ": " << what << "\n"; ++failed; } } while (0)

static std::vector<uint32> Ids(PossibleTargetsValue& list)
{
    std::vector<uint32> out;
    for (ObjectGuid const& g : list.Get())
        out.push_back(g.low);
    std::sort(out.begin(), out.end());
    return out;
}
using V = std::vector<uint32>;
// "range:1": a ranged list that takes the scan's units unvalidated, so only the scan's filter guards it.
static char const* const kRaw = "60:1";

// Several lists of two bots in one tick: one search a bot, each its own instance's units.
static void OneSearchABot()
{
    Unit one{ 1, 33, 1, 10.0f }, two{ 2, 33, 2, 10.0f };
    gWorld = { &one, &two };
    gSearches = 0;
    Player a{ 101, 33, 1 }, b{ 102, 33, 2 };
    PlayerbotAI aiA(&a), aiB(&b);
    PossibleTargetsValue a1(&aiA), a2(&aiA, kRaw), a3(&aiA), b1(&aiB), b2(&aiB, kRaw);
    CHECK(Ids(a1) == V{ 1 } && Ids(b1) == V{ 2 } && Ids(a2) == V{ 1 } && Ids(b2) == V{ 2 } && Ids(a3) == V{ 1 },
        "each bot lists its own instance");
    CHECK(gSearches == 2, "one search a bot, searched " << gSearches);
    // The same bot in another instance in the same update: the stored scan is not of this place.
    a.instance = 2;
    PossibleTargetsValue moved(&aiA);
    CHECK(Ids(moved) == V{ 2 }, "another instance is searched afresh");
    CHECK(gSearches == 3, "searched " << gSearches);
}

// An enemy dies between two lists of one tick: the second drops it, without a search of its own.
static void DeadEnemyDropped()
{
    Unit one{ 1, 33, 1, 10.0f }, two{ 2, 33, 1, 12.0f };
    gWorld = { &one, &two };
    gSearches = 0;
    Player a{ 101, 33, 1 };
    PlayerbotAI bot(&a);
    PossibleTargetsValue first(&bot, kRaw), second(&bot, kRaw);
    CHECK(Ids(first) == (V{ 1, 2 }), "both alive");
    two.alive = false;
    CHECK(Ids(second) == V{ 1 }, "the dead one is not listed");
    CHECK(gSearches == 1, "filtered from the stored scan, searched " << gSearches);
}

// A new enemy comes: the stored scan of this update does not hold it; the next one in a fight does, and a list that
// still holds the older result takes the newer scan without searching.
static void NewEnemySeenNextUpdate()
{
    Unit one{ 1, 33, 1, 10.0f }, two{ 2, 33, 1, 12.0f };
    gWorld = { &one };
    gSearches = 0;
    Player a{ 101, 33, 1 };
    PlayerbotAI bot(&a);
    bot.fighting = true;
    PossibleTargetsValue first(&bot), second(&bot), third(&bot);
    CHECK(Ids(first) == V{ 1 }, "the first scan");
    gWorld.push_back(&two);
    CHECK(Ids(second) == V{ 1 }, "same update: the stored scan");
    CHECK(gSearches == 1, "searched " << gSearches);
    gNowMs += 100;
    ++bot.aiUpdateTick;
    CHECK(Ids(third) == (V{ 1, 2 }), "the next update in a fight searches again");
    CHECK(Ids(first) == (V{ 1, 2 }), "the older result takes the newer scan");
    CHECK(gSearches == 2, "and searches nothing for it, searched " << gSearches);
}

// A teleport: nothing from before it is served again, not even while nothing can be searched.
static void TeleportThrowsTheScanAway()
{
    Unit one{ 1, 33, 1, 10.0f }, far{ 2, 33, 1, 500.0f };
    gWorld = { &one, &far };
    gSearches = 0;
    Player a{ 101, 33, 1 };
    PlayerbotAI bot(&a);
    PossibleTargetsValue list(&bot);
    CHECK(Ids(list) == V{ 1 }, "before the teleport");
    a.x = 495.0f;
    bot.ownerSteps.trail.ground = 7;
    bot.NoteTeleportAcked();
    CHECK(bot.ownerSteps.trail.ground == 0, "the remembered ground track is gone");
    a.teleporting = true; // the next teleport is already on its way
    gNowMs += 100;
    ++bot.aiUpdateTick;
    CHECK(Ids(list).empty(), "the departure's units are gone");
    a.teleporting = false;
    gNowMs += 100;
    ++bot.aiUpdateTick;
    CHECK(Ids(list) == V{ 2 }, "after landing: the new place");
    CHECK(gSearches == 2, "searched " << gSearches);
}

int main()
{
    OneSearchABot();
    DeadEnemyDropped();
    NewEnemySeenNextUpdate();
    TeleportThrowsTheScanAway();
    return failed ? 1 : 0;
}
"""


def build_source():
    """The stand-ins, the real functions and the cases as one translation unit."""
    world = WORLD.replace("CACHE_REFRESH", func(VALUE, "virtual void Refresh()"))
    real = "\n\n".join([
        "#define time(x) FakeTime()",
        func(ACTIVITY, "ai::EnemyScanRead PlayerbotAI::NewEnemyScanRead(float range)"),
        func(PLAYERBOT, "void PlayerbotAI::NoteTeleportAcked()"),
        func(TARGETS, "std::list<ObjectGuid> PossibleTargetsValue::Calculate()"),
        func(TARGETS, "void PossibleTargetsValue::SharedUnits("),
        func(TARGETS, "void PossibleTargetsValue::NoteCopy("),
        func(TARGETS, "void PossibleTargetsValue::Refresh()"),
        "#undef time",
    ])
    return world + "\n" + real + "\n" + CASES


class SharedScanBots(unittest.TestCase):
    def test_lists_and_bots_in_one_tick(self):
        if shutil.which("g++") is None:
            raise unittest.SkipTest("no g++")
        with tempfile.TemporaryDirectory() as tmp:
            source = Path(tmp) / "shared_scan_bots.cpp"
            binary = Path(tmp) / "shared_scan_bots"
            source.write_text(build_source(), encoding="utf-8")
            built = subprocess.run(["g++", "-std=c++20", "-O0", "-I", str(ROOT), str(source), "-o", str(binary)],
                                   capture_output=True, text=True, timeout=120)
            self.assertEqual(built.returncode, 0, "compile failed:\n" + built.stderr[:6000])
            ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)


if __name__ == "__main__":
    unittest.main()
