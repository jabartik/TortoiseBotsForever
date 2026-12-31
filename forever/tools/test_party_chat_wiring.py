#!/usr/bin/env python3
"""Wiring pins for the party chat lines (player-led findings, 24 Dec).

The core cannot run without a server, so these pin the pieces in the source:

  1 the pure rules header exists and stays core-free
  2 the host switch is TortoiseBots.PartyChat.Enable, default off, in the code and the template
  3 LoadConfig runs on the config load and at world start, AddScripts once, all under the slice switch
  4 every line goes to party chat only, from a bot to the real players of a party with a real player
  5 the host uses the ai_playerbot_texts table through TbBotTexts, not a second catalog or a database read
  6 the tick reads the engine's drinking, healer and raiser facts
  7 rule 5: flee goes to debug, the dungeon release line changes, a handout speaks once
  8 rule 4: the loot loop asks the pure rule, never leaves an order/win/own free-for-all copy, leaves only
    for a real player who can take this item now, takes after 60 s and speaks the real command once per 60 s;
    a player's explicit order is read before the item loop (inside and after the 60 s window), clears that
    source's leave window, is scoped to one bot/object/order and dies with the object; the automatic won-roll
    pass has its own mark and never counts as an order
  9 the text loader reads the table for this switch too; 0 turns off the texts only; the loot rule has its own switch (LeaveQuestItems, off by default)
 10 the docs pages, manifest and changelog name the behaviour
"""
import pathlib
import re
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
HOST = ROOT / "forever/src/host"
PURE_H = HOST / "TbPartyChatPure.h"
HOST_H = HOST / "TbHostPartyChat.h"
HOST_CPP = HOST / "TbHostPartyChat.cpp"
BOT_TEXTS_H = HOST / "text/TbBotTexts.h"
BOT_TEXTS_CPP = HOST / "text/TbBotTexts.cpp"
SCRIPTS = ROOT / "forever/src/TbScripts.cpp"
CONF = ROOT / "forever/conf/tortoisebots.conf.dist"
MOVEMENT = ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp"
RELEASE = ROOT / "ai/playerbot/strategy/actions/ReleaseSpiritAction.h"
GIVE = ROOT / "ai/playerbot/strategy/actions/GiveItemAction.cpp"
LOOT = ROOT / "ai/playerbot/strategy/actions/LootAction.cpp"
ADD_LOOT = ROOT / "ai/playerbot/strategy/actions/AddLootAction.cpp"
LOOT_STACK = ROOT / "ai/playerbot/LootObjectStack.cpp"
LOOT_ROLL = ROOT / "ai/playerbot/strategy/actions/LootRollAction.cpp"
DOCS = ROOT / "docs"
DOC_PARTY_CHAT = DOCS / "play/party-chat.md"
DOC_SETTINGS = DOCS / "server/settings/party.md"
DOC_FEATURES = DOCS / "play/features.md"
DOC_CONFIG = DOCS / "server/configuration.md"
DOC_MANIFEST = DOCS / "manifest.yaml"


def read(path):
    return path.read_text(encoding="utf-8")


