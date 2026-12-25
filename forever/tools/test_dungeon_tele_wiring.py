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
        self.assertIn('GetBoolDefault("TortoiseBots.Player.DungeonTeleport", true, true)', load)
        self.assertIn('GetIntDefault("TortoiseBots.Player.DungeonTeleportCooldown", 60, true)', load)
        self.assertIn('GetIntDefault("TortoiseBots.Player.DungeonTeleportMinGroup", 5, true)', load)
        self.assertIn('GetBoolDefault("TortoiseBots.Player.DungeonTeleportRequireRoles", true, true)', load)
        self.assertIn("dtele::kCooldownCapS", load)
        self.assertIn("GetIntDefault(\"TortoiseBots.Player.DungeonTeleportMinGroup\", 5, true), 0, 40", load)
        self.assertIn("inline constexpr std::uint32_t kCooldownCapS = 3600;", self.pure)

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
        self.assertIn('{ "dungeon-teleport", "TortoiseBots.Player.DungeonTeleport", true, 1, "Dungeon teleport" }',
                      self.info_cpp)

    def test_conf_dist_lists_the_keys_with_the_same_defaults(self):
        for line in ("TortoiseBots.Player.DungeonTeleport = 1",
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
                     "every_refusal_has_code_and_message"):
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
