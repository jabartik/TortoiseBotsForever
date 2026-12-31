#!/usr/bin/env python3
"""A queued chat command keeps its sender's GUID and looks him up when it runs.

Compile the queue, parser and trigger registry against small stand-ins for the game world.
Run this where C++ is built.
"""
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def cut(source, start, end):
    at = source.index(start)
    return source[at:source.index(end, at)]


STUBS = r'''
#include <cassert>
#include <cctype>
#include <cstdint>
#include <ctime>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <queue>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "runtime/policy/OrderGuardPolicy.h"
#include "runtime/RemoteCommanderTasks.h"
using int32 = std::int32_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
struct PlayerbotAI;
#include "playerbot/strategy/NamedObjectContext.h"
static const uint32 CHAT_MSG_WHISPER = 7;
static const uint32 CHAT_MSG_PARTY = 1;
static const uint32 CHAT_MSG_PARTY_LEADER = 2;
static const uint32 CHAT_MSG_RAID_WARNING = 0x29;
static time_t now = 100;
static time_t fakeTime(int) { return now; }
struct ObjectGuid
{
    int v = 0;
    static const ObjectGuid Empty;
    bool IsEmpty() const { return !v; }
};
const ObjectGuid ObjectGuid::Empty{};
struct Session { bool IsBot() { return false; } };
bool HasNetworkTransportCompat(Session*) { return true; }
struct Group
{
    std::set<int> members;
    bool SameSubGroup(ObjectGuid a, ObjectGuid b) { return members.count(a.v) && members.count(b.v); }
};
struct Player
{
    ObjectGuid guid;
    Session session;
    Group* group = nullptr;
    bool owner = false;
    bool hirer = false;
    bool gm = false;
    ObjectGuid GetGUID() const { return guid; }
    Session* GetSession() { return &session; }
    Group* GetGroup() { return group; }
    Group* GetOriginalGroup() { return nullptr; }
};
namespace TortoiseBots
{
namespace player { bool CallerIsGameMaster(Player* sender) { return sender->gm; } }
struct AltBotService
{
    static AltBotService Instance() { return {}; }
    bool IsAutonomous(ObjectGuid) { return false; }
};
enum class AltBotStrangerVerdict { Allowed, Refused };
AltBotStrangerVerdict CheckAltBotStrangerCommand(std::string const&) { return AltBotStrangerVerdict::Refused; }
}
enum class PlayerbotSecurityLevel { PLAYERBOT_SECURITY_ALLOW_ALL };
struct Security
{
    bool CheckLevelFor(PlayerbotSecurityLevel, bool, Player* sender) { return sender->group || sender->gm; }
};
namespace ai
{
struct ChatHelper
{
    static bool parseable(std::string const&);
    static uint32 parseMoney(std::string const& text) { return chatlink::ParseMoney(text); }
    static std::string formatValue(std::string const&, std::string const&, std::string const&, std::string const&);
    static std::string parseValue(std::string const&, std::string const&);
    inline static const std::map<std::string, uint32> consumableSubClasses, tradeSubClasses, itemQualities;
    inline static const std::map<std::string, uint32> slots, skills, chats;
};
}
using namespace ai;
using ChatMsg = uint32;
std::string& trim(std::string& text)
{
    auto const first = text.find_first_not_of(" \t\r\n");
    text = first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
    return text;
}
struct WorldPacket { uint16 GetOpcode() const { return 0; } };
struct Event
{
    Event() = default;
    Event(char const*, char const*, Player*) {}
    Event(std::string const&, std::string const&, ObjectGuid) {}
    std::string getSource() const { return {}; }
};
static std::map<int, Player*> online;
namespace ObjectAccessor
{
    Player* FindConnectedPlayer(ObjectGuid g) { auto i = online.find(g.v); return i == online.end() ? nullptr : i->second; }
}
static std::vector<std::pair<std::string, Player*>> ran;
namespace ai
{
struct Trigger
{
    Trigger(PlayerbotAI*, std::string name = {}) : name(std::move(name)) {}
    virtual ~Trigger() = default;
    virtual bool CanHoldExternalEvent() const { return false; }
    virtual void ExternalEvent(std::string, Player*) {}
    virtual void ExternalEvent(WorldPacket&, Player*) {}
    virtual Event Check() { return {}; }
    virtual void Reset() { triggered = false; }
    void SetExternalEvent(bool) {}
    void ExternalEventForce(std::string, Player* owner) { ran.emplace_back(name, owner); }
    std::string const& getName() const { return name; }
    std::string name, param;
    ObjectGuid ownerGuid;
    bool triggered = false;
};
struct DeadTrigger : Trigger { using Trigger::Trigger; };
struct LowManaTrigger : Trigger { using Trigger::Trigger; };
struct NoManaTrigger : Trigger { using Trigger::Trigger; };
}
'''

