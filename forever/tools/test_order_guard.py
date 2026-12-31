#!/usr/bin/env python3
"""A bot's order that throws is ignored and logged; the world update goes on (TBF #1319).

Played: PlayerbotAI::HandleCommands, the catch clauses of engine::Tick and engine::NoteDroppedOrder are compiled as they
stand in the source, with runtime/policy/OrderGuardPolicy.h, against small stand-ins. One order throws
std::out_of_range: it does not leave the update, it does not come again, the next order of the same bot and a delayed
one still run, and the bot gets one log line in 10 s. Compiles with g++ (run it where C++ is built).

Wiring: every other way a player's words reach a bot has the same net, and the marks a throw would leave set are reset.

Run: python3 -m unittest forever/tools/test_order_guard.py
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text().replace("\r\n", "\n")


def cut(source, start, end):
    at = source.index(start)
    return source[at:source.index(end, at)]


def body(source, signature, indent=""):
    """A function from its signature to the brace that closes it (a function-try-block's handlers included)."""
    at = source.index(signature)
    end = source.index("\n" + indent + "}\n", at)
    while source.startswith(indent + "catch ", end + len(indent) + 3):
        end = source.index("\n" + indent + "}\n", end + len(indent) + 3)
    return source[at:end]


STUBS = r'''
#include <cassert>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <list>
#include <map>
#include <queue>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include "runtime/policy/OrderGuardPolicy.h"
#include "runtime/RemoteCommanderTasks.h"
using uint32 = std::uint32_t;
static const uint32 CHAT_MSG_WHISPER = 7;
static const uint32 CHAT_MSG_RAID_WARNING = 0x29;
static time_t fakeTime(int) { return 100; }
struct ObjectGuid
{
    int v = 0;
    static const ObjectGuid Empty;
    bool IsEmpty() const { return !v; }
    int GetCounter() const { return v; }
};
const ObjectGuid ObjectGuid::Empty{};
struct Session { bool IsBot() { return false; } };
struct Player
{
    ObjectGuid guid;
    std::string name;
    Session session;
    ObjectGuid GetGUID() const { return guid; }
    std::string const& GetName() const { return name; }
    Session* GetSession() { return &session; }
};
struct Event { Event(char const*, char const*, Player*) {} };
static std::map<int, Player*> online;
namespace ObjectAccessor
{
    Player* FindConnectedPlayer(ObjectGuid g) { auto i = online.find(g.v); return i == online.end() ? nullptr : i->second; }
}
static std::vector<std::string> ran;
struct ExternalEventHelper
{
    ExternalEventHelper(int) {}
    bool ParseChatCommand(std::string const& order, Player*, bool, bool&, std::string const&)
    {
        ran.push_back(order);
        if (order == "broken value")
            throw std::out_of_range("unusable");
        return true;
    }
};
static uint32 nowMs = 1000;
namespace WorldTimer { uint32 getMSTime() { return nowMs; } }
static std::vector<std::string> logged;
struct Log
{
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
struct ByteBufferException : std::exception {};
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
    bool CheckQueuedChatCommand(Player&, std::string const&, uint32) { return true; }
    void DoSpecificAction(std::string const&, Event) {}
    void ClearPartyReclaimHold() {}
    bool healerReturn_ = false;
    void ClearHealerReturn() {}
    void TellPlayer(Player*, char const*) {}
    void HandleCommands();
};
namespace orderguard = TortoiseBots::orderguard;
struct Brain
{
    Player* bot = nullptr;
    PlayerbotAI* ai = nullptr;
};
'''

MAIN = r'''
int main()
{
    Player bot{ ObjectGuid{5}, "Bot", {} };
    Player sender{ ObjectGuid{1}, "Sender", {} };
    online = { { 1, &sender } };
    PlayerbotAI ai;
    Brain brain{ &bot, &ai };
    ai.chatCommands.push(ChatCommandHolder("later", &sender, CHAT_MSG_WHISPER, 110));
    ai.chatCommands.push(ChatCommandHolder("broken value", &sender, CHAT_MSG_WHISPER));
    ai.chatCommands.push(ChatCommandHolder("follow", &sender, CHAT_MSG_WHISPER));

    ai.lastOrderWord = "follow";                      // two lines handed over in one tick: the log names the one run
    Update(&brain);                                   // does not leave the update
    assert(ran.size() == 1 && ran[0] == "broken value");
    assert(logged.size() == 1);
    assert(logged[0].find("Bot") != std::string::npos);
    assert(logged[0].find("'broken'") != std::string::npos);
    assert(logged[0].find("unusable") != std::string::npos);

    ran.clear();
    Update(&brain);                                   // the next order runs, the broken one does not come again
    assert(ran.size() == 1 && ran[0] == "follow");
    assert(ai.chatCommands.size() == 1);              // the delayed order stayed

    for (int i = 0; i < 3; ++i)                       // inside 10 s: no more lines
    {
        nowMs += 1000;
        ai.chatCommands.push(ChatCommandHolder("broken value", &sender, CHAT_MSG_WHISPER));
        Update(&brain);
    }
    assert(logged.size() == 1);
    assert(ai.chatCommands.size() == 1);
    nowMs = 1000 + TortoiseBots::orderguard::kLogEveryMs;
    ai.chatCommands.push(ChatCommandHolder("broken value", &sender, CHAT_MSG_WHISPER));
    Update(&brain);
    assert(logged.size() == 2);

    // The helpers of the other entrances.
    bool undone = false;
    bool const finished = TortoiseBots::orderguard::Run([&]
    {
        TortoiseBots::orderguard::AtExit const undo([&] { undone = true; });
        throw std::invalid_argument("unusable");
    }, [](char const*) {});
    assert(!finished && undone);
    assert(TortoiseBots::orderguard::FirstWord("  follow me") == "follow");
    assert(TortoiseBots::orderguard::FirstWord(std::string(100, 'a')).size() == TortoiseBots::orderguard::kWordBytes);
    assert(TortoiseBots::orderguard::FirstWord("a\nb") == "a?b");
    return 0;
}
'''


class OrderGuardPlayed(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_an_order_that_throws_is_dropped_and_the_bot_goes_on(self):
        header = read("ai/playerbot/PlayerbotAI.h")
        source = read("ai/playerbot/PlayerbotAI.cpp")
        brain = read("forever/src/host/TbEngineBrain.cpp")
        holder = cut(header, "class ChatCommandHolder", "class PlayerbotAI : public PlayerbotAIBase")
        commands = cut(source, "ChatCommandHolder::ChatCommandHolder(", "void PlayerbotAI::UpdateAIInternal(")
        note = cut(brain, "void NoteDroppedOrder(Player const* who", "\nvoid LoadConfig()")
        tick = body(brain, "void Tick(Brain* brain, uint32 diff)")
        handlers = tick[tick.index("    catch (ByteBufferException const&)"):]
        update = "void Update(Brain* brain)\n{\n    try\n    {\n        brain->ai->HandleCommands();\n    }\n" + handlers + "\n}\n"
        program = STUBS + holder + BOT + commands.replace("time(0)", "fakeTime(0)") + note + update + MAIN
        self.play(program)

    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_empty_separator_handles_the_whole_line(self):
        source = read("ai/playerbot/PlayerbotAI.cpp")
        command = body(source, "void PlayerbotAI::HandleCommand(")
        condition = command.index("filtered.find(sPlayerbotAIConfig.commandSeparator)")
        start = command.rindex("\n    if (", 0, condition)
        split_branch = command[start:command.index("    if (!sPlayerbotAIConfig.commandPrefix", condition)]
        self.play(STUBS + r'''
struct Config { std::string commandSeparator; } sPlayerbotAIConfig;
void split(std::vector<std::string>& parts, std::string const& text, char const*)
{
    parts.push_back(text);
}
static std::vector<std::string> splitCommands, wholeLines;
void HandleCommand(uint32, std::string const& text, Player&) { splitCommands.push_back(text); }
void HandleLine(uint32 type, std::string const& filtered, Player& fromPlayer)
{
''' + split_branch + r'''
    wholeLines.push_back(filtered);
}
int main()
{
    Player sender{};
    HandleLine(CHAT_MSG_WHISPER, "wait here", sender);
    assert(splitCommands.empty());
    assert((wholeLines == std::vector<std::string>{ "wait here" }));
}
''')

    def play(self, program):
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = Path(tmp) / "guard.cpp", Path(tmp) / "guard"
            src.write_text(program)
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), str(src), "-o", str(exe)],
                                   capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)


