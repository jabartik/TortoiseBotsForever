#!/usr/bin/env python3
"""A queued chat command keeps its sender's GUID and looks him up when it runs.

ChatCommandHolder and PlayerbotAI::HandleCommands are compiled as they stand in the source against small stand-ins:
the sender logs out before his delayed command is due, and the command is dropped. Compiles with g++ (run it where
C++ is built).
"""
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
using uint32 = std::uint32_t;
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
struct ChatHelper
{
    static std::string formatValue(std::string const&, std::string const&, std::string const&, std::string const&);
    static std::string parseValue(std::string const&, std::string const&);
};
std::string& trim(std::string& text)
{
    auto const first = text.find_first_not_of(" \t\r\n");
    text = first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
    return text;
}
struct Event { Event(char const*, char const*, Player*) {} };
static std::map<int, Player*> online;
namespace ObjectAccessor
{
    Player* FindConnectedPlayer(ObjectGuid g) { auto i = online.find(g.v); return i == online.end() ? nullptr : i->second; }
}
static std::vector<std::pair<std::string, Player*>> ran;
struct ExternalEventHelper
{
    ExternalEventHelper(int) {}
    bool ParseChatCommand(std::string const& c, Player* owner, bool, bool& implicitLookup)
    {
        if (c == "brb a minute")
            return false;
        implicitLookup = c == "brb, back soon";
        ran.emplace_back(c, owner);
        return true;
    }
};
'''

BOT = r'''
struct PlayerbotAI
{
    int aiObjectContext = 0;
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
    unsigned returnDeaths = 0;
    void ClearHealerReturn() { returnDeaths = 0; }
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
    ai.chatCommands.push(ChatCommandHolder("late from the leaver", leaves, CHAT_MSG_WHISPER, 110));
    ai.chatCommands.push(ChatCommandHolder("late from the other", &stays, CHAT_MSG_WHISPER, 110));
    ai.chatCommands.push(ChatCommandHolder("no sender", nullptr));
    ai.HandleCommands();
    assert(ran.size() == 1 && ran[0].first == "no sender" && !ran[0].second);
    assert(ai.chatCommands.size() == 2);
    online.erase(2);
    delete leaves;
    now = 120;
    ran.clear();
    ai.HandleCommands();
    assert(ran.size() == 1 && ran[0].first == "late from the other" && ran[0].second == &stays);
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
        ran.clear();
        party("queue queue reserved-order", sender);
        ai.HandleCommands();
        assert(ran.size() == unsigned(sender.owner || sender.hirer || sender.gm));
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

    for (unsigned deaths : {1u, 2u})
    {
        ai.returnDeaths = deaths;
        for (char const* chatter : {"brb a minute", "brb, back soon"})
            ai.chatCommands.emplace(chatter, &senders[0], CHAT_MSG_PARTY, now);
        ai.HandleCommands();
        assert(ai.returnDeaths == deaths);
        party("queue follow", senders[0]);
        ai.HandleCommands();
        assert(ai.returnDeaths == 0);
    }
}
'''


class ChatCommandRequester(unittest.TestCase):
    def test_logout_before_a_delayed_command_drops_it(self):
        self.play(MAIN)

    def test_order_scope_at_execution(self):
        self.play(ORDERS)

    def play(self, main):
        header = (ROOT / "ai/playerbot/PlayerbotAI.h").read_text()
        source = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        links = (ROOT / "ai/playerbot/ChatHelper.cpp").read_text()
        links = cut(links, "std::string ChatHelper::formatValue(", "uint32 ChatHelper::parseItemQuality(")
        holder = cut(header, "class ChatCommandHolder", "class PlayerbotAI : public PlayerbotAIBase")
        code = cut(source, "ChatCommandHolder::ChatCommandHolder(", "void PlayerbotAI::UpdateAIInternal(")
        tiers = cut(source, "bool PlayerbotAI::IsAllowedCommand(", "bool PlayerbotAI::IsBotOwnerOrGm(")
        checks = cut(source, "bool PlayerbotAI::CheckBotCommandAuth(", "void PlayerbotAI::HandleCommand(")
        program = STUBS + links + holder + BOT + code.replace("time(0)", "fakeTime(0)") + tiers + checks + main
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = Path(tmp) / "h.cpp", Path(tmp) / "h"
            src.write_text(program)
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), str(src), "-o", str(exe)],
                                   capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)


if __name__ == "__main__":
    unittest.main()
