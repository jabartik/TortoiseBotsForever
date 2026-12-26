#!/usr/bin/env python3
"""What an order, or a stored value, that cannot be used leaves behind (TBF #1319).

PlayerbotAI::ResetStrategies, Engine::ProcessTriggers, Engine::CanExecuteAction and SetValueAction::Execute are compiled as they stand in the source
against small stand-ins:
- stored values that cannot be read: the rebuild goes on, with working triggers and the default movement mode;
- a trigger that fails: an order held by a later trigger runs at the next tick;
- `set value`: a number is checked before it is narrowed, so -1 stays "random" and too large a number is refused;
- a check of an action that fails: the order mark is taken back, the node is freed and the next order runs
  (Engine.cpp's NodeCheck with Engine::CanExecuteAction, and in the shape the queue walk uses it).

Compiles with g++ (run it where C++ is built).

Run: python3 -m unittest forever/tools/test_order_recovery.py
"""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text().replace("\r\n", "\n")


def function(source, signature, indent=""):
    at = source.index(signature)
    end = source.index("\n" + indent + "}\n", at)
    return source[at:end] + "\n" + indent + "}\n"


HEAD = r'''
#include <cassert>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <list>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
using int8 = std::int8_t;
using int32 = std::int32_t;
using uint8 = std::uint8_t;
using uint32 = std::uint32_t;
'''

REBUILD = r'''
#include "runtime/policy/OrderGuardPolicy.h"
enum class BotState : uint8 { BOT_STATE_COMBAT, BOT_STATE_NON_COMBAT, BOT_STATE_DEAD, BOT_STATE_REACTION, BOT_STATE_ALL };
struct Engine
{
    bool initMode = false;
    std::set<std::string> strategies;
    std::size_t activeTriggers = 0;
    void removeAllStrategies() { strategies.clear(); activeTriggers = 0; }
    void addStrategy(std::string const& name) { strategies.insert(name); }
    bool HasStrategy(std::string const& name) { return strategies.count(name) != 0; }
    void Init() { activeTriggers = strategies.size(); }
};
struct Player
{
    std::string name = "Bot";
    std::string const& GetName() const { return name; }
    bool InBattleground() const { return false; }
};
struct PlayerbotAI;
struct AiFactory
{
    static void AddDefaultCombatStrategies(Player*, PlayerbotAI*, Engine* e) { e->addStrategy("default"); }
    static void AddDefaultNonCombatStrategies(Player*, PlayerbotAI*, Engine* e) { e->addStrategy("default"); }
    static void AddDefaultDeadStrategies(Player*, PlayerbotAI*, Engine* e) { e->addStrategy("default"); }
    static void AddDefaultReactionStrategies(Player*, PlayerbotAI*, Engine* e) { e->addStrategy("default"); }
};
static bool unreadable = true;
struct Store { void Load(PlayerbotAI*) { if (unreadable) throw std::invalid_argument("stoi"); } } sPlayerbotDbStore;
static std::vector<std::string> logged;
struct Log
{
    void outBasic(char const*, ...) {}
    void outError(char const* format, ...)
    {
        char line[512];
        va_list args;
        va_start(args, format);
        std::vsnprintf(line, sizeof(line), format, args);
        va_end(args);
        logged.emplace_back(line);
    }
} sLog;
namespace ai
{
bool NeedsDefaultMovementMode(bool battleground, bool master, bool mode) { return !battleground && master && !mode; }
}
struct PlayerbotAI
{
    Player* bot = nullptr;
    Engine own[4];
    Engine* engines[4] = { &own[0], &own[1], &own[2], &own[3] };
    Engine* reactionEngine = &own[3];
    uint8 m_forcedRole = 1;
    std::string movement;
    int released = 0;
    void CloseCastEvents() {}
    bool HasPullWindow() { return false; }
    void EndPullWindow(char const*) {}
    void DropSightHold() {}
    bool HasPlayerRelation() { return true; }
    bool HasActivePlayerMaster() { return true; }
    bool HasActiveMovementStrategy() { return !movement.empty(); }
    std::string GetDefaultMovementStrategy() { return "follow"; }
    void SetMovementStrategy(std::string const& mode) { movement = mode; }
    void ReleasePullHold() { ++released; }
    void ResetStrategies(bool autoLoad);
};
'''

