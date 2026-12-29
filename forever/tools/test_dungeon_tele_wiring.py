#!/usr/bin/env python3
"""Wiring pins for `.bot dungeon list|<dungeon>`.

The core calls cannot run without a server, so these tests pin the player entry hook, the four config keys and their
fallbacks, the addon verb and capability, the feature row and the shipped configuration; the rule and catalogue
themselves are reached through forever/tools/test_dungeon_tele.cpp, compiled and run here too.
"""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SRC = ROOT / "forever" / "src"
PLAYER = SRC / "host" / "player"
TOOLS = ROOT / "forever" / "tools"
TEST = TOOLS / "test_dungeon_tele.cpp"

CONFIG_KEYS = (
    "TortoiseBots.Player.DungeonTeleport",
    "TortoiseBots.Player.DungeonTeleportCooldown",
    "TortoiseBots.Player.DungeonTeleportMinGroup",
    "TortoiseBots.Player.DungeonTeleportRequireRoles",
)


def read(path):
    return Path(path).read_text()


def strip_comments(source):
    source = re.sub(r"/\*.*?\*/", "", source, flags=re.S)
    return re.sub(r"//[^\n]*", "", source)


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, f"function not found: {signature_regex}"
    start = source.index("{", m.end() - 1 if source[m.end() - 1] == "{" else m.end())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class Wiring(unittest.TestCase):
    def setUp(self):
        self.cpp = read(PLAYER / "TbPlayerCmd.cpp")
        self.dungeon_cpp = read(PLAYER / "TbPlayerDungeonTele.cpp")
        self.dungeon_h = read(PLAYER / "TbPlayerDungeonTele.h")
        self.pure = read(PLAYER / "TbDungeonTelePure.h")
        self.verbs_cpp = read(SRC / "host" / "TbAddonVerbs.cpp")
        self.verbs_pure = read(SRC / "host" / "TbAddonVerbsPure.h")
        self.info_cpp = read(SRC / "host" / "TbAddonInfo.cpp")
        self.conf = read(ROOT / "forever" / "conf" / "tortoisebots.conf.dist")
        self.unit = read(TEST)

    def test_dispatch_and_help(self):
        dispatch = function_body(self.cpp, r"bool Dispatch\(Player\* player, std::string_view rest\)\s*\{")
        self.assertIn('if (verb == "dungeon")', dispatch)
        self.assertIn("dungeontele::Handle(player, caller.gm, AfterFirstWord(rest))", dispatch)
        help_body = function_body(self.cpp, r"bool HandleHelp\(Player\* player, Caller const& caller\)")
        self.assertIn(".bot dungeon", help_body)

    def test_lifecycle_hooks(self):
        load = function_body(self.cpp, r"void LoadConfig\(\)\s*\{")
        self.assertIn("dungeontele::LoadConfig();", load)
        tick = function_body(self.cpp, r"void OnUpdate\(uint32 /\*diff\*/\) override\s*\{")
        self.assertIn("dungeontele::Tick();", tick)
        logout = function_body(self.cpp, r"void OnLogout\(Player\* player\) override\s*\{")
        self.assertIn("dungeontele::Forget(player);", logout)
        for symbol in ("void LoadConfig();", "bool Enabled();",
                       "bool Handle(Player* player, bool gm, std::string_view tail);",
                       "void Tick();", "void Forget(Player* player);"):
            self.assertIn(symbol, self.dungeon_h)

    def test_load_config_reads_the_four_keys_with_their_fallbacks(self):
        load = function_body(self.dungeon_cpp, r"void LoadConfig\(\)\s*\{")
        self.assertIn('GetBoolDefault("TortoiseBots.Player.DungeonTeleport", false, true)', load)
        self.assertIn('GetIntDefault("TortoiseBots.Player.DungeonTeleportCooldown", 60, true)', load)
        self.assertIn('GetIntDefault("TortoiseBots.Player.DungeonTeleportMinGroup", 5, true)', load)
        self.assertIn('GetBoolDefault("TortoiseBots.Player.DungeonTeleportRequireRoles", true, true)', load)
        self.assertIn("dtele::kCooldownCapS", load)
        self.assertIn("GetIntDefault(\"TortoiseBots.Player.DungeonTeleportMinGroup\", 5, true), 0, 40", load)
        self.assertIn("inline constexpr std::uint32_t kCooldownCapS = 3600;", self.pure)

    def test_old_cooldowns_expire_even_without_an_open_trip(self):
        tick = function_body(self.dungeon_cpp, r"void Tick\(\)\s*\{")
        self.assertIn("PruneCooldowns(nowMs);", tick)
        self.assertLess(tick.index("PruneCooldowns(nowMs);"), tick.index("if (s_trips.empty())"))
        prune = function_body(self.dungeon_cpp, r"void PruneCooldowns\(std::uint64_t nowMs\)\s*\{")
        self.assertIn("if (nowMs < nextPruneMs)", prune)
        self.assertIn("CooldownLeft(nowMs, it->second, dtele::kCooldownCapS)", prune)
        self.assertIn("it = s_lastUseMs.erase(it);", prune)

    def test_dungeon_summon_uses_the_normal_raid_subgroup_rule(self):
        guard = function_body(self.cpp, r"bool MaySummonFromParty\(Player\* requester, Player\* bot\)\s*\{")
        self.assertIn("InCallersOwnParty(group && bot->GetGroup() == group,", guard)
        self.assertIn("group && group->isRaidGroup(), group && group->SameSubGroup(requester, bot)", guard)
        self.assertIn("DecideSummon(caller, FactsOf(requester, bot, scope), inCallersParty)", guard)

    def test_addon_verb_registered_and_passthrough(self):
        self.assertIn('void HandleDungeon(Player* requester, std::string_view args) { RunVerb("dungeon", requester, args); }',
                      self.verbs_cpp)
        self.assertIn('addon::RegisterVerb("dungeon", &HandleDungeon);', self.verbs_cpp)
        passthrough = function_body(self.verbs_pure, r"inline bool IsPassthroughVerb\(std::string_view verb\)\s*\{")
        self.assertIn('word == "dungeon"', passthrough)
        tokens = re.findall(r'"([a-z]+)"', self.verbs_pure.split("PassthroughVerbs")[1].split("}")[0])
        self.assertIn("dungeon", tokens)
        self.assertEqual(tokens, sorted(set(tokens)))

    def test_cap_is_advertised_only_when_enabled(self):
        caps = function_body(self.verbs_cpp, r"void AppendDynamicVerbCaps\(std::vector<std::string>& caps\)\s*\{")
        self.assertEqual(caps.count('"dungeon-teleport"'), 1)
        self.assertRegex(caps, r'if \(player::dungeontele::Enabled\(\)\)\s*caps\.push_back\("dungeon-teleport"\);')

    def test_feature_row_present(self):
        self.assertIn('{ "dungeon-teleport", "TortoiseBots.Player.DungeonTeleport", true, 0, "Dungeon teleport" }',
                      self.info_cpp)

    def test_conf_dist_lists_the_keys_with_the_same_defaults(self):
        for line in ("TortoiseBots.Player.DungeonTeleport = 0",
                     "TortoiseBots.Player.DungeonTeleportCooldown = 60",
                     "TortoiseBots.Player.DungeonTeleportMinGroup = 5",
                     "TortoiseBots.Player.DungeonTeleportRequireRoles = 1"):
            self.assertIn(line, self.conf)

    def test_config_and_player_docs_name_the_keys_and_command(self):
        settings = read(ROOT / "docs" / "server" / "configuration.md")
        for key in CONFIG_KEYS:
            self.assertIn(f"`{key}`", settings)
        manual = read(ROOT / "docs" / "play" / "commands" / "README.md")
        self.assertIn(".bot dungeon", manual)
        roster = read(ROOT / "docs" / "play" / "commands" / "roster-and-hiring.md")
        self.assertIn("## Dungeon", roster)
        self.assertIn(".bot dungeon list", roster)
        for key in CONFIG_KEYS:
            self.assertIn(key, roster)
        features = read(ROOT / "docs" / "play" / "features.md")
        self.assertIn(".bot dungeon", features)
        self.assertIn("commands/roster-and-hiring.md#dungeon", features)
        commands_doc = read(ROOT / "forever" / "docs" / "TB-COMMANDS.md")
        section = commands_doc.split("## 1a. `.bot` (players)", 1)[1].split("\n## ", 1)[0]
        for needle in (".bot dungeon", "TortoiseBots.Player.DungeonTeleport", "dungeon-teleport",
                       "unknown-dungeon", "group-roles"):
            self.assertIn(needle, section)

    def test_a_player_with_no_named_role_counts_by_his_talents(self):
        role = function_body(self.dungeon_cpp, r"std::uint8_t MemberRole\(Player\* member, Group\* group\)\s*\{")
        # the talents alone: the engine's group role would make a retribution paladin player the substitute tank
        self.assertIn("return dtele::MemberRoleBit(named, h3::TalentRole(member));", role)
        for named in ("lfgroles::LfgRole(", "group->GetLfgRoles(", "lfgroles::SoloRole("):
            self.assertIn(named, role)
        composition = function_body(self.dungeon_cpp, r"Composition CompositionOf\(Player\* player\)\s*\{")
        self.assertIn("MemberRole(player, nullptr)", composition)

    def test_the_order_outlives_a_far_teleport_and_a_loading_bot(self):
        # FindPlayer answers only for a character in the world: a far teleport of the caller dropped the trip and its bots.
        tick = function_body(self.dungeon_cpp, r"void Tick\(\)\s*\{")
        self.assertIn("ObjectAccessor::FindConnectedPlayer(", tick)
        self.assertNotIn("ObjectAccessor::FindPlayer(", tick)
        summon = function_body(self.dungeon_cpp, r"void SummonBots\(")
        self.assertIn("dtele::TripPass(", summon)
        self.assertIn("MaySummonFromParty(player, bot)", summon)
        self.assertNotIn("catchUp", strip_comments(self.dungeon_cpp))

    def test_each_summon_asks_again_whether_the_bot_is_still_ordered_and_free(self):
        summon = function_body(self.dungeon_cpp, r"void SummonBots\(")
        self.assertIn("dtele::StillOrdered(group && group->IsMember(guid), trip.serial, s_newestOrder[guid])", summon)
        self.assertIn("seen.battleground = SummonBarredByBattleground(player, bot);", summon)
        handle = function_body(self.dungeon_cpp, r"bool Handle\(Player\* player, bool gm, std::string_view tail\)\s*\{")
        self.assertIn("dtele::Claim(s_newestOrder, trip.serial, bots,", handle)
        self.assertIn("MaySummonFromParty(player, ObjectAccessor::FindConnectedPlayer(guid))", handle)
        # the one bar `.bot summon` uses
        self.assertEqual(self.cpp.count("SummonBarredByBattleground(player, bot)"), 1)

    def test_finished_trips_drop_claims_that_cannot_affect_pending_trips(self):
        self.assertIn('void PruneOrders()', self.dungeon_cpp)
        prune = function_body(self.dungeon_cpp, r"void PruneOrders\(")
        self.assertIn('s_newestOrder.clear();', prune)
        self.assertIn('std::min(oldest, trip.serial)', prune)
        self.assertIn('it->second < oldest', prune)
        self.assertIn('PruneOrders();', function_body(self.dungeon_cpp, r'void Tick\('))
        self.assertIn('PruneOrders();', function_body(self.dungeon_cpp, r'void Forget\('))

    def test_retries_use_the_ordered_entrance_and_dungeon(self):
        handle = function_body(self.dungeon_cpp, r"bool Handle\(Player\* player, bool gm, std::string_view tail\)")
        self.assertIn("trip.landing = dest->loc;", handle)
        self.assertIn("trip.dungeonMap = d->mapId;", handle)
        self.assertIn("trip.portal = ResolvePortal(*d, trip.landing.GetMapId());", handle)
        portal = function_body(self.dungeon_cpp, r"ResolvePortal\(Dungeon const& d,")
        self.assertIn("GetGoBackTrigger(d.mapId)", portal)
        self.assertIn("GetWorldSafeLoc(d.safeLoc)", portal)
        tick = function_body(self.dungeon_cpp, r"void Tick\(\)")
        self.assertIn("PlaceAt(trip, player->GetTeleportDest().Location)", tick)
        self.assertIn("== dtele::CallerPlace::Left", tick)
        self.assertIn("trip.callerLeft = true;", tick)
        self.assertIn("PlaceAt(trip, WorldLocation(player->GetMapId(),", tick)
        summon = function_body(self.dungeon_cpp, r"void SummonBots\(")
        self.assertIn("player->IsInFlight()", summon)
        self.assertIn("!player->IsAlive()", summon)
        outcome = tick.index("dtele::OutcomeLine(")
        self.assertLess(tick.index("SummonBots(player, trip, place,"), outcome)
        self.assertLess(tick.index("it = s_trips.erase(it);", outcome), tick.index("Say(player, line)"))

    def test_departure_requires_leaving_both_anchors_and_keeps_arrivals(self):
        place = function_body(self.pure, r"inline CallerPlace PlaceOfCaller\(")
        self.assertIn("portal->fromLanding + kNearbyYards", place)
        self.assertIn("landingYd <= radius || (portal && portal->fromCaller <= radius)", place)
        trip = function_body(self.pure, r"void TripPass\(")
        beside = trip.index("!away && bot.beside")
        left = trip.index("if (place == CallerPlace::Left)")
        self.assertLess(beside, left)
        self.assertNotIn("place != CallerPlace::Left", trip[:left])

    def test_the_automatic_catch_up_keeps_its_wait(self):
        think = function_body(read(SRC / "TbBotMgr.cpp"), r"void BotMgr::Think\(Bot& bot, Player\* me\)\s*\{")
        self.assertIn('else if (bot.catchUpCooldownMs > 0)\n            reason = "catch-up cooldown";', think)

    def test_pure_rule_is_core_free(self):
        for line in self.pure.splitlines():
            if line.strip().startswith("#include"):
                self.assertNotIn('#include "', line.strip(), f"TbDungeonTelePure.h includes a local header: {line.strip()}")

    def test_required_cases_are_named(self):
        for case in ("catalogue_keys_and_aliases_are_unique_across_rows",
                     "find_by_key_alias_name_map_and_prefix",
                     "find_unknown_and_ambiguous_prefix",
                     "list_line_format",
                     "decide_refusal_order",
                     "group_threshold_and_roles",
                     "gm_exemptions_keep_state_rules",
                     "cooldown_left_edges",
                     "every_refusal_has_code_and_message",
                     "order_waits_for_a_bot_between_two_places",
                     "order_names_a_bot_that_never_became_ready",
                     "order_refusals_are_said_once_in_plain_words",
                     "order_gives_no_new_right",
                     "order_beside_and_caller_left",
                     "caller_location_table",
                     "dead_and_flying_callers_wait_while_nearby",
                     "same_map_hearth_ends_the_order",
                     "entering_the_dungeon_waits_for_portal_follow",
                     "order_drops_a_kicked_bot_silently",
                     "order_ends_silently_when_the_caller_left_the_group",
                     "order_gives_way_to_a_newer_order",
                     "order_leaves_a_bot_in_a_battleground",
                     "order_names_at_most_ten_bots",
                     "order_of_a_second_player_leaves_the_first_players_own_bot"):
            self.assertIn(f"case: {case}", self.unit, f"missing case {case}")

    def test_pure_rule_compiles_and_passes(self):
        if shutil.which("g++") is None:
            raise unittest.SkipTest("no g++")
        with tempfile.TemporaryDirectory(prefix="tbddungeon-") as tmp:
            exe = Path(tmp) / "test_dungeon_tele"
            built = subprocess.run(["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", str(SRC), str(TEST),
                                    "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(exe)], capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            self.assertIn("checks, 0 failed", ran.stdout)


if __name__ == "__main__":
    unittest.main()
