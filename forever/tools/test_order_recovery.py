#!/usr/bin/env python3
"""What an order, or a stored value, that cannot be used leaves behind (TBF #1319).

PlayerbotAI::ResetStrategies, the store's LoadAll and SaveAll, AiObjectContext::Load and Save, Engine::ProcessTriggers, Engine::CanExecuteAction and SetValueAction::Execute are compiled as they stand in the source
against small stand-ins:
- a stored row that cannot be read: it is skipped with one log line, the other rows are read and saved, and the bot has
  working triggers; a load that fails as a whole: the rebuild goes on;
- a trigger that fails: every held order is cleared before the next tick;
- a reaction check that fails: the popped node is freed and the next reaction runs;
- valid positions survive a mixed row and logout; an unusable row and an out-of-range delay preserve the live values;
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

POSITION = r'''
namespace ai
{
struct PositionEntry
{
    float x, y, z;
    uint32 mapId;
    bool isSet() const { return true; }
    void Set(float a, float b, float c, uint32 map) { x = a; y = b; z = c; mapId = map; }
};
using PositionMap = std::map<std::string, PositionEntry>;
struct PositionValue
{
    PositionMap value;
    bool Load(std::string);
    std::string Save();
};
}
using namespace ai;
'''

REBUILD = r'''
#include <algorithm>
#include <memory>
#include <sstream>
#include <string_view>
#include <utility>
#include "runtime/policy/OrderGuardPolicy.h"
#include "forever/src/slice/SliceDbStorePure.h"
#include "forever/tools/saved_char_key_fake.h"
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
    std::uint64_t id = 5;
    static ObjectGuid const Empty;
    std::uint64_t GetCounter() const { return id; }
    bool operator!=(ObjectGuid other) const { return id != other.id; }
};
ObjectGuid const ObjectGuid::Empty{0};
struct Group { ObjectGuid GetGUID() const { return ObjectGuid{10}; } };
struct Player
{
    std::string name = "Bot";
    Group* group = nullptr;
    ObjectGuid guid;
    std::string const& GetName() const { return name; }
    ObjectGuid GetGUID() const { return guid; }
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
    void outString(char const* format, uint32 guid) { outError(format, guid); }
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
    bool position = false;
    PositionValue positions;
    int32 value = -1;
    std::string text;
    bool Load(std::string const& stored)
    {
        if (position)
            return positions.Load(stored);
        if (number)
            value = std::stoi(stored);
        else
            text = stored;
        return true;
    }
    std::string Save()
    {
        if (position)
            return positions.Save();
        return number ? std::to_string(value) : text;
    }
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
            value->position = name == "position";
        }
        return value.get();
    }
    std::list<std::string> Save();
    bool Load(std::list<std::string> data);
};
'''

REBUILD_STORE = r'''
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
static bool queryFailed = false;
static int reads = 0;
namespace TbCharStore
{
QueryResult Query(std::string const& sql)
{
    ++reads;
    if (databaseGone)
        throw std::runtime_error("database gone");
    bool const hasMarker = sql.find("SELECT '' AS `key`, '' AS `value` UNION ALL") == 0;
    if (queryFailed || (!hasMarker && stored.empty()))
        return nullptr;
    QueryResult result = std::make_shared<Rows>();
    result->all = stored;
    if (hasMarker)
        result->all.insert(result->all.begin(), { "", "" });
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
    bool IsPoolBot(ObjectGuid) { return true; }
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
    bool playerRelated = true;
    uint32 defaultValuesReadGuid = 0;
    uint32 GetDefaultValuesReadGuid() const { return defaultValuesReadGuid; }
    void SetDefaultValuesReadGuid(uint32 guid) { defaultValuesReadGuid = guid; }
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
    bool HasPlayerRelation() { return playerRelated; }
    bool HasRealPlayerMaster() { return playerRelated; }
    bool IsInRealGuild() { return false; }
    bool IsPlayerFriend() { return false; }
    bool HasActivePlayerMaster() { return true; }
    bool HasActiveMovementStrategy() { return !movement.empty(); }
    std::string GetDefaultMovementStrategy() { return "follow"; }
    void SetMovementStrategy(std::string const& mode) { movement = mode; }
    void ReleasePullHold() { ++released; }
    void ResetStrategies(bool autoLoad);
    void PrintStrategies(Player*, BotState) {}
    void TellError(Player*, char const*) {}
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
            else if (name != "+unknown")
                own[uint8(state)].addStrategy(name.substr(1));
        }
    }
};
namespace ai { namespace slice {
void LogWarn(std::string const& line) { logged.push_back(line); }
namespace aistore {
bool SchemaReady() { return true; }
void Escape(std::string&) {}
'''

REBUILD_MAIN = r'''
} } }
struct PlayerbotDbStore
{
    void Load(PlayerbotAI*, std::string = "");
    void Save(PlayerbotAI*, std::string = "");
    void SaveExplicit(PlayerbotAI*, std::string = "");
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
    assert(logged.size() == 3);
    for (std::string const& line : logged)
    {
        assert(line.find("character 5") != std::string::npos);
        assert(line.find("not a number") == std::string::npos && line.find("broken") == std::string::npos);
    }
    assert(logged[0].find("nc") != std::string::npos);
    assert(logged[2].find("manual saved int::middle") != std::string::npos);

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

STORE_REPLAY = r'''
int main()
{
    Player bot;
    PlayerbotAI ai;
    ai.bot = &bot;
    ai.m_forcedRole = 0;
    stored = { { "co", "+unknown" }, { "nc", "+unknown" } };
    ai.ResetStrategies(true);
    assert(ai.own[0].HasStrategy("default"));
    assert(ai.own[1].HasStrategy("default"));
    assert(logged.size() == 2);
    sPlayerbotDbStore.Save(&ai);
    assert(saved("co", "+default,+potions"));
    assert(saved("nc", "+default"));

    stored = {
        { "co", "+first" }, { "co", "+broken" }, { "co", "+last" },
        { "nc", "+first" }, { "nc", "+broken" }, { "nc", "+last" },
    };
    logged.clear();
    ai.ResetStrategies(true);
    assert(logged.size() == 2);
    sPlayerbotDbStore.Save(&ai);
    assert(saved("co", "+first,+last,+potions"));
    assert(saved("nc", "+first,+last"));
}
'''

DISPOSE = r'''
namespace onyxia { void Forget(ObjectGuid) {} }
struct Session
{
    void SetCastResultSink(bool) {}
    void SetSummonSink(bool) {}
    void SetFeedbackSink(bool) {}
};
struct Brain
{
    ObjectGuid guid;
    uint32 guidLow = static_cast<uint32>(guid.GetCounter());
    Player* bot;
    PlayerbotAI* ai;
    Session* session = nullptr;
};
struct PlayerbotAIStorage
{
    static PlayerbotAIStorage Instance() { return {}; }
    void RemoveAI(Player*) {}
};
namespace ai::botdiag { struct BotActionLog { static void Close(uint32) {} }; }
'''

STORE_LOGOUT = r'''
static Brain* Start(Player& bot, bool playerRelated)
{
    auto* brain = new Brain{ bot.GetGUID(), static_cast<uint32>(bot.GetGUID().GetCounter()), &bot, new PlayerbotAI };
    brain->ai->bot = &bot;
    brain->ai->playerRelated = playerRelated;
    brain->ai->ResetStrategies(true);
    return brain;
}

int main()
{
    Player bot;
    queryFailed = true;
    Dispose(Start(bot, true));
    assert(writes.empty() && logged.size() == 1);

    queryFailed = false;
    Dispose(Start(bot, true)); // The read succeeded with no saved settings.
    assert(writes.size() == 1 && writes.back().front().find("DELETE FROM") == 0);

    writes.clear();
    auto* brain = Start(bot, true);
    queryFailed = true;
    brain->ai->ResetStrategies(true);
    Dispose(brain);
    assert(writes.empty());

    queryFailed = false;
    stored = { { "value", "manual saved string::choice>saved" } };
    writes.clear();
    logged.clear();
    reads = 0;
    Dispose(Start(bot, false));
    assert(reads == 0 && writes.empty() && logged.size() == 1);

    brain = Start(bot, false);
    assert(reads == 0);
    brain->ai->playerRelated = true;
    brain->ai->ResetStrategies(true);
    Dispose(brain);
    assert(reads == 1 && writes.size() == 1);
    assert(writes.back().front().find("DELETE FROM") == 0);
    assert(saved("value", "manual saved string::choice>saved"));

    writes.clear();
    brain = Start(bot, false);
    ai::slice::aistore::LoadAll(brain->ai, bot.GetGUID().GetCounter(), "other");
    Dispose(brain);
    assert(writes.empty());
}
'''

STORE_POSITIONS = r'''
int main()
{
    Player bot;
    stored = { { "value", "position>a=b=1,2,3,0^home=4,5,6,0^stay=7,8,9,0" } };
    auto* brain = Start(bot, true);
    auto& positions = brain->ai->context.GetUntypedValue("position")->positions.value;
    assert(positions.size() == 2 && positions.at("home").x == 4 && positions.at("stay").x == 7);
    Dispose(brain);
    assert(writes.size() == 1 && writes.back().front().find("DELETE FROM") == 0);
    std::string const recovered = "position>home=4,5,6,0^stay=7,8,9,0";
    assert(saved("value", recovered));

    stored = { { "value", recovered } };
    brain = Start(bot, true);
    auto& reloaded = brain->ai->context.GetUntypedValue("position")->positions.value;
    assert(reloaded.size() == 2 && reloaded.at("home").x == 4 && reloaded.at("stay").x == 7);
    stored = { { "value", "position>invalid" } };
    brain->ai->ResetStrategies(true);
    assert(reloaded.size() == 2 && reloaded.at("home").x == 4);
    writes.clear();
    Dispose(brain);
    assert(writes.empty());

    stored = { { "value", "position>" } };
    Dispose(Start(bot, true));
    assert(writes.size() == 1 && saved("value", "position>"));

    // A row of an older version can hold a '>' in a place's name.
    stored = { { "value", "position>a>b=1,2,3,0^home=4,5,6,0" } };
    brain = Start(bot, true);
    auto& named = brain->ai->context.GetUntypedValue("position")->positions.value;
    assert(named.size() == 2 && named.at("a>b").x == 1 && named.at("home").x == 4);
    Dispose(brain);
    assert(saved("value", "position>a>b=1,2,3,0^home=4,5,6,0"));
}
'''

SAVE_ACTIONS = r'''
struct Event
{
    std::string source, param;
    Player* GetOwner() { return nullptr; }
    std::string GetParam() { return param; }
    std::string getSource() { return source; }
};
struct ChangeCombatStrategyAction
{
    PlayerbotAI* ai;
    Player* GetMaster() { return nullptr; }
    std::string getName() { return "co"; }
    bool Execute(Event&);
};
struct SaveAiAction
{
    PlayerbotAI* ai;
    Player* GetMaster() { return nullptr; }
    std::string getQualifier() { return ""; }
    bool Execute(Event&);
};
struct { bool bExplicitDbStoreSave = false; } sPlayerbotAIConfig;
std::string& trim(std::string& text) { return text; }
'''

STORE_SAVE = r'''
int main()
{
    Player bot;
    queryFailed = true;
    auto* brain = Start(bot, true);
    ChangeCombatStrategyAction co{ brain->ai };
    Event changed{ "co", "+aoe" };
    assert(co.Execute(changed));
    assert(brain->ai->own[0].HasStrategy("aoe"));
    assert(writes.empty());

    SaveAiAction save{ brain->ai };
    Event explicitSave{ "save ai", "" };
    assert(save.Execute(explicitSave));
    assert(writes.size() == 1 && writes.back().front().find("DELETE FROM") == 0);
    assert(saved("co", "+aoe,+default,+tank"));

    int const previousReads = reads;
    bot.guid.id += 1ull << 32;
    sPlayerbotDbStore.Load(brain->ai);
    sPlayerbotDbStore.Save(brain->ai);
    sPlayerbotDbStore.SaveExplicit(brain->ai);
    assert(!save.Execute(explicitSave));
    assert(reads == previousReads && writes.size() == 1);
    bot.guid.id -= 1ull << 32;

    brain->ai->context.GetUntypedValue("manual saved string::choice")->text = "later";
    Dispose(brain);
    assert(writes.size() == 2 && saved("value", "manual saved string::choice>later"));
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
    bool ownerGone = false;
    bool operator!() const { return source.empty(); }
    bool IsOwnerGone() const { return ownerGone; }
    std::string const& getSource() const { return source; }
};
struct NextAction {};
struct Trigger
{
    std::string name;
    bool triggered = false;
    bool Check_fails = false;
    bool due = true;
    bool external = false;
    bool ownerGone = false;
    int resets = 0;
    bool IsAlreadyTriggered() { return triggered; }
    bool needCheck() { return due; }
    std::string getName() { return name; }
    std::string const& TurnCostName() const { return name; }
    Event Check()
    {
        if (Check_fails)
            throw std::out_of_range("unusable");
        return triggered ? Event{ name, ownerGone } : Event{};
    }
    bool IsBuffTrigger() const { return false; }
    bool IsDebuffTrigger() const { return false; }
    bool IsExternalEvent() const { return external; }
    bool CanHoldExternalEvent() const { return external; }
    void Reset() { triggered = false; ++resets; }
};
struct TriggerNode
{
    Trigger* trigger;
    std::string name;
    Trigger* getTrigger() { return trigger; }
    void setTrigger(Trigger* t) { trigger = t; }
    bool isMissing(uint32) const { return false; }
    void setMissing(uint32) {}
    std::string getName() { return name; }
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
    std::map<std::string, Trigger*> created;
    TurnCostLog* TurnCost() { return nullptr; }
    uint32 TriggerContextGeneration() { return 0; }
    Trigger* GetTrigger(std::string const& name) { return created.at(name); }
    void ResetTriggers()
    {
        for (auto const& [name, trigger] : created)
            trigger->Reset();
    }
    void ResetExternalTriggers()
    {
        for (auto const& [name, trigger] : created)
            if (trigger->CanHoldExternalEvent())
                trigger->Reset();
    }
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
    Trigger first{ "first" }, second{ "second" }, third{ "third" }, other{ "other" };
    TriggerNode a{ &first, "first" }, b{ &second, "second" }, c{ nullptr, "third" };
    context.created = { { "first", &first }, { "second", &second }, { "third", &third }, { "other", &other } };
    engine.triggers = { &a, &b, &c };

    first.due = false;
    second.Check_fails = true;
    third.external = true;
    third.triggered = true;
    assert(!tick(engine));
    assert(!third.triggered && !c.trigger);
    assert(first.resets == 1 && second.resets == 1 && other.resets == 0);
    assert(engine.pushed.empty());

    first.due = true;
    second.Check_fails = false;
    other.external = true;
    other.triggered = true;
    assert(tick(engine));
    assert(other.triggered && other.resets == 0);
    assert(c.trigger == &third && first.resets == 2 && second.resets == 2 && third.resets == 2);
    assert(engine.pushed.empty());

    third.triggered = true;
    assert(tick(engine));
    assert(engine.pushed.size() == 1 && engine.pushed[0] == "third");
    assert(!third.triggered);

    first.triggered = second.triggered = third.triggered = true;
    first.external = second.external = true;
    third.external = false;
    first.ownerGone = true;
    engine.pushed.clear();
    assert(tick(engine));
    assert((engine.pushed == std::vector<std::string>{ "second", "third" }));
    return 0;
}
'''

REACTION = r'''
#include "runtime/policy/OrderGuardPolicy.h"
namespace TortoiseBots::perfguard { void Work(char const*, char const*, char const*, int, int) {} }
struct Event
{
    int order;
    bool ownerGone = false;
    bool IsOwnerGone() const { return ownerGone; }
};
struct Action
{
    void setRelevance(float) {}
    bool isUseful() { return true; }
    bool isUsefulWhenStunned() { return false; }
    bool isPossible() { return true; }
    bool isAlternativeAllowed() { return false; }
};
struct ActionNode
{
    static inline int live = 0;
    ActionNode() { ++live; }
    ~ActionNode() { --live; }
    int getAlternatives() { return 0; }
    int getPrerequisites() { return 0; }
};
struct ActionBasket
{
    bool isSkipPrerequisites() { return true; }
    float getRelevance() { return 100; }
    Event const& getEvent() { return event; }
    Event event{ 3 };
};
struct Queue
{
    ActionBasket basket;
    bool ready = true;
    int Size() { return ready; }
    ActionBasket* Peek() { return ready ? &basket : nullptr; }
    ActionNode* Pop(ActionBasket*) { ready = false; return new ActionNode; }
    void RemoveExpired() {}
};
struct Multiplier { float GetValue(Action*) { return 1; } };
struct Context { void Update() {} };
struct Bot
{
    void HandleCommands() {}
    Bot* GetBot() { return this; }
};
bool TankFetchAllowsAction(Bot*, Action*, Event const&) { return true; }
struct Config { int iterationsPerTick = 1; } sPlayerbotAIConfig;
struct Reaction
{
    Action* action = nullptr;
    Event event{};
    void SetAction(Action* selected) { action = selected; }
    void SetEvent(Event const& chosen) { event = chosen; }
    bool IsValid() { return action; }
};
struct ReactionEngine
{
    Context context;
    Context* aiObjectContext = &context;
    Bot bot;
    Bot* ai = &bot;
    Action action;
    Reaction incomingReaction;
    Queue queue;
    std::list<Multiplier*> multipliers;
    int tick = 0;
    bool fail = true;
    bool HasReactionWork() { return queue.Size(); }
    bool IsReacting() { return false; }
    void ProcessTriggers(bool) {}
    void RevalidateQueue() {}
    Action* InitializeAction(ActionNode*)
    {
        if (fail)
            throw std::invalid_argument("unusable reaction");
        return &action;
    }
    bool CastBreakAllowed(Action*) { return true; }
    bool MultiplyAndPush(int, float, bool, Event const&, char const*) { return false; }
    void PushAgain(ActionNode* node, float, Event const&) { delete node; }
    bool FindReaction(bool);
};
'''

REACTION_MAIN = r'''
int main()
{
    ReactionEngine engine;
    bool picked = TortoiseBots::orderguard::Run([&] { engine.FindReaction(false); }, [](char const*) {});
    assert(!picked && !engine.incomingReaction.IsValid());
    assert(ActionNode::live == 0);

    engine.queue.ready = true;
    engine.queue.basket.event.ownerGone = true;
    assert(!engine.FindReaction(false));
    assert(!engine.incomingReaction.IsValid() && ActionNode::live == 0);

    engine.queue.ready = true;
    engine.queue.basket.event.ownerGone = false;
    engine.fail = false;
    assert(engine.FindReaction(false));
    assert(engine.incomingReaction.event.order == 3 && ActionNode::live == 0);
}
'''

STORED_VALUES = r'''
#include <cmath>
#include <limits>
#include <sstream>
std::vector<std::string> split(std::string const& text, char delimiter)
{
    std::vector<std::string> parts;
    std::stringstream in(text);
    for (std::string part; std::getline(in, part, delimiter);)
        parts.push_back(part);
    return parts;
}
using std::stoi;
struct UntypedValue
{
    virtual std::string Save() { return "?"; }
    virtual bool Load(std::string) { return false; }
};
struct WaitForAttackTimeValue : UntypedValue
{
    uint8 value = 10;
'''

STORED_VALUES_MAIN = r'''
int main()
{
    PositionValue positions;
    assert(positions.Load("old=1.25,-2,3,4"));
    assert(!positions.Load("bad=no,1,2,3^broken"));
    assert(positions.value.size() == 1 && positions.value.at("old").x == 1.25f);
    assert(positions.Load("new=5,6,7,8^bad=no,1,2,3^"));
    assert(positions.value.size() == 1 && positions.value.at("new").mapId == 8);
    assert(positions.Load("") && positions.value.empty());

    WaitForAttackTimeValue delay;
    assert(!delay.Load("-1") && delay.value == 10);
    assert(!delay.Load("256") && delay.value == 10);
    assert(delay.Load("255") && delay.value == 255);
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


ORDER_SCOPE = r'''
#include "host/player/TbTbPlayerScopePure.h"
namespace player = TortoiseBots::player;
using namespace player;
struct Player
{
    int GetGUID() const { return id; }
    int id;
    BotFacts facts;
};
struct ChatHandler { std::vector<std::string> replies; };

namespace h3
{
struct Address
{
    std::vector<Player*> bots;
    Player* leader;
};
bool CheckPartyLeadAccess(Player* sender, Player* leader, std::string&, std::string&) { return sender == leader; }
bool CheckBotAccess(Player*, int, std::string&, std::string&) { return true; }
}

TbBotCheck CheckOf(Player* sender, Player* bot, player::Tier tier)
{
    TbBotCheck check;
    check.name = bot->facts.owned ? "Owned bot" : "Pool bot";
    check.verdict = Decide({false, 0, static_cast<std::uint64_t>(sender->id)}, bot->facts, tier);
    check.ownerRequired = bot->facts.owned && tier == Tier::OwnedMaster;
    return check;
}

void Refuse(ChatHandler& handler, std::string_view word, TbScopeResult const& result)
{
    handler.replies.push_back(TbScopeRefusalLine(word, result));
}
'''

ORDER_SCOPE_PLAY = r'''
int main()
{
    Player leader{1, {}};
    Player pool{2, {}};
    pool.facts.isBot = true;
    pool.facts.groupLeader = leader.id;
    Player owned{3, pool.facts};
    owned.facts.owned = true;
    owned.facts.account = 4;
    for (bool role : {false, true})
    {
        ChatHandler handler;
        h3::Address who{{&owned, &pool}, &leader};
        Tier const tier = role ? Tier::OwnedMaster : TbOrderTier("co");
        assert(ScopeOrderTargets(&leader, handler, role ? "role" : "order", who, tier));
        assert(who.bots == std::vector<Player*>{&pool});
        assert(handler.replies.size() == 1);
        assert(handler.replies.front().find("Owned bot") != std::string::npos);
    }
}
'''


@unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
class OrderRecovery(unittest.TestCase):
    def play(self, program):
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = Path(tmp) / "h.cpp", Path(tmp) / "h"
            src.write_text(program)
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), "-I", str(ROOT / "forever/src"),
                                    str(src), "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)

    def test_party_order_keeps_allowed_targets(self):
        source = read("forever/src/host/player/TbTbPlayerCmd.cpp")
        self.play(HEAD + ORDER_SCOPE + function(source, "bool ScopeOrderTargets(") + ORDER_SCOPE_PLAY)

    def test_an_unreadable_row_costs_no_other_row(self):
        self.play(self.store_program() + REBUILD_PLAY)

    def store_program(self):
        context = read("ai/playerbot/strategy/AiObjectContext.cpp")
        values = (function(context, "std::list<std::string> AiObjectContext::Save()")
                  + function(context, "bool AiObjectContext::Load(std::list<std::string> data)"))
        store = read("forever/src/slice/SliceDbStore.cpp")
        load_and_save = store[store.index("void LoadValues("):store.index("void ResetAll(")]
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        strategies = "".join(function(ai, name) for name in (
            "void PlayerbotAI::ResetStrategies(bool autoLoad)\n", "bool PlayerbotAI::ChangeGroupStrategy(",
            "void PlayerbotAI::GroupStrategySnapshot(", "void PlayerbotAI::ClearGroupStrategyChanges(",
        ))
        wrappers = store[store.index("void PlayerbotDbStore::Load("):store.index("void PlayerbotDbStore::Reset(")]
        positions = read("ai/playerbot/strategy/values/PositionValue.cpp")
        position_methods = (function(positions, "std::string PositionValue::Save()")
                            + function(positions, "bool PositionValue::Load("))
        return (HEAD + "#include <cmath>\n#include <limits>\n#include <sstream>\n" + POSITION + REBUILD + position_methods
                + REBUILD_STORE + load_and_save + REBUILD_MAIN + wrappers + values + strategies)

    def test_strategy_replay_keeps_good_rows_or_restores_the_kit(self):
        helpers = REBUILD_PLAY[:REBUILD_PLAY.index("int main()")]
        self.play(self.store_program() + helpers + STORE_REPLAY)

    def logout_program(self):
        helpers = REBUILD_PLAY[:REBUILD_PLAY.index("int main()")]
        dispose = function(read("forever/src/host/TbEngineBrain.cpp"), "void Dispose(Brain* brain)")
        start = STORE_LOGOUT[:STORE_LOGOUT.index("int main()")]
        return self.store_program() + helpers + DISPOSE + dispose + start

    def test_logout_saves_only_after_reading_the_default_settings(self):
        self.play(self.logout_program() + STORE_LOGOUT[STORE_LOGOUT.index("int main()"):])

    def test_good_positions_survive_logout_and_reload(self):
        self.play(self.logout_program() + STORE_POSITIONS)

    def test_autosave_waits_for_read_or_explicit_save(self):
        co = function(read("ai/playerbot/strategy/actions/ChangeStrategyAction.cpp"),
                      "bool ChangeCombatStrategyAction::Execute(")
        save = function(read("ai/playerbot/strategy/actions/ResetAiAction.cpp"), "bool SaveAiAction::Execute(")
        self.play(self.logout_program() + SAVE_ACTIONS + co + save + STORE_SAVE)

    def test_a_failed_trigger_clears_later_orders(self):
        code = function(read("ai/playerbot/strategy/Engine.cpp"), "void Engine::ProcessTriggers(bool minimal)\n")
        self.play(HEAD + TRIGGERS + code + TRIGGERS_MAIN)

    def test_failed_reaction_check_releases_the_popped_node(self):
        code = function(read("ai/playerbot/strategy/ReactionEngine.cpp"), "bool ReactionEngine::FindReaction(bool")
        self.play(HEAD + REACTION + code + REACTION_MAIN)

    def test_malformed_stored_settings_keep_the_current_values(self):
        positions = function(read("ai/playerbot/strategy/values/PositionValue.cpp"), "bool PositionValue::Load(")
        delay = read("ai/playerbot/strategy/values/WaitForAttackTimeValue.h")
        delay_methods = delay[delay.index("virtual std::string Save("):delay.index("\n    };")]
        self.play(HEAD + POSITION + STORED_VALUES + delay_methods + "\n};\n" + positions + STORED_VALUES_MAIN)

    def test_trigger_cleanup_walks_the_full_list(self):
        code = function(read("ai/playerbot/strategy/Engine.cpp"), "void Engine::ProcessTriggers(bool")
        cleanup = code[code.index("AtExit const resetTriggers("):code.index("});", code.index("resetTriggers("))]
        self.assertIn("for (TriggerNode* node : triggers)", cleanup)
        self.assertIn("if (!checkedAll)\n            aiObjectContext->ResetExternalTriggers();", cleanup)
        self.assertRegex(code, r"\n    }\n    checkedAll = true;\n}")

    def test_reaction_takes_ownership_before_initialization(self):
        code = function(read("ai/playerbot/strategy/ReactionEngine.cpp"), "bool ReactionEngine::FindReaction(bool")
        self.assertRegex(code, r"reactionNode = queue.Pop\(reactionItem\);\s*"
                         r"TortoiseBots::orderguard::AtExit const \w+\(")

    def test_saved_values_validate_before_replacement(self):
        positions = function(read("ai/playerbot/strategy/values/PositionValue.cpp"), "bool PositionValue::Load(")
        delay = read("ai/playerbot/strategy/values/WaitForAttackTimeValue.h")
        with self.subTest(value="position"):
            self.assertIn("value.swap(", positions)
            self.assertNotIn("value.clear()", positions)
        with self.subTest(value="attack delay"):
            self.assertRegex(delay, r"if \(seconds < 0 \|\| seconds > 255\)\s*return false;\s*value =")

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
