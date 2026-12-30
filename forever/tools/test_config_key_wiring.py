#!/usr/bin/env python3
"""Pins the Forever config-key census behind forever/tools/gen_aiplayerbot_conf.py.

The generator is run by tools/verify_all.sh (section 8c) and refuses to write a template that advertises a key no
compiled file consumes. These tests pin the two halves that a plausible mistake would break: the compiled file list
(read from CMakeLists.txt, never hand kept) and the wired/unread classification that decides what ships. The merge
regen step runs tools/verify_config_usage.py --conf on the generated template, so that scope is pinned here too.

Run: python3 -m unittest forever/tools/test_config_key_wiring.py
"""
import importlib.util
import pathlib
import re
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
SPEC = importlib.util.spec_from_file_location(
    "gen_aiplayerbot_conf", ROOT / "forever" / "tools" / "gen_aiplayerbot_conf.py")
GEN = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GEN)

USAGE_SPEC = importlib.util.spec_from_file_location(
    "verify_config_usage", ROOT / "tools" / "verify_config_usage.py")
USAGE = importlib.util.module_from_spec(USAGE_SPEC)
USAGE_SPEC.loader.exec_module(USAGE)
CONF = ROOT / "forever" / "conf" / "aiplayerbot.conf.dist"
MODULE_CONF = CONF.with_name("tortoisebots.conf.dist")
HOST_CONF = CONF.with_name("tortoisebots.conf.dist")

# This setting belongs to the core logger. Its implementation is outside the module's compiled sources.
CORE_SETTINGS = {"Logger.tortoisebots"}
KEY = r"[A-Za-z][\w.]*"
READ = r"(?:\.|->)\s*Get(?:Bool|Int|Float|String)Default|\b(?:ConfigMs|DataFilePath|SecondsOf|ReadRestLines)"
CONFIG_CALL = re.compile(r'(?:(?:' + READ + r')\s*\(\s*|\bHunterRunKeyOn\(\w+,\s*)(?:"(' + KEY + r')"|(\w+))')
CACHED_CONFIG_CALL = re.compile(r'\b(?:flag|number)\(\s*"(' + KEY + r')"')
LIVE_KEYS = pathlib.Path("forever/src/host/TbLiveKeys.cpp")
NAMED_KEY = re.compile(r'\b(\w+)\s*=\s*"(' + KEY + r')"\s*;')
ASSIGNMENT = re.compile(r'^[ \t]*(?:#[ \t]*)?(' + KEY + r')[ \t]*=', re.M)


def source_readers(files):
    readers = set()
    for file in files:
        source = ROOT / file
        code = USAGE.strip_comments(source.read_text(errors="replace"))
        names = dict(NAMED_KEY.findall(code))
        readers.update(key or names.get(name) for key, name in CONFIG_CALL.findall(code))
        if source == ROOT / LIVE_KEYS:
            readers.update(CACHED_CONFIG_CALL.findall(code))
    return readers - {None}


class CompiledFileList(unittest.TestCase):
    def setUp(self):
        self.sources, _ = GEN.compiled_sources()
        self.relative = {GEN._relative(path) for path in self.sources}

    def test_the_legacy_loader_is_compiled(self):
        self.assertIn("ai/playerbot/PlayerbotAIConfig.cpp", self.relative)

    def test_files_the_slice_block_adds_are_compiled(self):
        self.assertIn("forever/src/slice/SliceAiFactory.cpp", self.relative)
        self.assertIn("forever/src/host/TbHostBotManager.cpp", self.relative)
        self.assertIn("runtime/CombatMonitorService.cpp", self.relative)

    def test_files_the_build_definition_excludes_stay_out(self):
        self.assertNotIn("forever/src/host/TbH3Off.cpp", self.relative)   # the option-OFF stub
        self.assertNotIn("ai/playerbot/AiFactory.cpp", self.relative)     # replaced by the slice
        self.assertNotIn("runtime/RandomBotService.cpp", self.relative)   # Turtle-only runtime

    def test_headers_included_by_a_compiled_unit_are_in_the_closure(self):
        _, include_dirs = GEN.compiled_sources()
        closure = set(GEN.include_closure(self.sources, include_dirs))
        self.assertIn("runtime/DungeonRunPolicy.h", closure)