CONTEXT = r'''
namespace ai
{
struct AiObjectContext
{
    AiObjectContext()
    {
        triggerContexts.Add(new SliceTriggerContext());
        triggerContexts.Add(new SliceChatTriggerContext());
    }

    Trigger* GetTrigger(std::string_view name) { return triggerContexts.GetObject(name, nullptr); }
    NamedObjectContextList<Trigger> triggerContexts;
};
}
'''

BOT = r'''
struct PlayerbotAI
{
    AiObjectContext context;
    AiObjectContext* aiObjectContext = &context;
    Player* bot = nullptr;
    std::queue<ChatCommandHolder> chatCommands;
    std::string lastOrderWord;
    std::vector<int> groupStrategyChanges;
    void ClearGroupStrategyChanges() { groupStrategyChanges.clear(); }
    enum class BotCommandAuthTier { Tactical, OwnerOrGm, GmOnly };
    BotCommandAuthTier AuthTierForCommand(std::string const&) const;
    bool IsAllowedCommand(std::string const&);
    bool IsBotOwnerOrGm(Player& sender) const { return sender.owner || sender.hirer || sender.gm; }
    bool CheckBotCommandAuth(Player&, std::string const&, bool);
    bool CheckQueuedChatCommand(Player&, std::string const&, uint32);
    Security* GetSecurity() { return &security; }
    Security security;
    void DoSpecificAction(std::string const&, Event) {}
    void ClearPartyReclaimHold() {}
    std::optional<unsigned> healerReturn_;
    void ClearHealerReturn() { healerReturn_.reset(); }
    bool partyReturnWait_ = false;
    bool partyReturnOrdered_ = false;
    void NotePartyRaiseCompanyOrder() {}
    void NotePartyReturnOrder();
    void TellPlayer(Player*, char const*) {}
    void HandleCommands();
};
'''

MAIN = r'''
int main()
{
    Group group{{1, 2, 8}};
    Player bot{ ObjectGuid{8}, {}, &group };
    Player stays{ ObjectGuid{1}, {}, &group, true };
    Player* leaves = new Player{ ObjectGuid{2}, {}, &group, true };
    online = { { 1, &stays }, { 2, leaves } };
    PlayerbotAI ai;
    ai.bot = &bot;
    ai.chatCommands.push(ChatCommandHolder("attack", leaves, CHAT_MSG_WHISPER, 110));
    ai.chatCommands.push(ChatCommandHolder("follow", &stays, CHAT_MSG_WHISPER, 110));
    ai.chatCommands.push(ChatCommandHolder("stay", nullptr));
    ai.HandleCommands();
    assert(ran.size() == 1 && ran[0].first == "stay" && !ran[0].second);
    assert(ai.chatCommands.size() == 2);
    online.erase(2);
    delete leaves;
    now = 120;
    ran.clear();
    ai.HandleCommands();
    assert(ran.size() == 1 && ran[0].first == "follow" && ran[0].second == &stays);
    assert(ai.chatCommands.empty());
    return 0;
}
'''

