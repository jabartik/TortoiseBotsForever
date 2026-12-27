#!/usr/bin/env python3
"""What an order, or a stored value, that cannot be used leaves behind (TBF #1319).

PlayerbotAI::ResetStrategies, the store's LoadAll and SaveAll, AiObjectContext::Load and Save, Engine::ProcessTriggers, Engine::CanExecuteAction and SetValueAction::Execute are compiled as they stand in the source
against small stand-ins:
- a stored row that cannot be read: it is skipped with one log line, the other rows are read and saved, and the bot has
  working triggers; a load that fails as a whole: the rebuild goes on;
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
#include <algorithm>
#include <memory>
#include <sstream>
#include <string_view>
#include <utility>
#include "runtime/policy/OrderGuardPolicy.h"
#include "forever/src/slice/SliceDbStorePure.h"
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
struct ObjectGuid
{
    unsigned id = 5;
    static ObjectGuid const Empty;
    unsigned GetCounter() const { return id; }
    bool operator!=(ObjectGuid other) const { return id != other.id; }
};
ObjectGuid const ObjectGuid::Empty{0};
struct Group { ObjectGuid GetGUID() const { return ObjectGuid{10}; } };
struct Player
{
    std::string name = "Bot";
    Group* group = nullptr;
    std::string const& GetName() const { return name; }
    ObjectGuid GetGUID() const { return ObjectGuid(); }
    Group* GetGroup() const { return group; }
    int GetClass() const { return 8; }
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
std::vector<std::string> split(std::string const& text, char delimiter)
{
    std::vector<std::string> parts;
    std::stringstream in(text);
    for (std::string part; std::getline(in, part, delimiter);)
        parts.push_back(part);
    return parts;
}

// The saved values: a number (read as IntManualSetSavedValue reads it) or a text.
struct UntypedValue
{
    bool number;
    int32 value = -1;
    std::string text;
    bool Load(std::string const& stored)
    {
        if (number)
            value = std::stoi(stored);
        else
            text = stored;
        return true;
    }
    std::string Save() { return number ? std::to_string(value) : text; }
};
struct Values
{
    std::map<std::string, std::unique_ptr<UntypedValue>> made;
    std::set<std::string> GetCreated()
    {
        std::set<std::string> names;
        for (auto const& [name, value] : made)
            names.insert(name);
        return names;
    }
    bool IsCreated(std::string const& name) { return made.count(name) != 0; }
};
struct AiObjectContext
{
    PlayerbotAI* ai = nullptr;
    Values valueContexts;
    UntypedValue* GetUntypedValue(std::string const& name)
    {
        std::unique_ptr<UntypedValue>& value = valueContexts.made[name];
        if (!value)
        {
            value.reset(new UntypedValue());
            value->number = name.find("int") != std::string::npos;
        }
        return value.get();
    }
    std::list<std::string> Save();
    void Load(std::list<std::string> data);
'''

REBUILD_STORE = r'''
};
namespace ai
{
bool NeedsDefaultMovementMode(bool battleground, bool master, bool mode) { return !battleground && master && !mode; }
}

// The character store: the rows of one bot, and every write.
struct Field
{
    std::string text;
    bool IsNull() const { return false; }
    std::string GetString() const { return text; }
};
struct Rows
{
    std::vector<std::pair<std::string, std::string>> all;
    std::size_t at = 0;
    Field fields[2];
    Field* Fetch() { fields[0].text = all[at].first; fields[1].text = all[at].second; return fields; }
    bool NextRow() { return ++at < all.size(); }
};
using QueryResult = std::shared_ptr<Rows>;
static std::vector<std::pair<std::string, std::string>> stored;
static std::vector<std::vector<std::string>> writes;
static bool databaseGone = false;
namespace TbCharStore
{
QueryResult Query(std::string const&)
{
    if (databaseGone)
        throw std::runtime_error("database gone");
    QueryResult result = std::make_shared<Rows>();
    result->all = stored;
    return result;
}
void Transaction(std::vector<std::string> const& statements) { writes.push_back(statements); }
}
namespace TortoiseBots
{
struct MovementOrder { std::string word; bool Holds() const { return false; } };
struct BotMgr
{
    static BotMgr& Instance() { static BotMgr mgr; return mgr; }
    MovementOrder MovementOrderOf(ObjectGuid) { return MovementOrder(); }
};
void SavedMovement(std::vector<std::string>&, std::string const&, bool) {}
namespace place { bool IsPlaced(ObjectGuid) { return false; } }
namespace autocc { void ApplyAutoCcDefault(Player*, PlayerbotAI*) {} }
}
struct PlayerbotAI
{
    Player* bot = nullptr;
    AiObjectContext context;
    AiObjectContext* aiObjectContext = &context;
    Engine own[4];
    Engine* engines[4] = { &own[0], &own[1], &own[2], &own[3] };
    Engine* reactionEngine = &own[3];
    uint8 m_forcedRole = 1;
    std::string movement;
    int released = 0;
    struct GroupStrategyChange { BotState state; std::string name; bool wasEnabled; };
    ObjectGuid groupStrategyGroup = ObjectGuid::Empty;
    std::vector<GroupStrategyChange> groupStrategyChanges;
    PlayerbotAI() { context.ai = this; }
    Player* GetBot() { return bot; }
    AiObjectContext* GetAiObjectContext() { return &context; }
    void CloseCastEvents() {}
    bool HasPullWindow() { return false; }
    bool PullWindowAdded(BotState) { return false; }
    int PullWindowSavedSeconds() { return 0; }
    void EndPullWindow(char const*) {}
    void DropSightHold() {}
    void SightHoldSnapshot(BotState, std::vector<std::string>&) {}
    bool ChangeGroupStrategy(std::string const& change);
    void ClearGroupStrategyChanges();
    void GroupStrategySnapshot(BotState state, std::vector<std::string>& names) const;
    bool RunHoldActive() { return false; }
    bool HasPlayerRelation() { return true; }
    bool HasActivePlayerMaster() { return true; }
    bool HasActiveMovementStrategy() { return !movement.empty(); }
    std::string GetDefaultMovementStrategy() { return "follow"; }
    void SetMovementStrategy(std::string const& mode) { movement = mode; }
    void ReleasePullHold() { ++released; }
    void ResetStrategies(bool autoLoad);
    std::list<std::string_view> GetStrategies(BotState state)
    {
        std::list<std::string_view> names;
        for (std::string const& name : own[uint8(state)].strategies)
            names.push_back(name);
        return names;
    }
    bool HasStrategy(std::string const& name, BotState state) { return own[uint8(state)].HasStrategy(name); }
    void ClearStrategies(BotState state) { own[uint8(state)].removeAllStrategies(); }
    void ChangeStrategy(std::string const& names, BotState state)
    {
        if (names.find("broken") != std::string::npos)
            throw std::invalid_argument("unusable strategy");
        if (state == BotState::BOT_STATE_ALL)
        {
            for (uint8 i = 0; i < uint8(BotState::BOT_STATE_ALL); ++i)
                ChangeStrategy(names, BotState(i));
            return;
        }
        for (std::string const& name : split(names, ','))
        {
            if (name[0] == '-')
                own[uint8(state)].strategies.erase(name.substr(1));
            else
                own[uint8(state)].addStrategy(name.substr(1));
        }
    }
};
namespace ai { namespace slice {
void LogWarn(std::string const&) {}
namespace aistore {
bool SchemaReady() { return true; }
void Escape(std::string&) {}
void LoadValues(PlayerbotAI*, uint32_t, std::string const&) {}
bool PoolSkipsStrategies(PlayerbotAI*) { return false; }
'''

REBUILD_MAIN = r'''
} } }
struct Store
{
    void Load(PlayerbotAI* bot) { ai::slice::aistore::LoadAll(bot, 5, ""); }
    void Save(PlayerbotAI* bot) { ai::slice::aistore::SaveAll(bot, 5, ""); }
} sPlayerbotDbStore;
'''

REBUILD_PLAY = r'''
// The last save wrote a row with this key and value.
static bool saved(std::string const& key, std::string const& value)
{
    std::string const tail = "'" + key + "', '" + value + "')";
    for (std::string const& statement : writes.back())
        if (statement.size() >= tail.size() && statement.compare(statement.size() - tail.size(), tail.size(), tail) == 0)
            return true;
    return false;
}

int main()
{
    Player bot;
    PlayerbotAI ai;
    ai.bot = &bot;
    stored = {
        { "co", "+default,+stored" },
        { "nc", "+broken,+gone" },
        { "value", "manual saved string::first>alpha" },
        { "value", "manual saved int::middle>not a number" },
        { "value", "manual saved string::third>gamma" },
    };

    ai.ResetStrategies(true);
    for (Engine* engine : ai.engines)
        assert(!engine->initMode && engine->activeTriggers > 0);
    assert(ai.movement == "follow");
    assert(ai.own[0].HasStrategy("stored") && ai.own[0].HasStrategy("tank"));
    assert(ai.own[1].HasStrategy("default"));                        // the unreadable row's engine keeps the kit
    assert(ai.context.GetUntypedValue("manual saved string::first")->text == "alpha");
    assert(ai.context.GetUntypedValue("manual saved string::third")->text == "gamma");
    assert(logged.size() == 2);
    for (std::string const& line : logged)
    {
        assert(line.find("character 5") != std::string::npos);
        assert(line.find("not a number") == std::string::npos && line.find("broken") == std::string::npos);
    }
    assert(logged[0].find("nc") != std::string::npos);
    assert(logged[1].find("manual saved int::middle") != std::string::npos);

    sPlayerbotDbStore.Save(&ai);
    assert(saved("value", "manual saved string::first>alpha"));
    assert(saved("value", "manual saved string::third>gamma"));
    assert(!saved("value", "manual saved int::middle>not a number"));
    assert(saved("co", "+default,+potions,+stored,+tank"));
    assert(saved("nc", "+default,+tank"));                           // never an empty list

    Group group;
    bot.group = &group;
    assert(ai.ChangeGroupStrategy("-potions,+temporary"));
    assert(ai.own[0].HasStrategy("temporary") && !ai.own[0].HasStrategy("potions"));
    sPlayerbotDbStore.Save(&ai);
    assert(saved("co", "+default,+potions,+stored,+tank"));
    assert(!saved("combat_potions", "off"));
    bot.group = nullptr;
    ai.ClearGroupStrategyChanges();
    assert(ai.own[0].HasStrategy("potions") && !ai.own[0].HasStrategy("temporary"));

    ai.ResetStrategies(false);                                       // "reset strats": the kit, and nothing comes back
    sPlayerbotDbStore.Save(&ai);
    assert(saved("co", "+default,+tank") && saved("nc", "+default,+tank"));
    ai.context.GetUntypedValue("manual saved string::first")->text.clear();   // "reset values": the same
    sPlayerbotDbStore.Save(&ai);
    assert(!saved("value", "manual saved string::first>alpha"));

    databaseGone = true;                                             // the load as a whole fails
    logged.clear();
    ai.released = 0;
    ai.ResetStrategies(true);
    for (Engine* engine : ai.engines)
        assert(!engine->initMode && engine->activeTriggers > 0);
    assert(ai.released == 1);
    assert(logged.size() == 1 && logged[0].find("Bot") != std::string::npos && logged[0].find("database gone") != std::string::npos);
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

    def test_an_unreadable_row_costs_no_other_row(self):
        context = read("ai/playerbot/strategy/AiObjectContext.cpp")
        values = (function(context, "std::list<std::string> AiObjectContext::Save()")
                  + function(context, "void AiObjectContext::Load(std::list<std::string> data)"))
        store = read("forever/src/slice/SliceDbStore.cpp")
        load_and_save = store[store.index("void LoadAll("):store.index("void ResetAll(")]
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        strategies = "".join(function(ai, name) for name in (
            "void PlayerbotAI::ResetStrategies(bool autoLoad)\n", "bool PlayerbotAI::ChangeGroupStrategy(",
            "void PlayerbotAI::GroupStrategySnapshot(", "void PlayerbotAI::ClearGroupStrategyChanges(",
        ))
        self.play(HEAD + REBUILD + REBUILD_STORE + load_and_save + REBUILD_MAIN + values + strategies + REBUILD_PLAY)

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