class Classification(unittest.TestCase):
    def test_member_consumed_by_a_compiled_file_is_wired(self):
        entries = {"AiPlayerbot.On": {}, "AiPlayerbot.Off": {}, "AiPlayerbot.Direct": {}}
        keys_by_member = {"onMember": {"AiPlayerbot.On"}, "offMember": {"AiPlayerbot.Off"}}
        findings = ["offMember: AiPlayerbot.Off: read but used nowhere"]
        engine_index = {
            "forever/src/host/Consumer.cpp": {"onMember"},
            "ai/playerbot/PlayerbotAIConfig.h": {"offMember"},
            "ai/playerbot/PlayerbotAIConfig.cpp#Accessor": {"offMember"},
        }
        read_keys = {"AiPlayerbot.On", "AiPlayerbot.Off", "AiPlayerbot.Direct"}
        wired, readers = GEN.classify(entries, read_keys, keys_by_member, findings, engine_index, set())
        self.assertTrue(wired["AiPlayerbot.On"])
        self.assertFalse(wired["AiPlayerbot.Off"])
        # Values used at the read itself have no member and are consumed by the compiled loader.
        self.assertTrue(wired["AiPlayerbot.Direct"])
        self.assertEqual(readers["AiPlayerbot.On"], ["forever/src/host/Consumer.cpp"])

    def test_an_allowlisted_member_keeps_its_key(self):
        entries = {"AiPlayerbot.Kept": {}}
        findings = ["keptMember: AiPlayerbot.Kept: read but used nowhere"]
        wired, _ = GEN.classify(entries, {"AiPlayerbot.Kept"}, {"keptMember": {"AiPlayerbot.Kept"}},
                                findings, {}, {"keptMember"})
        self.assertTrue(wired["AiPlayerbot.Kept"])

    def test_a_key_no_compiled_file_reads_stays_unwired(self):
        entries = {"AiPlayerbot.Unread": {}}
        wired, _ = GEN.classify(entries, set(), {"member": {"AiPlayerbot.Unread"}}, [], {}, set())
        self.assertFalse(wired["AiPlayerbot.Unread"])

    def test_an_unread_key_listed_in_the_config_is_caught(self):
        wired = {"AiPlayerbot.On": True, "AiPlayerbot.Off": False}
        text = ("# AiPlayerbot.On  (bool, PlayerbotAIConfig.cpp:1)\n"
                "AiPlayerbot.On = 1\n"
                "AiPlayerbot.Off = 0\n")
        self.assertEqual(GEN.advertised_unread(text, wired), ["AiPlayerbot.Off"])

    def test_a_commented_computed_default_is_still_advertised(self):
        wired = {"AiPlayerbot.Computed": True}
        text = "# AiPlayerbot.Computed =\n#   default is computed in the code: 6 * 3600\n"
        self.assertEqual(GEN.advertised_unread(text, wired), [])


class Render(unittest.TestCase):
    def test_unread_keys_are_not_shipped(self):
        entries = {
            "AiPlayerbot.On": {"kind": "Bool", "lit": "1", "expr": "true", "line": 1, "notes": []},
            "AiPlayerbot.Off": {"kind": "Bool", "lit": "0", "expr": "false", "line": 2, "notes": []},
        }
        out = GEN.render(entries, ["AiPlayerbot.On", "AiPlayerbot.Off"], 0,
                         {"AiPlayerbot.On": True, "AiPlayerbot.Off": False})
        self.assertIn("AiPlayerbot.On = 1", out)
        self.assertNotIn("AiPlayerbot.Off = 0", out)
        self.assertIn("The loader reads 1 additional settings", out)

    def test_docs_mark_both_states(self):
        entries = {
            "AiPlayerbot.On": {"kind": "Bool", "lit": "1", "expr": "true", "line": 1, "notes": []},
            "AiPlayerbot.Off": {"kind": "Bool", "lit": "0", "expr": "false", "line": 2, "notes": []},
        }
        docs = GEN.render_docs(entries, ["AiPlayerbot.On", "AiPlayerbot.Off"],
                               {"AiPlayerbot.On": True, "AiPlayerbot.Off": False},
                               {"AiPlayerbot.On": ["forever/src/host/Consumer.cpp"], "AiPlayerbot.Off": []})
        self.assertIn("| `AiPlayerbot.On` | `1` | bool | yes |", docs)
        self.assertIn("| `AiPlayerbot.Off` | `0` | bool | no |", docs)
        self.assertIn("**not wired**", docs)


