#!/usr/bin/env python3
"""A plain ranged pull stops a walking tank for his shot, only where asked (kPlanFlagPullShotStop on the run's pull row,
or TortoiseBots.Run.PullShotStop). The real PullAction::isPossible and Execute, compiled with stand-in types.

Run (needs g++): python3 -m unittest tools/test_pull_shot_stop.py
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]

STUBS = r'''
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using uint8 = std::uint8_t; using uint32 = std::uint32_t;
enum SpellCastResult { SPELL_CAST_OK, SPELL_FAILED_MOVING, SPELL_FAILED_NO_AMMO, SPELL_FAILED_SILENCED, SPELL_FAILED_LINE_OF_SIGHT };
enum { LINEOFSIGHT_ALL_CHECKS = 1, SPELL_AURA_MOD_SILENCE = 27, UNIT_FLAG_PACIFIED = 1 };

namespace EnumUtils
{
    inline bool IsValid(SpellCastResult) { return true; }
    inline char const* ToConstant(SpellCastResult result)
    {
        switch (result)
        {
            case SPELL_FAILED_MOVING: return "SPELL_FAILED_MOVING";
            case SPELL_FAILED_NO_AMMO: return "SPELL_FAILED_NO_AMMO";
            default: return "other";
        }
    }
}

struct ObjectGuid
{
    int v = 0;
    bool operator==(ObjectGuid const& other) const { return v == other.v; }
};
struct Unit
{
    float distance = 25.0f;
    float GetDistance(struct Player const*) const { return distance; }
    ObjectGuid GetGUID() const { return {}; }
};
struct Group;
struct Player
{
    bool moving = true, sees = true, silenced = false, pacified = false, attackable = true;
    bool inCombat = false, alive = true;
    Group* group = nullptr;
    bool IsInCombat() const { return inCombat; }
    bool IsAlive() const { return alive; }
    bool IsInWorld() const { return true; }
    uint32 GetMapId() const { return 1; }
    Group* GetGroup() const { return group; }
    bool IsWithinLOSInMap(Unit const*, int = 0) const { return sees; }
    bool IsValidAttackTarget(Unit const*) const { return attackable; }
    bool HasAuraType(int) const { return silenced; }
    bool HasUnitFlag(int) const { return pacified; }
    bool IsMounted() const { return false; }
    void SetInFront(Unit const*) {}
    void Attack(Unit*, bool) {}
    void SetSelection(ObjectGuid) {}
    ObjectGuid GetGUID() const { return {}; }
};
struct Group { std::vector<Player*> members; };
struct LiveGroupMembers
{
    Group* group;
    explicit LiveGroupMembers(Group* g) : group(g) {}
    std::vector<Player*>::const_iterator begin() const { return group->members.begin(); }
    std::vector<Player*>::const_iterator end() const { return group->members.end(); }
};
struct ServerFacade { bool isMoving(Player const* bot) const { return bot->moving; } };
static ServerFacade sServerFacade;

struct Event
{
    ObjectGuid ownerGuid;
    Event() = default;
    Event(std::string, std::string, Player* player) : ownerGuid(player ? player->GetGUID() : ObjectGuid{}) {}
    Event(std::string, std::string, ObjectGuid guid) : ownerGuid(guid) {}
    std::string getSource() const { return "pull"; }
    Player* GetOwner() const { return nullptr; }
    ObjectGuid GetOwnerGuid() const { return ownerGuid; }
};
template <class T> struct Value { void Set(T const&) {} void Reset() {} };
struct AiObjectContext
{
    template <class T> Value<T>* GetValue(char const*, char const* = "") { static Value<T> value; return &value; }
};
#define SET_AI_VALUE(type, name, value) (void)(value)

namespace ai { using Event = ::Event; }

enum class PullRangedBlocker { None, NoAmmo, TooClose };
enum class DeadZonePull { None, Here };
struct PlayerbotAI;
struct PullStrategy
{
    Unit* target = nullptr;
    Player* bot = nullptr;
    PullRangedBlocker blocker = PullRangedBlocker::None;
    bool stationary = false, playerOrdered = false, cast = false;
    int stops = 0;
    static PullStrategy* Get(PlayerbotAI* ai);
    Unit* GetTarget() const { return target; }
    bool IsCommandStationary() const { return stationary; }
    bool StationaryShotBlocked(Unit*) const { return false; }
    void CancelStationaryPull() {}
    void OnPullEnded() {}
    bool IsPullPlayerOrdered() const { return playerOrdered; }
    bool HasPullActionCast() const { return cast; }
    void NotePullActionCast() { cast = true; }
    uint32 GetPullActionCastAgeMs() const { return 0; }
    void OnPullActionCompleted() {}
    bool IsCommandPullback() const { return false; }
    void NotePullApproach(float, bool) {}
    void RequestPull(Unit*, bool) {}
    float GetRange() const { return 30.0f; }
    PullRangedBlocker GetRangedBlocker(float = -1.0f) const { return blocker; }
    DeadZonePull GetDeadZonePull(Unit*) const { return DeadZonePull::None; }
    // As the real one: a blocked shot is a body pull.
    std::string GetPullActionName() const { return blocker == PullRangedBlocker::None ? "shoot" : "reach pull"; }
    std::string GetSpellName() const { return blocker == PullRangedBlocker::None ? "shoot bow" : ""; }
    uint32 GetPullShotStops() const { return uint32(stops); }
    bool stopped = false;
    void NotePullShotStop() { ++stops; stopped = true; }
    void ResetPullShotStops() { stops = 0; }
    bool WasPullShotStopped() const { return stopped; }
};

struct PlayerbotAI
{
    Player* bot = nullptr;
    PullStrategy strategy;
    AiObjectContext context;
    SpellCastResult refusal = SPELL_CAST_OK;    // what the core says once the bot stands
    SpellCastResult lastCastCheckFail = SPELL_CAST_OK;
    std::string pullRefusal;
    int stopped = 0, shots = 0, reaches = 0;
    ObjectGuid lastReachOwner;
    bool CanCastSpell(std::string, Unit*, uint8, void*, bool, bool = false, bool = false, SpellCastResult* result = nullptr)
    {
        // A cast-time shot is refused first of all while the bot walks.
        SpellCastResult const now = bot->moving ? SPELL_FAILED_MOVING : refusal;
        if (result)
            *result = now;
        else if (now != SPELL_CAST_OK)
            NoteCastCheckFail(now);
        return now == SPELL_CAST_OK;
    }
    SpellCastResult GetLastCastCheckFail() const { return lastCastCheckFail; }
    void ClearLastCastCheckFail() { lastCastCheckFail = SPELL_CAST_OK; }
    void NoteCastCheckFail(SpellCastResult result) { lastCastCheckFail = result; }
    void StopMoving() { ++stopped; bot->moving = false; }
    bool DoSpecificAction(std::string const& name, Event& event, bool)
    {
        if (name == "reach pull")
        {
            ++reaches;
            lastReachOwner = event.GetOwnerGuid();
        }
        else
            ++shots;
        return true;
    }
    AiObjectContext* GetAiObjectContext() { return &context; }
    void Unmount() {}
};
PullStrategy* PullStrategy::Get(PlayerbotAI* ai) { return &ai->strategy; }

static bool g_rowFlag = false;
namespace TortoiseBots
{
struct RunTraceService
{
    static RunTraceService& Instance() { static RunTraceService trace; return trace; }
    bool active = true;
    bool Active() const { return active; }
    void NoteBotEvent(PlayerbotAI* ai, std::string const&, std::string const& reason, std::string const&)
    {
        ai->pullRefusal = reason;
    }
};
namespace run
{
inline bool AvoidHeldTarget(Player*, Unit*) { return false; }
inline bool BotRunPullShotStop(Player*) { return g_rowFlag; }
inline bool CloseRunPull(Player*, Unit const*) { return false; }
inline bool ActiveRunPull(PlayerbotAI*) { return false; }
inline bool WaitWalkerStillVetted(Player*, Unit*) { return true; }
}
namespace DungeonRun
{
struct RunTuning { bool pullShotStop = false; };
inline RunTuning& Tuning() { static RunTuning tuning; return tuning; }
}
namespace BotCommands { inline bool IsInCommandedGroup(Player*) { return false; } }
}
constexpr uint32 kPullShotWaitMs = 4000;
static void RestampPullParty(Player*, uint32, bool, bool) {}
static bool g_engaged = false;
static bool PullTargetEngaged(Unit*, Player*) { return g_engaged; }
static bool PatchwerkSoakersReadyForPull(PlayerbotAI*) { return true; }

struct PullAction
{
    PlayerbotAI* ai;
    Player* bot;
    bool Execute(Event& event);
    bool isPossible();
    void InitPullAction() {}
    Unit* GetTarget() { return ai->strategy.target; }
};
'''

MAIN = r'''
static int failed = 0;
#define CHECK(name, cond) do { if (!(cond)) { std::printf("FAIL %s\n", name); ++failed; } } while (0)

struct Scene
{
    Player bot;
    Unit mob;
    PlayerbotAI ai;
    PullAction action;
    Player friendly;
    Group party;
    void friendInFight()
    {
        friendly.inCombat = true;
        party.members = { &bot, &friendly };
        bot.group = &party;
    }
    Scene()
    {
        ai.bot = &bot;
        ai.strategy.bot = &bot;
        ai.strategy.target = &mob;
        action.ai = &ai;
        action.bot = &bot;
    }
    // One engine turn: the action runs only when it is possible; "walks on" is what the engine does otherwise.
    bool Tick()
    {
        Event event;
        return action.isPossible() && action.Execute(event);
    }
};

// What a walking tank gets in one turn and the next, as a short string.
static std::string Turns(Scene& s)
{
    std::string out;
    for (int turn = 0; turn < 2; ++turn)
    {
        bool const possible = s.action.isPossible();
        Event event;
        bool const done = possible && s.action.Execute(event);
        out += std::to_string(possible) + std::to_string(done) + std::to_string(s.ai.stopped) +
            std::to_string(s.ai.shots) + std::to_string(s.ai.reaches) + " ";
    }
    return out;
}

static void Asked(bool row, bool key)
{
    g_rowFlag = row;
    TortoiseBots::DungeonRun::Tuning().pullShotStop = key;
}

int main()
{
    {
        Asked(true, false);
        Scene s;
        CHECK("flagged row: possible while walking", s.action.isPossible());
        CHECK("flagged row: the turn is used to stop", s.Tick() && s.ai.stopped == 1 && s.ai.shots == 0);
        CHECK("flagged row: the next turn shoots", s.Tick() && s.ai.shots == 1 && s.ai.stopped == 1);
        CHECK("flagged row: the recovered movement check leaves no refusal", s.ai.pullRefusal.empty());
    }
    {
        Asked(false, true);
        Scene s;
        CHECK("the key alone: stop, then shot", s.Tick() && s.ai.stopped == 1 && s.Tick() && s.ai.shots == 1);
    }
    {
        Asked(false, false);
        Scene s;
        CHECK("unflagged: refused while walking, as before", !s.action.isPossible() && !s.Tick() && s.ai.stopped == 0);
        CHECK("unflagged: the trace names the movement check", s.ai.pullRefusal == "SPELL_FAILED_MOVING");
    }
    {
        Scene s;
        s.bot.moving = false;
        s.ai.refusal = SPELL_FAILED_NO_AMMO;
        s.ai.NoteCastCheckFail(SPELL_FAILED_MOVING);
        CHECK("an older check does not overwrite the reason", !s.Tick() && s.ai.pullRefusal == "SPELL_FAILED_NO_AMMO");
        auto& trace = TortoiseBots::RunTraceService::Instance();
        trace.active = false;
        s.ai.pullRefusal.clear();
        CHECK("an inactive trace records nothing", !s.Tick() && s.ai.pullRefusal.empty());
        trace.active = true;
    }
    {
        Scene s;
        s.mob.distance = 31.0f;
        ObjectGuid const sender{42};
        Event order("pull", "", sender);
        s.action.Execute(order);
        CHECK("the approach carries the sender GUID", s.ai.reaches == 1 && s.ai.lastReachOwner == sender);
    }

    // With the flag, every other refusal is what it is without it.
    struct Case { char const* name; void (*set)(Scene&); };
    Case const cases[] = {
        { "no ammunition", [](Scene& s) { s.ai.strategy.blocker = PullRangedBlocker::NoAmmo; } },
        { "too close", [](Scene& s) { s.ai.strategy.blocker = PullRangedBlocker::TooClose; } },
        { "silenced", [](Scene& s) { s.bot.silenced = true; s.ai.refusal = SPELL_FAILED_SILENCED; } },
        { "pacified", [](Scene& s) { s.bot.pacified = true; s.ai.refusal = SPELL_FAILED_SILENCED; } },
        { "no sight", [](Scene& s) { s.bot.sees = false; } },
        { "out of range", [](Scene& s) { s.mob.distance = 31.0f; } },
        { "not attackable", [](Scene& s) { s.bot.attackable = false; } },
        { "a player's own pull", [](Scene& s) { s.ai.strategy.playerOrdered = true; } },
        { "a stand pull", [](Scene& s) { s.ai.strategy.stationary = true; } },
        { "the tank in a fight", [](Scene& s) { s.bot.inCombat = true; } },
        { "a party member in a fight", [](Scene& s) { s.friendInFight(); } },
    };
    for (Case const& one : cases)
    {
        Asked(false, false);
        Scene plain;
        one.set(plain);
        std::string const before = Turns(plain);
        Asked(true, true);
        Scene flagged;
        one.set(flagged);
        CHECK(one.name, Turns(flagged) == before);
    }
    {
        // A patrol finds him between the stop and the shot: the idle mob is not shot, that would pull a second pack.
        Asked(true, false);
        Scene s;
        CHECK("plain: one stop", s.Tick() && s.ai.stopped == 1);
        s.bot.inCombat = true;
        CHECK("attacked after the stop: no shot", !s.Tick() && s.ai.shots == 0);
        CHECK("and none on the turn after", !s.Tick() && s.ai.shots == 0 && s.ai.stopped == 1);
        s.bot.inCombat = false;
        CHECK("the fight over: the pending pull shoots once", s.Tick() && s.ai.shots == 1 && s.ai.stopped == 1);
    }
    {
        Asked(true, false);
        Scene s;
        s.Tick();
        s.friendInFight();
        CHECK("a party member attacked after the stop: no shot", !s.Tick() && s.ai.shots == 0);
        CHECK("the trace names the party check", s.ai.pullRefusal == "party-in-combat");
    }
    {
        // The fight is the pulled mob itself: shooting it pulls nothing more.
        Asked(true, false);
        Scene s;
        s.Tick();
        s.bot.inCombat = true;
        g_engaged = true;
        CHECK("the target came: the shot goes out", s.Tick() && s.ai.shots == 1);
        g_engaged = false;
    }
    {
        // A fight gives the stops back to the pull.
        Asked(true, false);
        Scene s;
        s.Tick();
        s.bot.inCombat = true;
        s.bot.moving = true;
        s.Tick();
        CHECK("in a fight he walks as without the flag, and the count starts over", s.ai.stopped == 1 && s.ai.strategy.stops == 0);
    }
    {
        // A refusal only the standing cast finds: the stop is tried a few times, then the walk goes on as before.
        Asked(true, false);
        Scene s;
        s.ai.refusal = SPELL_FAILED_NO_AMMO;
        for (int turn = 0; turn < 10; ++turn)
        {
            s.bot.moving = true;
            s.Tick();
        }
        CHECK("a hidden refusal cannot hold him for good", s.ai.stopped == 3 && !s.action.isPossible());
    }
    return failed ? 1 : 0;
}
'''


def body(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}", start) + 2]


def source():
    actions = (ROOT / "ai/playerbot/strategy/actions/PullActions.cpp").read_text()
    extra = "".join(body(actions, helper) + "\n"
                    for helper in ("bool PartyInCombat(", "bool PullShotStopReady(", "bool RefusePull(")
                    if helper in actions)
    return (STUBS + extra + body(actions, "bool PullAction::Execute(Event& event)") + "\n" +
            body(actions, "bool PullAction::isPossible()") + "\n" + MAIN)


class PullShotStop(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "no g++")
    def test_stop_then_shot(self):
        with tempfile.TemporaryDirectory() as temp:
            cpp, exe = pathlib.Path(temp) / "t.cpp", pathlib.Path(temp) / "t"
            cpp.write_text(source())
            subprocess.run(["g++", "-std=c++17", str(cpp), "-o", str(exe)], check=True)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout)

    def test_hooks(self):
        hook = body((ROOT / "forever/src/host/run/TbRun.cpp").read_text(), "bool BotRunPullShotStop(Player* bot)")
        for needed in ("State::Running", "PlanStepKind::Pull", "kPlanFlagPullShotStop"):
            self.assertIn(needed, hook)
        strategy = (ROOT / "ai/playerbot/strategy/generic/PullStrategy.cpp").read_text()
        self.assertIn("pullShotStops = 0;", body(strategy, "void PullStrategy::RequestPull("))

    def test_refusal_trace_uses_the_current_check(self):
        actions = (ROOT / "ai/playerbot/strategy/actions/PullActions.cpp").read_text()
        possible = body(actions, "bool PullAction::isPossible()")
        self.assertRegex(possible,
                         r'if \(!PullTargetEngaged\(target, bot\)\)\s+return RefusePull\(ai, "party-in-combat"\);')
        self.assertLess(possible.index("ClearLastCastCheckFail()"), possible.index("CanCastSpell("))
        self.assertLess(possible.index("GetLastCastCheckFail();", possible.index("CanCastSpell(")),
                        possible.index("PullShotStopReady("))
        self.assertIn("ai->NoteCastCheckFail(previous);", possible)
        self.assertRegex(possible, r"retry == SPELL_FAILED_MOVING\)\s+return true;\s+return RefusePull")
        self.assertIn("EnumUtils::ToConstant(result)", possible)

    def test_refusal_trace_records_one_reason_only_when_active(self):
        actions = (ROOT / "ai/playerbot/strategy/actions/PullActions.cpp").read_text()
        self.assertIn("bool RefusePull(", actions)
        refusal = body(actions, "bool RefusePull(")
        self.assertRegex(refusal, r'if \(trace.Active\(\)\)\s+trace.NoteBotEvent\(ai, "pull_refused", reason, \{\}\);')
        trace = (ROOT / "runtime/RunTrace.cpp").read_text()
        event = body(trace, "void RunTraceSession::NoteBotEvent(")
        self.assertIn('eventName == "pull_refused"', event)
        self.assertIn('!pullRefused && eventName != "rogue_strike_refused"', event)
        self.assertIn('if (pullRefused || targetReselect || meshHole || eventName == "rogue_strike_refused")', event)
        self.assertIn("e.s = info1;", event)


if __name__ == "__main__":
    unittest.main()