ORDERS = r'''
int main()
{
    Group group{{1, 2, 3, 4, 6, 8}};
    Player bot{ ObjectGuid{8}, {}, &group };
    Player senders[] = {
        {ObjectGuid{1}, {}, &group, true},
        {ObjectGuid{2}, {}, &group, false, true},
        {ObjectGuid{3}, {}, &group},
        {ObjectGuid{4}, {}, &group},
        {ObjectGuid{5}, {}},
        {ObjectGuid{6}, {}, &group, false, false, true},
    };
    PlayerbotAI ai;
    ai.bot = &bot;
    auto const party = [&](std::string const& text, Player& sender)
    {
        auto const order = ResolveChatOrder(text, CHAT_MSG_PARTY);
        assert(order && order->queued);
        bool const accepted = ai.CheckBotCommandAuth(sender, order->text, true);
        if (accepted)
            ai.chatCommands.emplace(order->text, &sender, CHAT_MSG_PARTY, now, order->linked);
    };
    for (Player& sender : senders)
    {
        online[sender.GetGUID().v] = &sender;
        bool const ownerOrderAllowed = sender.owner || sender.hirer || sender.gm;
        assert(ai.CheckBotCommandAuth(sender, "reserved-order", true) == ownerOrderAllowed);
        ran.clear();
        party("queue queue mail", sender);
        ai.HandleCommands();
        assert(ran.size() == unsigned(ownerOrderAllowed));
        ran.clear();
        party("queue follow", sender);
        ai.HandleCommands();
        assert(ran.size() == unsigned(sender.group != nullptr));
        ran.clear();
        auto const link = ChatHelper::formatValue("command", "follow", "follow", "ffffffff");
        auto const order = ResolveChatOrder(link, CHAT_MSG_WHISPER);
        assert(order && order->linked && order->text == "follow");
        ai.chatCommands.emplace(order->text, &sender, CHAT_MSG_WHISPER, now, order->linked);
        ai.HandleCommands();
        assert(ran.size() == unsigned(sender.group != nullptr));
        assert(ai.IsAllowedCommand("who") && ai.IsAllowedCommand("who info"));
        assert(!ai.IsAllowedCommand("whoever"));
    }
    ran.clear();
    party("queue follow", senders[3]);
    group.members.erase(4);
    ai.HandleCommands();
    assert(ran.empty());
}
'''

HEALER = r'''
int main()
{
    Group group{{1, 8}};
    Player bot{ ObjectGuid{8}, {}, &group };
    Player leader{ ObjectGuid{1}, {}, &group, true };
    online = {{1, &leader}};
    PlayerbotAI ai;
    ai.bot = &bot;
    auto const party = [&](char const* line, uint32 type = CHAT_MSG_PARTY)
    {
        ran.clear();
        auto const order = ResolveChatOrder(line, type);
        assert(order);
        ai.chatCommands.emplace(order->text, &leader, type);
        ai.HandleCommands();
        // Both shortcuts record a movement order when the trigger reaches them.
        if (ran.size() == 1 && (ran[0].first == "follow" || ran[0].first == "warning"))
            ai.NotePartyReturnOrder();
    };
    for (char const* line : {"follow me now", "follow"})
    {
        party(line);
        assert(ran.size() == 1 && ran[0].first == "follow" && ran[0].second == &leader);
        assert(!ai.healerReturn_);
    }
    std::pair<char const*, char const*> const commands[] = {
        {"follow", "follow"}, {"follow me now", "follow"}, {"attack", "attack"}, {"stay", "stay"},
        {"  FoLLoW  ", "follow"},
        {"  FoLLoW TaRGeT  ", "follow target"},
    };
    for (unsigned deaths : {1u, 2u})
    {
        ai.healerReturn_ = deaths;
        // HandleCommand queues this trigger name when a raid warning mentions the bot.
        party("warning", CHAT_MSG_RAID_WARNING);
        assert(!ai.healerReturn_ && ran.size() == 1 && ran[0].first == "warning");
        for (char const* line : {"nc +follow", "nc ?"})
        {
            ai.healerReturn_ = deaths;
            party(line);
            assert(ran.size() == 1 && ran[0].first == "nc" && ran[0].second == &leader);
        }
        for (char const* chatter : {"all dead again", "all good", "dead again", "no mana", "low mana here",
                                    "brb a minute", "questitem"})
        {
            ai.healerReturn_ = deaths;
            party(chatter);
            assert(ai.healerReturn_ == deaths);
            assert(ran.empty() || ran[0].first != "follow");
        }
        for (auto const& [line, command] : commands)
        {
            ai.healerReturn_ = deaths;
            party(line);
            assert(!ai.healerReturn_);
            assert(ran.size() == 1 && ran[0].first == command && ran[0].second == &leader);
        }
    }
}
'''