REBUILD_MAIN = r'''
int main()
{
    Player bot;
    PlayerbotAI ai;
    ai.bot = &bot;
    ai.ResetStrategies(true);                       // does not throw
    for (Engine* engine : ai.engines)
        assert(!engine->initMode && engine->activeTriggers > 0);
    assert(ai.movement == "follow");
    assert(ai.own[0].HasStrategy("tank"));          // the forced role still counts
    assert(ai.released == 1);
    assert(logged.size() == 1 && logged[0].find("Bot") != std::string::npos && logged[0].find("stoi") != std::string::npos);

    unreadable = false;                             // a good load: nothing more is done or said
    ai.ResetStrategies(true);
    assert(logged.size() == 1 && ai.released == 1);
    return 0;
}
'''

TRIGGERS = r'''
#include <chrono>
#include <iterator>
#include "runtime/policy/OrderGuardPolicy.h"
namespace turncost { using Clock = std::chrono::steady_clock; }
namespace TortoiseBots { namespace perfguard {
bool Recording() { return false; }
void Work(char const*, char const*, char const*, int, uint32) {}
} }
namespace WorldTimer { uint32 getMSTime() { return 1; } }
namespace ai { bool ForceRebuffPending(uint32, uint32) { return false; } }
struct Event
{
    std::string source;
    bool operator!() const { return source.empty(); }
    std::string const& getSource() const { return source; }
};
struct NextAction {};
struct Trigger
{
    std::string name;
    bool triggered = false;
    bool Check_fails = false;
    bool IsAlreadyTriggered() { return triggered; }
    bool needCheck() { return true; }
    std::string getName() { return name; }
    std::string const& TurnCostName() const { return name; }
    Event Check()
    {
        if (Check_fails)
            throw std::out_of_range("unusable");
        return triggered ? Event{ name } : Event{};
    }
    bool IsBuffTrigger() const { return false; }
    bool IsDebuffTrigger() const { return false; }
    bool IsExternalEvent() const { return true; }
    void Reset() { triggered = false; }
};
struct TriggerNode
{
    Trigger* trigger;
    Trigger* getTrigger() { return trigger; }
    void setTrigger(Trigger* t) { trigger = t; }
    bool isMissing(uint32) const { return false; }
    void setMissing(uint32) {}
    std::string getName() { return trigger->name; }
    float getFirstRelevance() { return 1.0f; }
    NextAction** getHandlers() { return nullptr; }
};
struct Value
{
    int32 Get() { return 0; }
    void Set(bool) {}
};
struct Counts
{
    uint32 triggers = 0, triggerHits = 0;
    void NoteTrigger(std::string const&, turncost::Clock::duration) {}
};
struct TurnCostLog { bool sampleTriggers; Counts counts; };
struct Context
{
    Value value;
    TurnCostLog* TurnCost() { return nullptr; }
    uint32 TriggerContextGeneration() { return 0; }
    Trigger* GetTrigger(std::string const&) { return nullptr; }
    template <class T> Value* GetValue(char const*, char const*) { return &value; }
};
struct Player { bool IsInCombat() { return false; } };
struct PlayerbotAI { Player bot; Player* GetBot() { return &bot; } };
struct Queue { int Size() { return 0; } };
struct Engine
{
    Context* aiObjectContext;
    PlayerbotAI* ai;
    Queue queue;
    uint32 triggerCheckCount = 0;
    std::list<TriggerNode*> triggers;
    std::vector<std::string> pushed;
    void MultiplyAndPush(NextAction**, float, bool, Event const& event, char const*, Trigger*) { pushed.push_back(event.source); }
    void LogAction(char const*, ...) {}
    void ProcessTriggers(bool minimal);
};
'''