def function_body(source, name):
    match = re.search(r"^[A-Za-z_][^\n;{}]*\b" + re.escape(name) + r"\s*\([^)]*\)\s*(?:const\s*)?\{", source, re.M)
    if not match:
        raise AssertionError(f"function {name} not found")
    start = source.index("{", match.end() - 1)
    depth = 0
    for index in range(start, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    raise AssertionError(f"unbalanced body of {name}")


class PartyChatWiring(unittest.TestCase):
    def test_owned_low_mana_bot_reports_missing_water_once_per_ten_minutes(self):
        host = read(HOST_CPP)
        process = function_body(host, "ProcessGroup")
        self.assertIn("ReportMissingWater(member, ai, facts, groupFacts, nowMs)", process)
        notice = function_body(host, "ReportMissingWater")
        for guard in ("!facts.alive", "!facts.usesMana", "facts.inCombat", "facts.drinkingNow",
                      "facts.manaPct >= 40", "BotCheatMask::item", "IsOwnedBot(", "IsPoolBot(",
                      "BotLedRunLeadOfParty(", "IsGroupMemberNearInCombat("):
            self.assertIn(guard, notice)
        inventory = notice.index('"inventory items", "drink"')
        self.assertLess(notice.index("nowMs - last->second < kMissingWaterRepeatMs"), inventory)
        self.assertRegex(host, r"kMissingWaterRepeatMs\s*=\s*600000\b")
        self.assertLess(inventory, notice.index("SayPartyLine("))
        self.assertIn("bool const running = run::BotInRunningRun(member)", notice)
        self.assertIn("PartyWaterMage(group, member)", notice)
        self.assertIn("trade me water after the run", notice)
        self.assertIn("Please trade me water.", notice)
        self.assertIn(".bot service ", notice)
        self.assertIn(" conjure water.", notice)
        self.assertIn("!running && upkeep::IsEnabled()", notice)
        self.assertIn(".bot maintenance", notice)
        self.assertIn("server owner enables maintenance", notice)
        self.assertRegex(notice, r"(?s)if \(SayPartyLine\([^;]+\)\s+s_missingWaterMs\[guid\] = nowMs;")
        mage = function_body(host, "PartyWaterMage")
        self.assertIn("member->HasSpell(row.spellId)", mage)
        self.assertIn("kConjureWaterRanks", mage)
        self.assertIn("IsBotPlayer(member)", mage)

    def test_pure_header_exists_and_is_core_free(self):
        self.assertTrue(PURE_H.is_file(), "TbPartyChatPure.h is missing")
        text = read(PURE_H)
        for forbidden in ("Player.h", "Config.h", "ObjectMgr.h", "WorldSession.h", "Common.h", "Define.h"):
            self.assertNotIn(forbidden, text, f"TbPartyChatPure.h must stay core-free ({forbidden})")

    def test_switch_defaults_off_in_code_and_template(self):
        self.assertTrue(HOST_CPP.is_file(), "TbHostPartyChat.cpp is missing")
        host = read(HOST_CPP)
        self.assertIn('sConfigMgr->GetBoolDefault("TortoiseBots.PartyChat.Enable", false, true)', host)
        conf = read(CONF)
        self.assertIn("TortoiseBots.PartyChat.Enable = 0", conf)
        block = re.search(r"#\s+TortoiseBots\.PartyChat\.Enable\n(.*?)\n\n", conf, re.S)
        self.assertIsNotNone(block, "the party chat key is not documented in the template")
        self.assertRegex(block.group(1), r"Default:\s+0\b")

    def test_scripts_wire_under_the_slice_switch(self):
        lines = read(SCRIPTS).splitlines()
        loads = [i for i, line in enumerate(lines) if "TortoiseBots::partychat::LoadConfig();" in line]
        self.assertEqual(len(loads), 2, "LoadConfig must run on the config load and at world start")
        added = [i for i, line in enumerate(lines) if "TortoiseBots::partychat::AddScripts();" in line]
        self.assertEqual(len(added), 1, "AddScripts must be wired once")
        for index in loads + added:
            guard = ""
            for before in range(index, -1, -1):
                if lines[before].lstrip().startswith("#if"):
                    guard = lines[before]
                    break
            self.assertIn("TORTOISEBOTS_SLICE1", guard, f"line {index + 1} must sit under the slice switch")

    def test_lines_are_party_chat_to_real_players_only(self):
        host = read(HOST_CPP)
        self.assertIn("CHAT_MSG_PARTY", host)
        for forbidden in ("CHAT_MSG_RAID", "CHAT_MSG_WHISPER", "CHAT_MSG_SAY", "CHAT_MSG_YELL",
                          "CHAT_MSG_CHANNEL", "->Whisper(", "->Say(", "->Yell(", "BroadcastPacket"):
            self.assertNotIn(forbidden, host, f"the party chat lines must never use {forbidden}")
        say = function_body(host, "SayPartyLine")
        self.assertIn("GroupFactsOf(", say)
        self.assertIn("LineAllowed(", say)
        self.assertIn("IsBotPlayer(", say)
        facts = function_body(host, "GroupFactsOf")
        self.assertIn("hasRealPlayer", facts)
        self.assertIn("IsBotPlayer(", facts)
        self.assertIn("isRaidGroup()", facts)
        self.assertIn("GetMembersCount()", facts)
        # An instance battleground gets nothing, like the raid chat calls.
        self.assertIn("IsBattlegroundOrArena()", host)

    def test_text_comes_from_the_bot_text_table(self):
        host = read(HOST_CPP)
        self.assertIn("if (!s_enabled)", host, "Text must answer empty when the sleep switch is off")
        self.assertNotIn("bool Enabled()", host, "the unused switch reader is gone")
        self.assertIn("bottexts::GetModule(", host)
        self.assertNotIn("TbTextCatalog.h", host)
        self.assertNotIn("Database", host)
        self.assertNotIn("QueryResult", host)
        self.assertIn("SayToParty(", host, "the host reuses the engine's party-chat sender")
        self.assertNotIn("TellPlayer", host, "the host never whispers these lines")

    def test_tick_reads_engine_facts(self):
        host = read(HOST_CPP)
        for needle in ("HasSeatedMeal(true)", "IsHeal(", "MemberKnowsOocResurrection(",
                       "PlayerbotAIStorage::Instance().GetAI(", "GetPower(POWER_MANA)"):
            self.assertIn(needle, host, f"TbHostPartyChat.cpp missing {needle}")
        self.assertIn("pure::DecideDrink(", host)
        self.assertIn("pure::ConsumeReady(", host)
        self.assertIn("pure::DecideDeath(", host)
        # M2: a real player is judged by class and spell book, or by a resurrection item; the shared legacy
        # function is only asked for bots.
        self.assertIn("RealPlayerKnowsRaiseSpell(", host)
        self.assertIn("GetSpellMap()", host)
        self.assertIn("RaiseSpellForClass(", host)
        self.assertIn("CarriesResurrectItem(", host)
        self.assertIn("SPELL_EFFECT_RESURRECT", host)
        self.assertIn("IsBotPlayer(member) ? h3::MemberKnowsOocResurrection(member) : RealPlayerKnowsRaiseSpell(member)", host)

    def test_healer_lines_share_one_limit_per_group(self):
        host = read(HOST_CPP)
        self.assertIn("pure::GroupLog said;", host, "the shared limit lives with the group, not with the bot")
        tick = function_body(host, "ProcessGroup")
        # A raid's healers are asked lowest mana first, so the one line goes to the neediest.
        self.assertIn("pure::OrderByNeed(asked, groupFacts,", tick)
        self.assertIn("for (Player* member : asked)", tick)
        self.assertIn("pure::GroupLineFree(groupState.said, kind, speaker, nowMs)", tick)
        self.assertIn("pure::NoteGroupLine(groupState.said, kind, speaker, nowMs)", tick)
        self.assertIn("pure::ConsumeReady(groupState.ready, readings, groupState.said, nowMs)", tick)
        self.assertIn("pure::NoteGroupLine(groupState.said, pure::LineKind::HealerReady, speakerGuid, nowMs)", tick)

    def test_rule5_odd_lines(self):
        movement = read(MOVEMENT)
        at = movement.index('"Nowhere to flee"')
        line = movement[movement.rfind("\n", 0, at) + 1:movement.find("\n", at)]
        self.assertIn("TellDebug(", line)
        self.assertNotIn("TellError(", line)

        release = read(RELEASE)
        self.assertIn("IsDungeon()", release)
        self.assertIn("party_chat_release_entrance", release)
        self.assertIn("InstanceEntranceKnown()", release)
        self.assertIn("RepopZoneSafe(", release)

        give = read(GIVE)
        self.assertIn("host/TbHostPartyChat.h", give)
        self.assertNotIn('"Got "', give)
        self.assertIn("HandoutLineDue(", give)
        self.assertIn("party_chat_handout", give)
        self.assertIn("TellPlayerNoFacing(", give)

    def test_rule4_loot_protection_is_wired_generically(self):
        loot = read(LOOT)
        self.assertIn("host/TbHostPartyChat.h", loot)
        self.assertIn("DecideQuestLoot(", loot)
        self.assertIn("bool const playerCanTake = TortoiseBots::partychat::LeavesQuestItems() && !lootFacts.explicitOrder &&", loot)
        self.assertIn("SayPartyLine(", loot)
        self.assertIn("kPlayerLootYd", loot)
        self.assertIn("GetStartQuest()", loot)
        self.assertIn("ITEM_CLASS_QUEST", loot)
        self.assertIn("ITEM_CLASS_KEY", loot)
        self.assertIn("IsNeededForQuest(", loot)
        self.assertIn("GetUiTypeForPlayer(", loot)
        self.assertIn("LOOT_SLOT_TYPE_OWNER", loot)
        self.assertIn("CanStoreNewItem(", loot)
        self.assertIn("IsWithinLOSInMapCompat(", loot)
        self.assertIn("LeftItemForPlayer(", loot)
        self.assertIn("LeftItemForPlayerDue(", loot)
        self.assertIn("ClearLeftItemForPlayer(", loot)
        self.assertIn("LootLineDue(", loot)
        self.assertNotIn("5397", loot, "the gunpowder case must be general, not a hardcoded item id")
        self.assertNotIn("Defias", loot)
        # The facts carry H1/H3/M3 and the 60 s leave expiry into the pure rule.
        for needle in ("lootFacts.explicitOrder = commanderOrder || playerOrdered", "lootFacts.wonItem = isWonItem",
                       "lootFacts.personalCopy = slotIsFfa", "lootFacts.leftForPlayerExpired ="):
            self.assertIn(needle, loot)
        # The leave-for-player branch skips the item (continue) before it is taken.
        body = loot[loot.index("bool StoreLootAction::Execute"):]
        at = body.index("DecideQuestLoot(")
        tail = body[at:]
        self.assertIn("LeaveForPlayer", tail)
        self.assertIn("continue;", tail)
        self.assertIn("TakeAndTell", tail)
        # The line is said only when the item reached the bags, and at most once per bot in 60 s.
        self.assertIn("bool const reachedBags = countAfter > countBefore", tail)
        self.assertIn("if (reachedBags)", tail)
        self.assertIn("lastLootLineAt", loot)

    def test_player_order_takes_quest_item_and_marks_are_scoped(self):
        # D1/N1: the player-order mark is read before the item loop, so a chat "loot" order
        # takes the quest/key item inside and after the 60 s leave window; the automatic
        # won-roll pass has its own mark; marks are per bot, per object, one window, and
        # cleared when the object is gone.
        source = read(LOOT_STACK)
        has_won_mark = "NoteWonLootFetch" in source
        methods = [
            ("bool", "IsAbandoned", "(ObjectGuid guid)"),
            ("void", "LeftItemForPlayer", "(ObjectGuid guid, uint32 itemId)"),
            ("bool", "LeftItemForPlayerDue", "(ObjectGuid guid, uint32 itemId)"),
            ("void", "NotePlayerOrder", "(ObjectGuid guid)"),
            ("bool", "TakePlayerOrder", "(ObjectGuid guid)"),
        ]
        if "LootObjectStack::Dequeue" in source:
            methods.append(("void", "Dequeue", "(ObjectGuid guid)"))
        methods.append(("void", "Remove", "(ObjectGuid guid)"))
        if has_won_mark:
            methods += [
                ("void", "NoteWonLootFetch", "(ObjectGuid guid)"),
                ("bool", "TakeWonLootFetch", "(ObjectGuid guid)"),
            ]
        members = "\n\n".join(
            f"    {ret} {name}{params} {function_body(source, name)}" for ret, name, params in methods)
        won_field = "    std::map<ObjectGuid, time_t> wonLootFetches;\n" if has_won_mark else ""
        won_note = "stack.NoteWonLootFetch(guid);" if has_won_mark else \
            "stack.NotePlayerOrder(guid); // old automatic pass"
        won_used_up = """
        if (stack.TakeWonLootFetch(guid))
        {
            std::printf("FAIL: the won-roll fetch mark survived its window\\n");
            return 1;
        }""" if has_won_mark else ""
        won_gone = """
    {
        StubStack stack;
        ObjectGuid guid;
        guid.raw = 8;
        stack.NoteWonLootFetch(guid);
        stack.Remove(guid);
        if (stack.TakeWonLootFetch(guid))
        {
            std::printf("FAIL: a won-roll fetch mark outlived its removed object\\n");
            return 1;
        }
    }""" if has_won_mark else ""

        store = function_body(read(LOOT), "StoreLootAction::Execute")
        loop_at = store.index("for (uint8 i = 0; i < items; ++i)")
        early = re.findall(
            r"^\s*(bool const playerOrdered = lootStack->TakePlayerOrder\(guid\);|bool const wonLootFetch = lootStack->TakeWonLootFetch\(guid\);)\s*$",
            store[:loop_at], re.M)
        early_code = "\n    ".join(line.strip() for line in early) if early else \
            "bool const playerOrdered = false; // old code: the marks were read after the item loop\n" \
            "    bool const wonLootFetch = false;"
        decision_begin = store.index("if (IsQuestOrDungeonKeyItem(bot, ai, proto, dungeonMap))")
        decision_end = store.index("Player* master = ai->GetMaster();", decision_begin)
        decision = store[decision_begin:decision_end].rstrip()

        # Compile and run the extracted stack marks and the real StoreLootAction item decision.
        cpp = """
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <map>
#include <set>
#include <utility>
#include "forever/src/host/TbPartyChatPure.h"
#include "ai/playerbot/policy/loot/LootRollPolicy.h"

using uint32 = uint32_t;
using namespace ai;

struct ObjectGuid {
    uint64_t raw = 0;
    bool IsEmpty() const { return raw == 0; }
    bool operator<(ObjectGuid const& other) const { return raw < other.raw; }
};

struct LootTarget {
    ObjectGuid guid;
    LootTarget(ObjectGuid g, bool = false) : guid(g) {}
    bool operator<(LootTarget const& other) const { return guid < other.guid; }
};
struct LootTargetList : std::set<LootTarget> {};

static time_t g_now = 1000;
static time_t FakeTime() { return g_now; }
#define time(x) FakeTime()

struct StubStack
{
    static constexpr uint32 MAX_APPROACH_FAILURES = 3;
    static constexpr time_t APPROACH_FAILURE_TTL = 120;
    LootTargetList availableLoot;
    std::map<ObjectGuid, std::pair<uint32, time_t> > approachFailures;
    std::map<ObjectGuid, time_t> playerOrders;
    std::map<ObjectGuid, time_t> wonLootHolds;
    std::map<ObjectGuid, std::map<uint32, time_t> > playerLeaves;
""" + won_field + members + """
};

struct Player { std::string GetName() const { return "bot"; } };
struct PlayerbotAI {};
struct ItemTemplate {};
struct Loot {};
struct WorldObject {};
struct Group {};
struct LogStub { template <class... A> void outDebug(const char*, A...) {} };
static LogStub sLog;

namespace TortoiseBots { namespace partychat {
static bool g_leavesQuestItems = true;
static bool LeavesQuestItems() { return g_leavesQuestItems; }
} }
static bool g_playerCanTake = true;
static bool IsQuestOrDungeonKeyItem(Player*, PlayerbotAI*, ItemTemplate*, bool) { return true; }
static bool RealPartyPlayerCanTakeItem(Player*, WorldObject*, Group*, Loot*, uint8_t, uint32, uint32)
{
    return g_playerCanTake;
}

struct WindowOut { bool took = false; bool left = false; bool announce = false; };

static WindowOut RunWindow(StubStack* lootStack, ObjectGuid guid, uint32 itemid,
    bool commanderOrder, bool isWonItem, bool slotIsFfa)
{
    WindowOut out;
    Player botObj;
    Player* bot = &botObj;
    PlayerbotAI* ai = nullptr;
    ItemTemplate* proto = nullptr;
    bool dungeonMap = false;
    TortoiseBots::partychat::pure::GroupFacts lootGroupFacts;
    lootGroupFacts.hasRealPlayer = true;
    lootGroupFacts.members = 5;
    WorldObject* lootSource = nullptr;
    Group* lootGroup = nullptr;
    Loot* loot = nullptr;
    uint8_t itemindex = 0;
    uint32 itemcount = 1;
    bool leftAnyForPlayer = false;
    bool announceQuestItem = false;
    """ + early_code + """
    (void)playerOrdered;
    (void)wonLootFetch;
    for (int pass = 0; pass < 1; ++pass)
    {
        """ + decision + """
        out.took = true;
    }
    out.left = leftAnyForPlayer;
    out.announce = announceQuestItem;
    return out;
}

int main()
{
    {
        // Order inside the 60 s leave window: the item is taken, not left again.
        StubStack stack;
        ObjectGuid left;
        left.raw = 1;
        ObjectGuid other;
        other.raw = 2;
        g_now = 1000;
        stack.LeftItemForPlayer(left, 5000);
        stack.LeftItemForPlayer(other, 6000);
        if (!stack.IsAbandoned(left))
        {
            std::printf("FAIL setup: the leave window is not active\\n");
            return 1;
        }
        stack.NotePlayerOrder(left);
        if (stack.IsAbandoned(left))
        {
            std::printf("FAIL: a player's order did not clear the source's leave window\\n");
            return 1;
        }
        if (!stack.IsAbandoned(other))
        {
            std::printf("FAIL: a player's order cleared another source's leave window\\n");
            return 1;
        }
        WindowOut w = RunWindow(&stack, left, 5000, false, false, false);
        if (w.left || !w.took)
        {
            std::printf("FAIL: an order inside the 60 s window left the quest item for the player\\n");
            return 1;
        }
    }
    {
        // Order after the 60 s leave window: still taken (the order erases the expired entry).
        StubStack stack;
        ObjectGuid guid;
        guid.raw = 3;
        g_now = 1000;
        stack.LeftItemForPlayer(guid, 5001);
        g_now = 1060;
        if (!stack.LeftItemForPlayerDue(guid, 5001))
        {
            std::printf("FAIL setup: the leave window is not over\\n");
            return 1;
        }
        stack.NotePlayerOrder(guid);
        WindowOut w = RunWindow(&stack, guid, 5001, false, false, false);
        if (w.left || !w.took)
        {
            std::printf("FAIL: an order after the 60 s window left the quest item for the player\\n");
            return 1;
        }
    }
    {
        // The automatic won-roll pass is not a player order: the quest item stays for the player.
        StubStack stack;
        ObjectGuid guid;
        guid.raw = 4;
        g_now = 2000;
        """ + won_note + """
        WindowOut w = RunWindow(&stack, guid, 5002, false, false, false);
        if (!w.left || w.took)
        {
            std::printf("FAIL: the automatic won-roll pass took a quest item the player could take\\n");
            return 1;
        }""" + won_used_up + """
    }
    {
        // Two bots: only the bot that got the order takes the quest item.
        StubStack ordered;
        StubStack plain;
        ObjectGuid guid;
        guid.raw = 5;
        g_now = 3000;
        ordered.NotePlayerOrder(guid);
        WindowOut a = RunWindow(&ordered, guid, 5003, false, false, false);
        WindowOut b = RunWindow(&plain, guid, 5003, false, false, false);
        if (a.left || !a.took)
        {
            std::printf("FAIL: the ordered bot left the quest item\\n");
            return 1;
        }
        if (!b.left || b.took)
        {
            std::printf("FAIL: a bot without the order took the quest item\\n");
            return 1;
        }
    }
    {
        // The mark is per object and used up by the one window it ordered.
        StubStack stack;
        ObjectGuid x;
        x.raw = 6;
        ObjectGuid y;
        y.raw = 7;
        g_now = 4000;
        stack.NotePlayerOrder(x);
        WindowOut onOther = RunWindow(&stack, y, 5004, false, false, false);
        if (!onOther.left || onOther.took)
        {
            std::printf("FAIL: an order on one object coloured another object\\n");
            return 1;
        }
        WindowOut onOrdered = RunWindow(&stack, x, 5005, false, false, false);
        if (onOrdered.left || !onOrdered.took)
        {
            std::printf("FAIL: the order did not take its own object's quest item\\n");
            return 1;
        }
        WindowOut again = RunWindow(&stack, x, 5006, false, false, false);
        if (!again.left || again.took)
        {
            std::printf("FAIL: one order covered a second window on the same object\\n");
            return 1;
        }
    }
    {
        // The mark is used up when the object is removed (gone).
        StubStack stack;
        ObjectGuid guid;
        guid.raw = 8;
        g_now = 5000;
        stack.NotePlayerOrder(guid);
        stack.Remove(guid);
        WindowOut w = RunWindow(&stack, guid, 5007, false, false, false);
        if (!w.left || w.took)
        {
            std::printf("FAIL: an order outlived its removed object\\n");
            return 1;
        }
    }""" + won_gone + """
    std::printf("OK\\n");
    return 0;
}
"""
        with tempfile.NamedTemporaryFile("w", suffix=".cpp", delete=False) as f:
            f.write(cpp)
            src_path = f.name
        exe_path = src_path[:-4]
        try:
            with subprocess.Popen(["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", str(ROOT),
                                   src_path, "-o", exe_path],
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) as build:
                out = build.communicate(timeout=60)[0]
                self.assertEqual(build.returncode, 0, out)
            with subprocess.Popen([exe_path], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) as run:
                out = run.communicate(timeout=60)[0]
                self.assertEqual(run.returncode, 0, out)
                self.assertIn("OK", out)
        finally:
            pathlib.Path(src_path).unlink(missing_ok=True)
            pathlib.Path(exe_path).unlink(missing_ok=True)

        # The window reads and consumes the player-order mark once, before the item loop, and
        # reuses it for the window-end verdict; the automatic won-roll pass marks its own way.
        self.assertIn("bool const playerOrdered = lootStack->TakePlayerOrder(guid);", store[:loop_at])
        self.assertIn("bool const wonLootFetch = lootStack->TakeWonLootFetch(guid);", store[:loop_at])
        self.assertNotIn("TakePlayerOrder(guid)", store[loop_at:],
                         "the mark must be read before the item loop, not after it")
        self.assertIn("if (playerOrder)\n        lootStack->NotePlayerOrder(guid);", read(ADD_LOOT),
                      "the chat loot order sets the player-order mark before the bot reaches the window")
        self.assertIn("DecideAfterLootWindow(false, itemsTaken || gold, playerOrdered || wonLootFetch)", store)
        self.assertIn("lootFacts.explicitOrder = commanderOrder || playerOrdered", store)
        roll = function_body(read(LOOT_ROLL), "ServicePendingWonLoot")
        at = roll.index("if (hireMayLoot && (!itr->queuedForLoot || explicitPlayerOrder))")
        block = roll[at:roll.index("bool const added = lootStack->Add(", at)]
        self.assertIn("if (explicitPlayerOrder)", block)
        self.assertIn("lootStack->NotePlayerOrder(itr->lootGuid);", block)
        self.assertIn("lootStack->NoteWonLootFetch(itr->lootGuid);", block)
        self.assertLess(block.index("if (explicitPlayerOrder)"), block.index("NotePlayerOrder"))
        self.assertLess(block.index("NotePlayerOrder"), block.index("NoteWonLootFetch"))

    def test_loot_order_survives_open_full_path(self):
        # D5: one full path with the real functions: order -> queue -> open succeeds -> loot
        # response -> item in the bot's bag, for a corpse and a chest, inside and after the
        # 60 s leave window; the automatic won-roll fetch beside a quest item leaves it for the
        # player; an empty ordered/won-roll window is no 120 s ban; a second bot without an
        # order leaves the item. Core calls faked: OpenWindow/cast (the extracted open step of
        # OpenLootAction::Execute is run, which performs the stack operation), ReadWindow,
        # SlotFacts, WonLootSlot, RealPartyPlayerCanTakeItem, IsQuestOrDungeonKeyItem and
        # Autostore (the fake puts the taken item in the bot's bag).
        loot = read(LOOT)
        loot_stack = read(LOOT_STACK)
        stack_header = read(ROOT / "ai/playerbot/LootObjectStack.h")
        store = function_body(loot, "StoreLootAction::Execute")
        open_exec = function_body(loot, "OpenLootAction::Execute")

        has_dequeue = "LootObjectStack::Dequeue" in loot_stack
        methods = [
            ("bool", "IsAbandoned", "(ObjectGuid guid)"),
            ("void", "ForgetFailures", "(ObjectGuid guid)"),
            ("void", "Abandon", "(ObjectGuid guid)"),
            ("void", "LeftItemForPlayer", "(ObjectGuid guid, uint32 itemId)"),
            ("bool", "LeftItemForPlayerDue", "(ObjectGuid guid, uint32 itemId)"),
            ("void", "ClearLeftItemForPlayer", "(ObjectGuid guid, uint32 itemId)"),
            ("void", "NotePlayerOrder", "(ObjectGuid guid)"),
            ("bool", "TakePlayerOrder", "(ObjectGuid guid)"),
            ("void", "NoteWonLootFetch", "(ObjectGuid guid)"),
            ("bool", "TakeWonLootFetch", "(ObjectGuid guid)"),
            ("bool", "Add", "(ObjectGuid guid, bool playerOrder)"),
            ("void", "Remove", "(ObjectGuid guid)"),
            ("void", "Clear", "()"),
        ]
        if has_dequeue:
            methods.insert(-1, ("void", "Dequeue", "(ObjectGuid guid)"))
        if "LootObjectStack::HasPlayerOrder" in loot_stack:
            methods.append(("bool", "HasPlayerOrder", "(ObjectGuid guid) const"))
        members = "\n\n".join(
            f"    {ret} {name}{params} {function_body(loot_stack, name)}" for ret, name, params in methods)

        loop_at = store.index("for (uint8 i = 0; i < items; ++i)")
        early = re.findall(
            r"^\s*(bool const playerOrdered = lootStack->TakePlayerOrder\(guid\);|bool const wonLootFetch = lootStack->TakeWonLootFetch\(guid\);)\s*$",
            store[:loop_at], re.M)
        early_code = "\n        ".join(line.strip() for line in early)

        decision_begin = store.index("if (IsQuestOrDungeonKeyItem(bot, ai, proto, dungeonMap))")
        decision_end = store.index("Player* master = ai->GetMaster();", decision_begin)
        decision = store[decision_begin:decision_end].rstrip()

        end_begin = store.index("if (leftAnyForPlayer)")
        end_marker = "lootStack->Remove(guid);"
        end_end = store.index(end_marker, end_begin) + len(end_marker)
        end_block = store[end_begin:end_end].rstrip()

        open_begin = open_exec.index("ai::OpenLootEnd const end = ")
        open_marker = "return end.answer;"
        open_end = open_exec.index("}", open_exec.index(open_marker, open_begin)) + 1
        open_block = open_exec[open_begin:open_end]

        cpp = """
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "forever/src/host/TbPartyChatPure.h"
#include "ai/playerbot/policy/loot/LootWindowPolicy.h"
#include "ai/playerbot/policy/loot/LootRollPolicy.h"

using uint32 = uint32_t;
using namespace ai;

struct ObjectGuid {
    uint64_t raw = 0;
    bool gameObject = false;
    bool IsEmpty() const { return raw == 0; }
    bool operator<(ObjectGuid const& other) const { return raw < other.raw; }
};

static time_t g_now = 1000;
static time_t FakeTime() { return g_now; }
#define time(x) FakeTime()

struct Player {
    std::vector<uint32> bag;
    ObjectGuid GetGUID() const { return ObjectGuid(); }
    std::string GetName() const { return "bot"; }
};

struct LootTarget {
    ObjectGuid guid;
    time_t asOfTime;
    bool playerOrder;
    LootTarget(ObjectGuid g, bool order = false) : guid(g), asOfTime(FakeTime()), playerOrder(order) {}
    bool operator<(LootTarget const& other) const { return guid < other.guid; }
};
struct LootTargetList : std::set<LootTarget> {};
struct LootObject { ObjectGuid guid; bool IsEmpty() const { return guid.IsEmpty(); } };

namespace TortoiseBots {
inline bool HireMayLoot(bool, bool) { return true; }
struct HireLifecycle {
    static HireLifecycle& Instance() { static HireLifecycle lifecycle; return lifecycle; }
    bool IsHired(ObjectGuid) { return false; }
};
}
namespace tbhost {
inline unsigned long long GuidKey(ObjectGuid const&) { return 0; }
}
struct ConfigStub { bool hireLoot = true; } sPlayerbotAIConfig;
static const uint32 MAX_LOOT_OBJECT_COUNT = 10;

struct StubStack
{
    static constexpr uint32 MAX_APPROACH_FAILURES = 3;
    static constexpr time_t APPROACH_FAILURE_TTL = 120;
    Player* bot = nullptr;
    LootTargetList availableLoot;
    std::map<ObjectGuid, std::pair<uint32, time_t> > approachFailures;
    std::map<ObjectGuid, time_t> playerOrders;
    std::map<ObjectGuid, time_t> wonLootFetches;
    std::map<ObjectGuid, time_t> wonLootHolds;
    std::map<ObjectGuid, std::map<uint32, time_t> > playerLeaves;

    bool Contains(ObjectGuid guid) const { return availableLoot.find(LootTarget(guid)) != availableLoot.end(); }
    std::vector<LootObject> OrderByDistance(float = 0) { return {}; }

""" + members + """
};

struct LootTargetSlot { LootObject value; void Set(LootObject const& v) { value = v; } };
struct ContextStub {
    LootTargetSlot slot;
    template <class T> LootTargetSlot* GetValue(char const*) { return &slot; }
};

static bool RunOpenStep(StubStack* lootStack, ObjectGuid lootGuid, bool result, bool refused, ContextStub* context)
{
    const char* refusal = refused ? "refused" : nullptr;
    (void)refusal;
""" + open_block + """
    return false;
}

struct PlayerbotAI {};
struct ItemTemplate {};
struct Loot {};
struct WorldObject {};
struct Group {};
struct LogStub { template <class... A> void outDebug(const char*, A...) {} };
static LogStub sLog;

namespace TortoiseBots { namespace partychat {
static bool g_leavesQuestItems = true;
static bool LeavesQuestItems() { return g_leavesQuestItems; }
} }
static bool g_playerCanTake = true;
static bool g_isQuestOrKey = true;
static bool IsQuestOrDungeonKeyItem(Player*, PlayerbotAI*, ItemTemplate*, bool) { return g_isQuestOrKey; }
static bool RealPartyPlayerCanTakeItem(Player*, WorldObject*, Group*, Loot*, uint8_t, uint32, uint32)
{
    return g_playerCanTake;
}

struct ItemRow { uint32 itemid; bool isWonItem; bool isQuestOrKey; bool playerCanTake; };
struct WindowResult { std::vector<uint32> taken; bool announced = false; };

static WindowResult RunWindow(StubStack* lootStack, ObjectGuid guid, std::vector<ItemRow> const& rows,
    uint32 gold, Player* bot)
{
    PlayerbotAI* ai = nullptr;
    ItemTemplate* proto = nullptr;
    bool dungeonMap = false;
    TortoiseBots::partychat::pure::GroupFacts lootGroupFacts;
    lootGroupFacts.hasRealPlayer = true;
    lootGroupFacts.members = 5;
    WorldObject* lootSource = nullptr;
    Group* lootGroup = nullptr;
    Loot* loot = nullptr;
    bool commanderOrder = false;
    bool slotIsFfa = false;
    bool leftAnyForPlayer = false;
    uint32 itemsTaken = 0;
        """ + early_code + """
    WindowResult out;
    for (uint8_t i = 0; i < rows.size(); ++i)
    {
        uint32 itemid = rows[i].itemid;
        uint32 itemcount = 1;
        uint8_t itemindex = i;
        bool const isWonItem = rows[i].isWonItem;
        bool announceQuestItem = false;
        g_isQuestOrKey = rows[i].isQuestOrKey;
        g_playerCanTake = rows[i].playerCanTake;
        """ + decision + """
        // Core take faked: HandleAutostoreLootItemOpcode puts the item in the bag.
        out.taken.push_back(itemid);
        bot->bag.push_back(itemid);
        ++itemsTaken;
        if (lootStack)
            lootStack->ClearLeftItemForPlayer(guid, itemid);
        if (announceQuestItem)
            out.announced = true;
    }
    """ + end_block + """
    return out;
}

static bool BagHas(Player const& bot, uint32 itemid)
{
    for (uint32 id : bot.bag)
        if (id == itemid)
            return true;
    return false;
}

int main()
{
    {
        // Corpse, player order inside the 60 s leave window.
        StubStack stack;
        Player bot;
        stack.bot = &bot;
        ObjectGuid guid;
        guid.raw = 11;
        g_now = 1000;
        stack.LeftItemForPlayer(guid, 5001);
        g_now = 1010;
        if (!stack.IsAbandoned(guid))
        {
            std::printf("FAIL setup: the corpse leave window is not active\\n");
            return 1;
        }
        stack.NotePlayerOrder(guid);
        bool const added = stack.Add(guid, true);
        if (!added || !stack.Contains(guid))
        {
            std::printf("FAIL setup: the ordered corpse did not enter the queue\\n");
            return 1;
        }
        ContextStub context;
        if (!RunOpenStep(&stack, guid, true, false, &context))
        {
            std::printf("FAIL: the corpse open step failed\\n");
            return 1;
        }
        RunWindow(&stack, guid, {{5001, false, true, true}}, 0, &bot);
        if (!BagHas(bot, 5001))
        {
            std::printf("FAIL: an ordered quest item on a corpse inside the 60 s window stayed on the corpse\\n");
            return 1;
        }
        if (stack.IsAbandoned(guid) || stack.LeftItemForPlayerDue(guid, 5001))
        {
            std::printf("FAIL: the ordered corpse item was left for the player\\n");
            return 1;
        }
        if (stack.TakePlayerOrder(guid))
        {
            std::printf("FAIL: the order mark survived its handled window\\n");
            return 1;
        }
    }
    {
        // Corpse, player order after the 60 s leave window.
        StubStack stack;
        Player bot;
        stack.bot = &bot;
        ObjectGuid guid;
        guid.raw = 12;
        g_now = 1000;
        stack.LeftItemForPlayer(guid, 5002);
        g_now = 1060;
        if (!stack.LeftItemForPlayerDue(guid, 5002))
        {
            std::printf("FAIL setup: the corpse leave window is not over\\n");
            return 1;
        }
        stack.NotePlayerOrder(guid);
        if (!stack.Add(guid, true))
        {
            std::printf("FAIL setup: the ordered corpse did not enter the queue\\n");
            return 1;
        }
        ContextStub context;
        RunOpenStep(&stack, guid, true, false, &context);
        RunWindow(&stack, guid, {{5002, false, true, true}}, 0, &bot);
        if (!BagHas(bot, 5002))
        {
            std::printf("FAIL: an ordered quest item on a corpse after the 60 s window stayed on the corpse\\n");
            return 1;
        }
        if (stack.IsAbandoned(guid))
        {
            std::printf("FAIL: the ordered corpse window ended abandoned\\n");
            return 1;
        }
    }
    {
        // Chest, player order inside the 60 s leave window.
        StubStack stack;
        Player bot;
        stack.bot = &bot;
        ObjectGuid guid;
        guid.raw = 13;
        guid.gameObject = true;
        g_now = 1000;
        stack.LeftItemForPlayer(guid, 5003);
        g_now = 1010;
        stack.NotePlayerOrder(guid);
        if (!stack.Add(guid, true))
        {
            std::printf("FAIL setup: the ordered chest did not enter the queue\\n");
            return 1;
        }
        ContextStub context;
        RunOpenStep(&stack, guid, true, false, &context);
        RunWindow(&stack, guid, {{5003, false, true, true}}, 0, &bot);
        if (!BagHas(bot, 5003))
        {
            std::printf("FAIL: an ordered quest item on a chest inside the 60 s window stayed on the chest\\n");
            return 1;
        }
    }
    {
        // Chest, player order after the 60 s leave window.
        StubStack stack;
        Player bot;
        stack.bot = &bot;
        ObjectGuid guid;
        guid.raw = 14;
        guid.gameObject = true;
        g_now = 1000;
        stack.LeftItemForPlayer(guid, 5004);
        g_now = 1060;
        if (!stack.LeftItemForPlayerDue(guid, 5004))
        {
            std::printf("FAIL setup: the chest leave window is not over\\n");
            return 1;
        }
        stack.NotePlayerOrder(guid);
        if (!stack.Add(guid, true))
        {
            std::printf("FAIL setup: the ordered chest did not enter the queue\\n");
            return 1;
        }
        ContextStub context;
        RunOpenStep(&stack, guid, true, false, &context);
        RunWindow(&stack, guid, {{5004, false, true, true}}, 0, &bot);
        if (!BagHas(bot, 5004))
        {
            std::printf("FAIL: an ordered quest item on a chest after the 60 s window stayed on the chest\\n");
            return 1;
        }
    }
    {
        // Automatic won-roll fetch beside a quest item: the won item is taken, the quest item stays.
        StubStack stack;
        Player bot;
        stack.bot = &bot;
        ObjectGuid guid;
        guid.raw = 15;
        g_now = 2000;
        stack.NoteWonLootFetch(guid);
        if (!stack.Add(guid, true))
        {
            std::printf("FAIL setup: the won-roll source did not enter the queue\\n");
            return 1;
        }
        ContextStub context;
        RunOpenStep(&stack, guid, true, false, &context);
        RunWindow(&stack, guid, {{5010, true, false, true}, {5005, false, true, true}}, 0, &bot);
        if (!BagHas(bot, 5010) || BagHas(bot, 5005))
        {
            std::printf("FAIL: the automatic won-roll fetch left its win or took the player's quest item\\n");
            return 1;
        }
        if (!stack.IsAbandoned(guid))
        {
            std::printf("FAIL: the quest item beside the won roll was not left for the player\\n");
            return 1;
        }
        if (stack.TakeWonLootFetch(guid))
        {
            std::printf("FAIL: the won-roll mark survived its handled window\\n");
            return 1;
        }
    }
    {
        // Empty window of an ordered object: unqueued, no 120 s ban.
        StubStack stack;
        Player bot;
        stack.bot = &bot;
        ObjectGuid guid;
        guid.raw = 16;
        g_now = 3000;
        stack.NotePlayerOrder(guid);
        if (!stack.Add(guid, true))
        {
            std::printf("FAIL setup: the ordered empty source did not enter the queue\\n");
            return 1;
        }
        ContextStub context;
        RunOpenStep(&stack, guid, true, false, &context);
        RunWindow(&stack, guid, {}, 0, &bot);
        if (stack.IsAbandoned(guid))
        {
            std::printf("FAIL: an empty ordered window was abandoned for 120 s\\n");
            return 1;
        }
        if (stack.TakePlayerOrder(guid))
        {
            std::printf("FAIL: the order mark survived its empty window\\n");
            return 1;
        }
    }
    {
        // Empty window of a won-roll fetch: unqueued, no 120 s ban.
        StubStack stack;
        Player bot;
        stack.bot = &bot;
        ObjectGuid guid;
        guid.raw = 17;
        g_now = 3100;
        stack.NoteWonLootFetch(guid);
        if (!stack.Add(guid, true))
        {
            std::printf("FAIL setup: the won-roll empty source did not enter the queue\\n");
            return 1;
        }
        ContextStub context;
        RunOpenStep(&stack, guid, true, false, &context);
        RunWindow(&stack, guid, {}, 0, &bot);
        if (stack.IsAbandoned(guid))
        {
            std::printf("FAIL: an empty won-roll fetch window was abandoned for 120 s\\n");
            return 1;
        }
        if (stack.TakeWonLootFetch(guid))
        {
            std::printf("FAIL: the won-roll mark survived its empty window\\n");
            return 1;
        }
    }
    {
        // A plain empty window is still abandoned (the 120 s ban remains for no order).
        StubStack stack;
        Player bot;
        stack.bot = &bot;
        ObjectGuid guid;
        guid.raw = 18;
        g_now = 3200;
        stack.Add(guid, false);
        ContextStub context;
        RunOpenStep(&stack, guid, true, false, &context);
        RunWindow(&stack, guid, {}, 0, &bot);
        if (!stack.IsAbandoned(guid))
        {
            std::printf("FAIL: a plain empty window is no longer abandoned\\n");
            return 1;
        }
    }
    {
        // Two bots: only the bot with the order takes the item; the other leaves it.
        StubStack ordered;
        StubStack plain;
        Player orderedBot;
        Player plainBot;
        ordered.bot = &orderedBot;
        plain.bot = &plainBot;
        ObjectGuid guid;
        guid.raw = 19;
        g_now = 4000;
        ordered.NotePlayerOrder(guid);
        if (!ordered.Add(guid, true) || !plain.Add(guid, false))
        {
            std::printf("FAIL setup: the two-bot queue failed\\n");
            return 1;
        }
        ContextStub first;
        ContextStub second;
        RunOpenStep(&ordered, guid, true, false, &first);
        RunOpenStep(&plain, guid, true, false, &second);
        RunWindow(&ordered, guid, {{5006, false, true, true}}, 0, &orderedBot);
        RunWindow(&plain, guid, {{5006, false, true, true}}, 0, &plainBot);
        if (!BagHas(orderedBot, 5006))
        {
            std::printf("FAIL: the ordered bot left the quest item\\n");
            return 1;
        }
        if (BagHas(plainBot, 5006) || !plain.IsAbandoned(guid))
        {
            std::printf("FAIL: a bot without an order took the quest item or failed to leave it\\n");
            return 1;
        }
    }
    {
        // The mark dies with a removed (despawned/given up) object.
        StubStack stack;
        Player bot;
        stack.bot = &bot;
        ObjectGuid guid;
        guid.raw = 20;
        g_now = 5000;
        stack.NotePlayerOrder(guid);
        if (!stack.Add(guid, true))
        {
            std::printf("FAIL setup: the ordered object did not enter the queue\\n");
            return 1;
        }
        stack.Remove(guid);
        RunWindow(&stack, guid, {{5007, false, true, true}}, 0, &bot);
        if (BagHas(bot, 5007) || stack.TakePlayerOrder(guid))
        {
            std::printf("FAIL: an order mark outlived its removed object\\n");
            return 1;
        }
    }
    std::printf("OK\\n");
    return 0;
}
"""
        with tempfile.NamedTemporaryFile("w", suffix=".cpp", delete=False) as f:
            f.write(cpp)
            src_path = f.name
        exe_path = src_path[:-4]
        try:
            with subprocess.Popen(["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", str(ROOT),
                                   src_path, "-o", exe_path],
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) as build:
                out = build.communicate(timeout=60)[0]
                self.assertEqual(build.returncode, 0, out)
            with subprocess.Popen([exe_path], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) as run:
                out = run.communicate(timeout=60)[0]
                self.assertEqual(run.returncode, 0, out)
                self.assertIn("OK", out)
        finally:
            pathlib.Path(src_path).unlink(missing_ok=True)
            pathlib.Path(exe_path).unlink(missing_ok=True)

        # The open step dequeues and keeps both marks until the window is handled; Remove erases them.
        self.assertIn("lootStack->Dequeue(lootGuid);", open_block)
        self.assertNotIn("lootStack->Remove(lootGuid);", open_block,
                         "the open step must keep the marks until the window is handled")
        self.assertIn("void Dequeue(ObjectGuid guid);", stack_header)
        dequeue_body = function_body(loot_stack, "Dequeue")
        self.assertIn("availableLoot.erase", dequeue_body)
        self.assertNotIn("playerOrders", dequeue_body)
        self.assertNotIn("wonLootFetches", dequeue_body)
        remove_body = function_body(loot_stack, "Remove")
        self.assertIn("playerOrders.erase(guid);", remove_body)
        self.assertIn("wonLootFetches.erase(guid);", remove_body)

    def test_text_loader_extension(self):
        h = read(BOT_TEXTS_H)
        cpp = read(BOT_TEXTS_CPP)
        self.assertIn("GetModule(", h)
        self.assertIn("GetModule(", cpp)
        self.assertIn('GetBoolDefault("TortoiseBots.PartyChat.Enable", false, true)', cpp)
        host = read(ROOT / "forever/src/host/TbHostPartyChat.cpp")
        self.assertIn('s_leaveQuestItems = sConfigMgr->GetBoolDefault("TortoiseBots.PartyChat.LeaveQuestItems", false, true);', host)
        self.assertIn("std::atomic<bool> s_leaveQuestItems{false};", host)

    def test_docs_manifest_and_changelog(self):
        self.assertTrue(DOC_PARTY_CHAT.is_file(), "docs/play/party-chat.md is missing")
        page = read(DOC_PARTY_CHAT)
        for needle in ("Drinking", "Ready.", "<name> is down.", "nobody here can raise",
                       ".bot use", "TortoiseBots.PartyChat.Enable", "I will come back from the entrance",
                       "2026_12_24_18_tortoisebots_party_chat_texts.sql", "`.bot behavior <Name> loot off`"):
            self.assertIn(needle, page, f"docs/play/party-chat.md missing {needle!r}")
        self.assertNotIn("I will raise", page)
        self.assertNotIn("2026_12_24_14_tortoisebots_party_chat_texts.sql", read(DOC_SETTINGS))
        self.assertIn("2026_12_24_18_tortoisebots_party_chat_texts.sql", read(DOC_SETTINGS))
        # The loot rule has its own switch, off by default.
        for page in (DOC_CONFIG, DOC_SETTINGS, DOC_PARTY_CHAT, CONF):
            self.assertIn("TortoiseBots.PartyChat.LeaveQuestItems", read(page))
        self.assertRegex(read(CONF), r"(?m)^TortoiseBots\.PartyChat\.LeaveQuestItems = 0$")
        self.assertIn("loot", read(CONF))
        party_chat = read(CONF).split("#    TortoiseBots.PartyChat.Enable", 1)[1].split("\n\n", 1)[0]
        description = " ".join(line.lstrip("# ") for line in party_chat.splitlines())
        self.assertIn("Restart to enable the lines if both this and BotTexts.Enable were off at startup.", description)
        self.assertIn("2026_12_24_18_tortoisebots_party_chat_texts.sql", description)
        self.assertIn("TortoiseBots.PartyChat.Enable", read(DOC_SETTINGS))
        self.assertIn("TortoiseBots.PartyChat.Enable", read(DOC_FEATURES))
        self.assertIn("TortoiseBots.PartyChat.Enable", read(DOC_CONFIG))
        self.assertIn("id: play-party-chat", read(DOC_MANIFEST))
        self.assertIn("path: play/party-chat.md", read(DOC_MANIFEST))


if __name__ == "__main__":
    unittest.main()