class ShippedConfigScope(unittest.TestCase):
    def test_only_active_lines_count_as_shipped(self):
        with tempfile.NamedTemporaryFile("w", suffix=".conf", delete=False) as fh:
            fh.write("# AiPlayerbot.Commented = 1\n"
                     "AiPlayerbot.Shipped = 1\n"
                     "[section]\n"
                     "AiPlayerbot.AlsoShipped = 0\n"
                     "Something = else\n")
            conf = fh.name
        self.addCleanup(pathlib.Path(conf).unlink)
        self.assertEqual(USAGE.shipped_keys(conf),
                         {"AiPlayerbot.Shipped", "AiPlayerbot.AlsoShipped"})

    def test_shipped_settings_have_readers(self):
        # The engine census checks known config members. The host check follows literal and named key reads and the
        # local wrappers that read them. A source check cannot prove that an arbitrary C++ call reaches a live decision.
        ai_template = CONF.read_text()
        host_template = HOST_CONF.read_text()
        engine_keys = set(ASSIGNMENT.findall(ai_template))
        host_keys = set(re.findall(r"^([A-Za-z][\w.]*)\s*=", host_template, re.M))
        entries, _, _ = GEN.collect((ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text())
        wired, _ = GEN.census(entries)
        self.assertEqual([], GEN.advertised_unread(ai_template, wired))
        self.assertEqual([], USAGE.check(shipped=engine_keys - GEN.INACTIVE.keys()))
        files = GEN.include_closure(*GEN.compiled_sources())
        self.assertEqual([], sorted(host_keys - CORE_SETTINGS - source_readers(files)))
        for key, reason in GEN.INACTIVE.items():
            self.assertIn(f"has no effect in this version: {reason}.\n{key} =", ai_template)

    def test_module_log_reads_at_start_and_reload(self):
        scripts = (ROOT / "forever/src/TbScripts.cpp").read_text()
        loader = (ROOT / "host/ModuleLog.cpp").read_text()
        header = (ROOT / "host/ModuleLog.h").read_text()
        for hook in ("OnConfigLoad(bool reload)", "OnWorldInitialized()"):
            with self.subTest(hook=hook):
                start = scripts.index(f"void {hook} override")
                self.assertIn("ModuleLog::Instance().ApplyConfig();", scripts[start:scripts.index("\n    }", start)])
        self.assertRegex(loader, r'GetIntDefault\("TortoiseBots\.LogLevel",\s*static_cast<int32>\(ModuleLogLevel::Detail\)')
        self.assertIn("Detail  = 2", header)
        self.assertIn("TortoiseBots.LogLevel = 2", HOST_CONF.read_text())


class LiveRepository(unittest.TestCase):
    def test_reload_notes_follow_the_engine_reload(self):
        text = CONF.read_text()
        reloaded = {"DungeonRunTotemFocus", "ObservabilityRaids"}
        for key in ("DungeonRunTotemFocus", "ObservabilityRaids", "DungeonRunFightTetherYd", "IsolatedStartZones"):
            with self.subTest(key=key):
                entry = text.split(f"# AiPlayerbot.{key}  (", 1)[1].split("\n\n", 1)[0]
                self.assertEqual("Re-read on .reload config." in entry, key in reloaded)

    def test_summon_cooldown_comments_explain_the_separate_reads(self):
        key = "AiPlayerbot.OwnedBotSummonCooldown"
        engine = CONF.read_text().split(f"# {key}  (", 1)[1].split("\n\n", 1)[0]
        module = MODULE_CONF.read_text().split(f"#    {key}", 1)[1].split("\n\n", 1)[0]
        self.assertIn("tortoisebots.conf sets the separate wait", engine)
        self.assertIn("`.bot revive`; .reload config applies it", module)
        self.assertIn("from aiplayerbot.conf and needs a restart", module)

    def test_corpse_path_cache_comment_requires_both_positions_to_match(self):
        text = MODULE_CONF.read_text()
        entry = text.split("#    TortoiseBots.Run.CorpseLootPathCache", 1)[1].split("\n\n", 1)[0]
        self.assertIn("neither the member nor the corpse has moved", entry)

    def test_the_generator_check_passes_on_the_shipped_files(self):
        old_argv = sys.argv
        sys.argv = ["gen_aiplayerbot_conf.py", "--check"]
        try:
            self.assertEqual(GEN.main(), 0)
        finally:
            sys.argv = old_argv
        self.assertTrue((ROOT / "forever" / "conf" / "aiplayerbot.conf.dist").is_file())
        self.assertTrue((ROOT / "docs" / "server" / "config-keys.md").is_file())


if __name__ == "__main__":
    unittest.main()