TRIGGERS_MAIN = r'''
static bool tick(Engine& engine)
{
    try { engine.ProcessTriggers(false); }
    catch (std::exception const&) { return false; }
    return true;
}

int main()
{
    Context context;
    PlayerbotAI ai;
    Engine engine{ &context, &ai };
    Trigger first{ "first" }, second{ "second" };
    TriggerNode a{ &first }, b{ &second };
    engine.triggers = { &a, &b };

    first.triggered = true;
    first.Check_fails = true;
    second.triggered = true;                        // an order that has already left the chat queue
    assert(!tick(engine));
    assert(!first.triggered && second.triggered);   // the failed one is taken once, the other keeps its order
    assert(engine.pushed.empty());

    first.Check_fails = false;
    assert(tick(engine));
    assert(engine.pushed.size() == 1 && engine.pushed[0] == "second");
    assert(!second.triggered);                      // and it runs once

    first.triggered = true;                         // a failure at the last trigger: all of them were looked at
    second.Check_fails = true;
    second.triggered = true;
    assert(!tick(engine));
    assert(!first.triggered && !second.triggered);
    return 0;
}
'''

VALUES = r'''
#include "ai/playerbot/ChatLinkScan.h"
#include <cctype>
struct Player {};
struct Event
{
    std::string param;
    Player* GetOwner() const { return nullptr; }
    std::string GetParam() const { return param; }
};
enum class PlayerbotSecurityLevel { PLAYERBOT_SECURITY_ALLOW_ALL };
enum class BotTypeNumber { RPG_STYLE_NUMBER };
static std::map<std::string, int32> saved;
#define SET_AI_VALUE2(type, name, qualifier, value) saved[qualifier] = value
static std::vector<std::string> told;
struct PlayerbotAI
{
    void TellPlayer(Player*, std::string const& text, PlayerbotSecurityLevel, bool) { told.push_back(text); }
    uint8 GetGrouperType() { return 2; }
    uint8 GetGuilderType() { return 70; }
    uint32 GetFixedBotNumber(BotTypeNumber, uint32) { return 42; }
};
struct SetValueAction
{
    PlayerbotAI* ai;
    Player master;
    Player* GetMaster() { return &master; }
    bool Execute(Event& event);
};
'''

VALUES_MAIN = r'''
static PlayerbotAI botAi;

static void taken(std::string const& order, std::string const& key, int32 value)
{
    SetValueAction action{ &botAi };
    Event event{ order };
    saved.clear();
    told.clear();
    assert(action.Execute(event));
    assert(saved.count(key) == 1 && saved[key] == value);
    for (std::string const& line : told)
        assert(line.find("Incorrect") == std::string::npos);
}

static void refused(std::string const& order)
{
    SetValueAction action{ &botAi };
    Event event{ order };
    saved.clear();
    told.clear();
    assert(!action.Execute(event));
    assert(saved.empty());
    assert(told.size() == 1 && told[0].find("Incorrect value") == 0);
}

int main()
{
    taken("group size -1", "grouper override", -1);
    taken("group size 0", "grouper override", 0);
    taken("group size 40", "grouper override", 40);
    refused("group size 41");
    refused("group size 255");                       // was read as -1
    refused("group size -2");

    taken("guild size -1", "guilder override", -1);
    assert(told.back() == "Prefered guild size set to 70");
    taken("guild size 0", "guilder override", 0);
    taken("guild size 31", "guilder override", 50);
    taken("guild size 250", "guilder override", 250);
    taken("guild size 0000000000120", "guilder override", 120);
    refused("guild size 251");
    refused("guild size -2");

    taken("rpg style -1", "rpg style override", -1);
    assert(told.back() == "Prefered rpg style set to 42");
    taken("rpg style 0", "rpg style override", 0);
    taken("rpg style 100", "rpg style override", 100);
    refused("rpg style 101");
    refused("rpg style -2");
    return 0;
}
'''

CHECKS = r'''
static int alive = 0;
struct ActionNode
{
    ActionNode() { ++alive; }
    ~ActionNode() { --alive; }
};
struct Action
{
    bool playerOrder = false;
    bool fails = false;
    int runs = 0;
    void SetPlayerOrder(bool order) { playerOrder = order; }
    bool isUseful() { return true; }
    bool isPossible()
    {
        if (fails)
            throw std::out_of_range("unusable");
        return true;
    }
};
'''

