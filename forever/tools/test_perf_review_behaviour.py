#!/usr/bin/env python3
"""The bag poll and the action text, the real function bodies compiled against small fakes (g++).

- The item push poll with a host-moved item still in the bags: one full scan after the move, then one scan a poll.
- The engine's action text: nothing from an old group or an old ask window is handed out as current.

Run: python3 forever/tools/test_perf_review_behaviour.py
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def block(source, start_marker):
    """From the line that starts with the marker to the brace that closes its first block."""
    start = source.index(start_marker)
    brace = source.index("{", start)
    depth = 0
    for i in range(brace, len(source)):
        depth += {"{": 1, "}": -1}.get(source[i], 0)
        if depth == 0:
            end = i + 1
            if source[end:end + 1] == ";":
                end += 1
            return source[start:end] + "\n"
    raise AssertionError(start_marker)


def run(code):
    gxx = shutil.which("g++")
    if not gxx:
        raise unittest.SkipTest("no g++")
    with tempfile.TemporaryDirectory(prefix="perf-review-") as tmp:
        source, binary = pathlib.Path(tmp) / "t.cpp", pathlib.Path(tmp) / "t"
        source.write_text(code, encoding="utf-8")
        built = subprocess.run([gxx, "-std=c++17", "-O0", "-I", str(ROOT), str(source), "-o", str(binary)],
                               capture_output=True, text=True, timeout=120)
        if built.returncode:
            raise AssertionError("compile failed:\n" + built.stderr[:4000])
        return subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)


BAG_FAKES = r'''
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>
using uint8 = std::uint8_t; using uint32 = std::uint32_t;
struct ObjectGuid
{
    std::uint64_t id = 0;
    bool IsEmpty() const { return !id; }
    std::uint64_t GetCounter() const { return id; }
    bool operator<(ObjectGuid const& o) const { return id < o.id; }
};
enum { INVENTORY_SLOT_BAG_0 = 255, INVENTORY_SLOT_ITEM_START = 23, INVENTORY_SLOT_BAG_START = 19, INVENTORY_SLOT_BAG_END = 23 };
enum { ITEM_CLASS_CONTAINER = 1, ITEM_CLASS_WEAPON = 2, ITEM_CLASS_ARMOR = 4, ITEM_CLASS_QUIVER = 11 };
struct ItemTemplate { uint32 GetClass() const { return ITEM_CLASS_WEAPON; } };
struct Item
{
    ObjectGuid guid; ItemTemplate tpl;
    ObjectGuid GetGUID() const { return guid; }
    ItemTemplate const* GetTemplate() const { return &tpl; }
    uint8 GetBagSlot() const { return 0; }
    uint32 GetSlot() const { return 0; }
    uint32 GetEntry() const { return 1; }
    uint32 GetCount() const { return 1; }
};
struct Bag { uint32 GetBagSize() const { return 0; } Item* GetItemByPos(uint32) { return nullptr; } };
struct Player
{
    std::vector<Item*> pack = std::vector<Item*>(16, nullptr);
    int reads = 0;
    Item* GetItemByPos(uint8, uint8 slot) { ++reads; return pack[slot - INVENTORY_SLOT_ITEM_START]; }
    Bag* GetBagByPos(uint8) { return nullptr; }
    ObjectGuid GetGUID() const { return ObjectGuid{7}; }
};
namespace TortoiseBots { inline uint8 BackpackSlotEnd(Player const*) { return INVENTORY_SLOT_ITEM_START + 16; } }
struct WorldPacket { template <class T> WorldPacket& operator<<(T const&) { return *this; } };
struct Trigger { int events = 0; void ExternalEvent(WorldPacket&, Player*) { ++events; } };
#include "forever/src/host/TbBagSignaturePure.h"
'''


class BagPoll(unittest.TestCase):
    def test_a_displaced_weapon_costs_one_full_scan_not_every_poll(self):
        moved = text("forever/src/host/TbHostMoved.h")
        loot = text("forever/src/host/TbLootHelpers.h")
        code = BAG_FAKES + moved[moved.index("namespace tbhost"):] + (
            "namespace tbhost { namespace loot {\n" + block(loot, "struct BotLootMemo")
            + "template <class TriggerType>\n" + block(loot, "inline void PollItemPush(") + "} }\n") + r'''
int main()
{
    Player bot; Trigger trigger; tbhost::loot::BotLootMemo memo;
    Item sword{{100}}, gun{{200}}, loot1{{300}}, loot2{{301}};
    bot.pack[0] = &sword;
    auto const poll = [&] { bot.reads = 0; tbhost::loot::PollItemPush(&bot, memo, trigger); return bot.reads; };
    poll();                                                   // the baseline
    bot.pack[1] = &gun;                                       // the host puts the displaced gun in the bags
    tbhost::hostmoved::Note(bot.GetGUID(), gun.guid);
    memo.bagItems.insert(gun.guid);
    poll();                                                   // the bags changed: a full read
    for (int i = 0; i < 5; ++i)
        if (int const reads = poll(); reads != 16) { std::printf("unchanged poll %d read %d slots\n", i, reads); return 1; }
    if (!tbhost::hostmoved::Is(bot.GetGUID(), gun.guid) || trigger.events) { std::puts("the move was lost"); return 2; }
    tbhost::hostmoved::Note(bot.GetGUID(), sword.guid);       // a new record with the same bags: one reconcile
    if (poll() != 32) { std::puts("a new record was not reconciled"); return 3; }
    if (poll() != 16) { std::puts("reconciled twice"); return 4; }
    bot.pack[1] = nullptr;                                    // equipped again: the changed bags prune it
    poll();
    if (tbhost::hostmoved::Is(bot.GetGUID(), gun.guid)) { std::puts("the gone item stayed"); return 5; }
    bot.pack[2] = &loot1; bot.pack[3] = &loot2;               // two pickups: one event a poll
    poll(); poll(); poll();
    if (trigger.events != 2) { std::printf("events %d\n", trigger.events); return 6; }
    return 0;
}
'''
        out = run(code)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)


class ActionText(unittest.TestCase):
    def test_old_text_is_never_handed_out_as_current(self):
        engine = text("ai/playerbot/strategy/Engine.cpp")
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        engine_h = text("ai/playerbot/strategy/Engine.h")
        clear = [line.strip() for line in engine_h.split("\n") if "void ClearLastAction()" in line]
        code = r'''
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include "ai/playerbot/policy/PerTurnPolicy.h"
using uint32 = std::uint32_t; using uint8 = std::uint8_t;
static uint32 g_now = 1000;
struct WorldTimer { static uint32 getMSTime() { return g_now; } };
struct Group {};
struct Player { Group* group = nullptr; Group* GetGroup() const { return group; } char const* GetName() const { return "bot"; } };
struct { bool logInGroupOnly = true; } sPlayerbotAIConfig;
struct { void outDetail(char const*, ...) {} } sLog;
#define CStrCompat(x) (x)
struct PlayerbotAI;
namespace ai { namespace botdiag { struct BotActionLog { static void Write(PlayerbotAI*, char const*, char const*, ...) {} }; } }
enum class BotState : uint8 { BOT_STATE_ALL = 2 };
struct Engine
{
    PlayerbotAI* ai = nullptr;
    std::string lastAction;
    ''' + (clear[0] if clear else "") + r'''
    void LogAction(const char* format, ...);
};
struct PlayerbotAI
{
    Player* bot = nullptr;
    Engine* engines[2] = {nullptr, nullptr};
    bool actionTextAsked = false;
    uint32 actionTextAskedMs = 0;
    Player* GetBot() const { return bot; }
    void NoteActionTextAsked();
    bool ActionTextAsked() const;
};
''' + block(engine, "void Engine::LogAction(") + block(ai, "void PlayerbotAI::NoteActionTextAsked()") + block(
            ai, "bool PlayerbotAI::ActionTextAsked() const") + r'''
int main()
{
    Player player; Group group; PlayerbotAI bot; bot.bot = &player;
    Engine calm, fight; calm.ai = fight.ai = &bot; bot.engines[0] = &calm; bot.engines[1] = &fight;
    auto const ask = [&](Engine& current) { bot.NoteActionTextAsked(); return current.lastAction; };

    player.group = &group;
    calm.LogAction("old-group-calm");
    fight.LogAction("old-group-fight");
    if (ask(calm).find("old-group-calm") == std::string::npos) { std::puts("a grouped bot lost its text"); return 1; }
    player.group = nullptr;
    g_now += 120000;                                          // solo, the window over
    calm.LogAction("solo-unread");
    if (!calm.lastAction.empty()) { std::printf("kept after suppression: %s\n", calm.lastAction.c_str()); return 2; }
    std::string const first = ask(calm);
    if (!first.empty() || !fight.lastAction.empty()) { std::printf("old text: %s%s\n", first.c_str(), fight.lastAction.c_str()); return 3; }
    calm.LogAction("watched");
    fight.LogAction("watched-fight");
    if (ask(calm).find("watched") == std::string::npos) { std::puts("the window keeps no text"); return 4; }
    g_now += 120000;                                          // the window over, the fight engine never logs again
    std::string const again = ask(fight);
    if (!again.empty()) { std::printf("old window handed out: %s\n", again.c_str()); return 5; }
    return 0;
}
'''
        out = run(code)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)


if __name__ == "__main__":
    unittest.main()