class ChatCommandRequester(unittest.TestCase):
    def test_logout_before_a_delayed_command_drops_it(self):
        self.play(MAIN)

    def test_order_scope_at_execution(self):
        self.play(ORDERS)

    def test_chat_commands_and_follow_prefix_end_the_healers_return_wait(self):
        self.play(HEALER)

    def test_chat_prefix_dispatch_has_no_healer_return_guard(self):
        helper = (ROOT / "ai/playerbot/strategy/ExternalEventHelper.h").read_text()
        prefix = cut(helper, "i = found - 1;", "if (HandleCommand(name, param")
        self.assertEqual(prefix.strip(), "i = found - 1;")

    def play(self, main):
        header = (ROOT / "ai/playerbot/PlayerbotAI.h").read_text()
        source = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        chat = (ROOT / "ai/playerbot/ChatHelper.cpp").read_text()
        links = cut(chat, "std::string ChatHelper::formatValue(", "uint32 ChatHelper::parseItemQuality(")
        parseable = (cut(chat, "template<class T>\nstatic bool substrContainsInMap", "ChatHelper::ChatHelper(") +
                     cut(chat, "bool ChatHelper::parseable(", "\n}") + "\n}\n")
        holder = cut(header, "class ChatCommandHolder", "class PlayerbotAI : public PlayerbotAIBase")
        code = cut(source, "ChatCommandHolder::ChatCommandHolder(", "void PlayerbotAI::UpdateAIInternal(")
        return_order = cut(source, "void PlayerbotAI::NotePartyReturnOrder()", "void PlayerbotAI::NotePlayerOrder(")
        tiers = cut(source, "bool PlayerbotAI::IsAllowedCommand(", "bool PlayerbotAI::IsBotOwnerOrGm(")
        checks = cut(source, "bool PlayerbotAI::CheckBotCommandAuth(", "void PlayerbotAI::HandleCommand(")
        strategy = ROOT / "ai/playerbot/strategy"
        event_helper = (strategy / "ExternalEventHelper.h").read_text().split("namespace ai", 1)[1]
        chat_trigger = (strategy / "triggers/ChatCommandTrigger.h").read_text().split("namespace ai", 1)[1]
        registry = (ROOT / "forever/src/slice/SliceAiObjectContext.cpp").read_text()
        internal = cut(registry, "    class SliceTriggerContext", "    // the registry of ChatTriggerContext")
        # Keep the actual creator entries for the internal trigger types the fixture can construct.
        internal = re.sub(r'^.*creators\[.*\n', lambda m: m[0] if re.search(
            r'new (Dead|NoMana|LowMana)Trigger\(', m[0]) else "", internal, flags=re.MULTILINE)
        chat_registry = cut(registry, "    class SliceChatTriggerContext",
                            "    // the registry of WorldPacketTriggerContext")
        contexts = "namespace ai\n{\n" + internal + chat_registry + "\n}\n" + CONTEXT
        parser = "namespace ai" + chat_trigger + contexts + "namespace ai" + event_helper
        program = (STUBS + links + parseable + parser + holder + BOT + code.replace("time(0)", "fakeTime(0)") +
                   return_order + tiers + checks + main)
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = Path(tmp) / "h.cpp", Path(tmp) / "h"
            src.write_text(program)
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), "-I", str(ROOT / "ai"),
                                    "-I", str(ROOT / "forever/src"), str(src), "-o", str(exe)],
                                   capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)


if __name__ == "__main__":
    unittest.main()