CHECKS_ENGINE = r'''
static std::map<std::string, Action> actions;
struct Engine
{
    std::list<std::string> queue;
    ActionNode* CreateActionNode(std::string const&) { return new ActionNode(); }
    Action* InitializeAction(ActionNode*) { return current; }
    Action* current = nullptr;
    bool CanExecuteAction(std::string const& name, bool isUseful, bool isPossible, bool playerOrder);

    // The queue walk's shape: the node is popped, checked and, when it can, run. The order leaves the queue first.
    void Walk()
    {
        while (!queue.empty())
        {
            current = &actions[queue.front()];
            queue.pop_front();
            ActionNode* actionNode = CreateActionNode("");
            NodeCheck check(actionNode);
            check.Mark(current, true);
            bool const useful = current->isUseful();
            check.Unmark();
            check.Mark(current, true);              // still marked when isPossible throws
            if (useful && current->isPossible())
                ++current->runs;
        }
    }
};
'''

CHECKS_MAIN = r'''
int main()
{
    Engine engine;
    actions["broken"].fails = true;

    // "can it do this"
    engine.current = &actions["broken"];
    bool threw = false;
    try { engine.CanExecuteAction("broken", true, true, true); }
    catch (std::exception const&) { threw = true; }
    assert(threw && !actions["broken"].playerOrder && alive == 0);
    engine.current = &actions["good"];
    assert(engine.CanExecuteAction("good", true, true, true));
    assert(!actions["good"].playerOrder && alive == 0);

    // the queue
    engine.queue = { "broken", "good" };
    threw = false;
    try { engine.Walk(); }
    catch (std::exception const&) { threw = true; }
    assert(threw && !actions["broken"].playerOrder && alive == 0);
    engine.Walk();
    assert(actions["good"].runs == 1 && !actions["good"].playerOrder && alive == 0);
    return 0;
}
'''


@unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
class OrderRecovery(unittest.TestCase):
    def play(self, program):
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = Path(tmp) / "h.cpp", Path(tmp) / "h"
            src.write_text(program)
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), str(src), "-o", str(exe)],
                                   capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)

    def test_stored_values_that_cannot_be_read_leave_a_working_bot(self):
        code = function(read("ai/playerbot/PlayerbotAI.cpp"), "void PlayerbotAI::ResetStrategies(bool autoLoad)\n")
        self.play(HEAD + REBUILD + code + REBUILD_MAIN)

    def test_a_failed_trigger_leaves_the_later_orders(self):
        code = function(read("ai/playerbot/strategy/Engine.cpp"), "void Engine::ProcessTriggers(bool minimal)\n")
        self.play(HEAD + TRIGGERS + code + TRIGGERS_MAIN)

    def test_a_check_that_throws_takes_the_order_mark_back_and_frees_the_node(self):
        engine = read("ai/playerbot/strategy/Engine.cpp")
        at = engine.index("class NodeCheck\n")
        scope = engine[at:engine.index("\n};\n", at)] + "\n};\n"
        can = function(engine, "bool Engine::CanExecuteAction(")
        self.play(HEAD + CHECKS + scope + CHECKS_ENGINE + can + CHECKS_MAIN)

    def test_the_queue_walk_owns_its_node_through_the_same_scope(self):
        engine = read("ai/playerbot/strategy/Engine.cpp")
        walk = function(engine, "bool Engine::DoNextAction(")
        self.assertRegex(walk, r"ActionNode\* actionNode = queue\.Pop\(\);\s*NodeCheck check\(actionNode\);")
        self.assertLess(walk.index("check.Mark(action, event.IsPlayerOrder());"), walk.index("action->isUseful()"))
        self.assertLess(walk.index("action->isUseful()"), walk.index("check.Unmark();"))
        # A node handed on or freed early is not freed again by the scope.
        self.assertEqual(len(re.findall(r"PushAgain\(actionNode, [^;]*;\s*actionNode = nullptr;", walk)),
                         walk.count("PushAgain(actionNode,"))
        self.assertEqual(len(re.findall(r"delete actionNode;\s*(?://[^\n]*\s*)*actionNode = nullptr;", walk)),
                         walk.count("delete actionNode;"))

    def test_set_value_checks_a_number_before_it_is_narrowed(self):
        number = function(read("ai/playerbot/strategy/NamedObjectContext.h"), "static bool isValidNumberString(",
                          "        ")
        action = read("ai/playerbot/strategy/actions/SetValueAction.cpp")
        code = action[action.index("bool SetValueAction::Execute(Event& event)"):]
        self.play(HEAD + VALUES + "struct Qualified\n{\n" + number + "};\n" + code + VALUES_MAIN)


if __name__ == "__main__":
    unittest.main()
