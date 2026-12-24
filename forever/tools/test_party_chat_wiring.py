#!/usr/bin/env python3
"""Wiring pins for the party chat lines (player-led findings, 24 Dec).

The core cannot run without a server, so these pin the pieces in the source:

  1 the pure rules header exists and stays core-free
  2 the host switch is TortoiseBots.PartyChat.Enable, default on, in the code and the template
  3 LoadConfig runs on the config load and at world start, AddScripts once, all under the slice switch
  4 every line goes to party chat only, from a bot to the real players of a party with a real player
  5 the host uses the ai_playerbot_texts table through TbBotTexts, not a second catalog or a database read
  6 the tick reads the engine's drinking, healer and raiser facts
  7 rule 5: flee goes to debug, the dungeon release line changes, a handout speaks once
  8 rule 4: the loot loop asks the pure rule, never leaves an order/win/own free-for-all copy, leaves only
    for a real player who can take this item now, takes after 60 s and speaks the real command once per 60 s;
    a player's explicit order clears that source's leave window so Add accepts it
  9 the text loader reads the table for this switch too; 0 turns off the texts only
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
LOOT_STACK = ROOT / "ai/playerbot/LootObjectStack.cpp"
DOCS = ROOT / "docs"
DOC_PARTY_CHAT = DOCS / "play/party-chat.md"
DOC_SETTINGS = DOCS / "server/settings/party.md"
DOC_FEATURES = DOCS / "play/features.md"
DOC_CONFIG = DOCS / "server/configuration.md"
DOC_MANIFEST = DOCS / "manifest.yaml"
CHANGELOG = ROOT / "CHANGELOG.md"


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
    def test_pure_header_exists_and_is_core_free(self):
        self.assertTrue(PURE_H.is_file(), "TbPartyChatPure.h is missing")
        text = read(PURE_H)
        for forbidden in ("Player.h", "Config.h", "ObjectMgr.h", "WorldSession.h", "Common.h", "Define.h"):
            self.assertNotIn(forbidden, text, f"TbPartyChatPure.h must stay core-free ({forbidden})")

    def test_switch_defaults_on_in_code_and_template(self):
        self.assertTrue(HOST_CPP.is_file(), "TbHostPartyChat.cpp is missing")
        host = read(HOST_CPP)
        self.assertIn('sConfigMgr->GetBoolDefault("TortoiseBots.PartyChat.Enable", true)', host)
        conf = read(CONF)
        self.assertIn("TortoiseBots.PartyChat.Enable = 1", conf)
        block = re.search(r"#\s+TortoiseBots\.PartyChat\.Enable\n(.*?)\n\n", conf, re.S)
        self.assertIsNotNone(block, "the party chat key is not documented in the template")
        self.assertRegex(block.group(1), r"Default:\s+1\b")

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
        for needle in ("lootFacts.explicitOrder = commanderOrder", "lootFacts.wonItem = isWonItem",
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

    def test_player_order_clears_a_leave_window(self):
        # N1: IsAbandoned consults playerLeaves, so NotePlayerOrder must erase that source's leave
        # entries too; otherwise a player's explicit order during the 60 s window is refused by Add.
        source = read(LOOT_STACK)
        is_abandoned = function_body(source, "IsAbandoned")
        note_order = function_body(source, "NotePlayerOrder")
        left_item = function_body(source, "LeftItemForPlayer")

        # Compile and run the extracted IsAbandoned / NotePlayerOrder / LeftItemForPlayer bodies.
        cpp = """
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <map>
#include <utility>
#include "forever/src/host/TbPartyChatPure.h"

using uint32 = uint32_t;

struct ObjectGuid {
    uint64_t raw = 0;
    bool IsEmpty() const { return raw == 0; }
    bool operator<(ObjectGuid const& other) const { return raw < other.raw; }
};

static time_t g_now = 1000;
static time_t FakeTime() { return g_now; }
#define time(x) FakeTime()

struct StubStack
{
    static constexpr uint32 MAX_APPROACH_FAILURES = 3;
    static constexpr time_t APPROACH_FAILURE_TTL = 120;
    std::map<ObjectGuid, std::pair<uint32, time_t> > approachFailures;
    std::map<ObjectGuid, time_t> playerOrders;
    std::map<ObjectGuid, std::map<uint32, time_t> > playerLeaves;

    void Remove(ObjectGuid) {}

    bool IsAbandoned(ObjectGuid guid) """ + is_abandoned + """

    void NotePlayerOrder(ObjectGuid guid) """ + note_order + """

    void LeftItemForPlayer(ObjectGuid guid, uint32 itemId) """ + left_item + """
};

int main()
{
    StubStack stack;
    ObjectGuid left;
    left.raw = 7;
    ObjectGuid other;
    other.raw = 9;
    g_now = 1000;
    stack.LeftItemForPlayer(left, 5000);
    stack.LeftItemForPlayer(other, 6000);
    if (!stack.IsAbandoned(left))
    {
        std::printf("FAIL: the leave window is not active (test setup)\\n");
        return 1;
    }
    stack.NotePlayerOrder(left);
    if (stack.IsAbandoned(left))
    {
        std::printf("FAIL: a player's order did not clear the 60 s leave window (N1)\\n");
        return 1;
    }
    if (!stack.IsAbandoned(other))
    {
        std::printf("FAIL: a player's order cleared another source's leave window\\n");
        return 1;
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

    def test_text_loader_extension(self):
        h = read(BOT_TEXTS_H)
        cpp = read(BOT_TEXTS_CPP)
        self.assertIn("GetModule(", h)
        self.assertIn("GetModule(", cpp)
        self.assertIn('GetBoolDefault("TortoiseBots.PartyChat.Enable", true)', cpp)

    def test_docs_manifest_and_changelog(self):
        self.assertTrue(DOC_PARTY_CHAT.is_file(), "docs/play/party-chat.md is missing")
        page = read(DOC_PARTY_CHAT)
        for needle in ("Drinking", "Ready.", "<name> is down.", "nobody here can raise",
                       ".bot use", "TortoiseBots.PartyChat.Enable", "I will come back from the entrance",
                       "2026_12_24_18_tortoisebots_party_chat_texts.sql", "loot` behaviour"):
            self.assertIn(needle, page, f"docs/play/party-chat.md missing {needle!r}")
        self.assertNotIn("I will raise", page)
        self.assertNotIn("2026_12_24_14_tortoisebots_party_chat_texts.sql", read(DOC_SETTINGS))
        self.assertIn("2026_12_24_18_tortoisebots_party_chat_texts.sql", read(DOC_SETTINGS))
        self.assertIn("`0` turns off the texts only", read(DOC_CONFIG))
        self.assertIn("loot", read(CONF))
        self.assertIn("2026_12_24_18_tortoisebots_party_chat_texts.sql", read(CONF))
        self.assertIn("TortoiseBots.PartyChat.Enable", read(DOC_SETTINGS))
        self.assertIn("TortoiseBots.PartyChat.Enable", read(DOC_FEATURES))
        self.assertIn("TortoiseBots.PartyChat.Enable", read(DOC_CONFIG))
        self.assertIn("id: play-party-chat", read(DOC_MANIFEST))
        self.assertIn("path: play/party-chat.md", read(DOC_MANIFEST))
        self.assertRegex(read(CHANGELOG), r"party chat", "CHANGELOG must name the party chat changes")


if __name__ == "__main__":
    unittest.main()
