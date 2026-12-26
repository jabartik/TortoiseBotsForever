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
#include <cstdint>
#include <ctime>
#include <list>
#include <map>
#include <queue>
#include <string>
#include <vector>
#include "runtime/policy/OrderGuardPolicy.h"
using uint32 = std::uint32_t;
static const uint32 CHAT_MSG_WHISPER = 7;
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
struct Player
{
    ObjectGuid guid;
    Session session;
    ObjectGuid GetGUID() const { return guid; }
    Session* GetSession() { return &session; }
};
static std::map<int, Player*> online;
namespace ObjectAccessor
{
    Player* FindConnectedPlayer(ObjectGuid g) { auto i = online.find(g.v); return i == online.end() ? nullptr : i->second; }
}
static std::vector<std::pair<std::string, Player*>> ran;
struct ExternalEventHelper
{
    ExternalEventHelper(int) {}
    bool ParseChatCommand(std::string const& c, Player* owner) { ran.emplace_back(c, owner); return true; }
};
'''

BOT = r'''
struct PlayerbotAI
{
    int aiObjectContext = 0;
    Player* bot = nullptr;
    std::queue<ChatCommandHolder> chatCommands;
    std::string lastOrderWord;
    bool IsRealPlayer(Player* player) { return !player->GetSession()->IsBot(); }
    void ClearPartyReclaimHold() {}
    void TellPlayer(Player*, char const*) {}
    void HandleCommands();
};
'''

MAIN = r'''
int main()
{
    Player stays{ ObjectGuid{1}, {} };
    Player* leaves = new Player{ ObjectGuid{2}, {} };
    online = { { 1, &stays }, { 2, leaves } };
    PlayerbotAI ai;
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


class ChatCommandRequester(unittest.TestCase):
    def test_logout_before_a_delayed_command_drops_it(self):
        header = (ROOT / "ai/playerbot/PlayerbotAI.h").read_text()
        source = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
        holder = cut(header, "class ChatCommandHolder", "class PlayerbotAI : public PlayerbotAIBase")
        code = cut(source, "ChatCommandHolder::ChatCommandHolder(", "void PlayerbotAI::UpdateAIInternal(")
        program = STUBS + holder + BOT + code.replace("time(0)", "fakeTime(0)") + MAIN
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = Path(tmp) / "h.cpp", Path(tmp) / "h"
            src.write_text(program)
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), str(src), "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)


if __name__ == "__main__":
    unittest.main()