class OrderGuardWiring(unittest.TestCase):
    def test_separator_must_be_set_before_splitting(self):
        command = body(read("ai/playerbot/PlayerbotAI.cpp"), "void PlayerbotAI::HandleCommand(")
        self.assertRegex(command, r"if \(!sPlayerbotAIConfig.commandSeparator.empty\(\)\s*&&\s*"
                         r"filtered.find\(sPlayerbotAIConfig.commandSeparator\)")

    def test_every_entrance_has_the_net(self):
        for path, signature, indent in (
                ("forever/src/host/player/TbPlayerCmd.cpp", "bool Dispatch(Player* player, std::string_view rest)\n", ""),
                ("forever/src/host/cmd/TbPlace.cpp", "bool HandleChat(Player* sender, std::string const& text, Group* group,", ""),
                ("forever/src/host/TbAutogear.cpp", "bool OnCommand(Player* player, std::string_view command) override", "    "),
                ("forever/src/host/TbLosQuery.cpp", "bool OnCommand(Player* player, std::string_view command) override", "    "),
                ("forever/src/host/player/TbTbPlayerCmd.cpp", "bool OnCommand(Player* player, std::string_view command) override",
                 "    ")):
            function = body(read(path), signature, indent)
            self.assertRegex(function, r"\n\s*try\n", path)
            self.assertIn("catch (std::exception const& e)", function, path)
            self.assertIn("engine::NoteDroppedOrder(", function, path)
        self.assertIn("orderguard::Run([&] { handler(requester, parsed.args); },", read("forever/src/host/TbAddonChannel.cpp"))
        self.assertIn("orderguard::Run([&] { Resolve(line); },", read("forever/src/host/chat/TbChatIn.cpp"))
        brain = read("forever/src/host/TbEngineBrain.cpp")
        for signature in ("void FollowMaster(Player* bot, Player* master)\n", "bool RunAction(Player* bot, char const* action,"):
            self.assertIn("orderguard::Run(", body(brain, signature), signature)

    def test_marks_are_reset_when_a_step_throws(self):
        engine = read("ai/playerbot/strategy/Engine.cpp")
        walk = body(engine, "bool Engine::DoNextAction(")
        self.assertIn("AtExit const tickMarks(", walk)
        self.assertLess(walk.index("inDoNextAction = true;"), walk.index("AtExit const tickMarks("))
        self.assertIn("AtExit const resetTriggers(", body(engine, "void Engine::ProcessTriggers("))
        self.assertIn("NodeCheck check(actionNode);", body(engine, "ActionResult Engine::ExecuteAction("))
        self.assertIn("AtExit restoreInitMode(", body(engine, "void Engine::ChangeStrategy("))
        reaction = read("ai/playerbot/strategy/ReactionEngine.cpp")
        self.assertIn("AtExit const taken(", body(reaction, "bool ReactionEngine::StartReaction()"))
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        handle = body(ai, "void PacketHandlingHelper::Handle(")
        self.assertIn("std::adopt_lock", handle)
        self.assertLess(handle.index("queue.pop();"), handle.index("helper.HandlePacket("))
        self.assertIn("AtExit const restoreActivity(", body(ai, "void PlayerbotAI::DoNextAction("))
        self.assertIn("AtExit const openEngines(", body(ai, "void PlayerbotAI::ResetStrategies("))
        orders = read("forever/src/host/TbOrders.cpp")
        self.assertIn("AtExit const putBack(", body(orders, "bool AttackThroughMark("))


if __name__ == "__main__":
    unittest.main()
