#!/usr/bin/env python3
"""Wiring pins for boss plans: the switch and its fallback, the table (module DDL equal to the migration), the `.bot tactics`
hook, the `bossplan` addon verb, the dynamic capability, the feature row, the shipped configuration and the docs. The words
themselves are forever/tools/test_boss_plan_wire.cpp, compiled and run here too."""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SRC = ROOT / "forever" / "src"
HOST = SRC / "host"
TOOLS = ROOT / "forever" / "tools"
KEY = "TortoiseBots.Player.BossPlans"


def read(path):
    return Path(path).read_text()


def cpp_literal(source, name):
    """The concatenated string literal assigned to `name`."""
    m = re.search(name + r"\s*=\s*((?:\s*\"(?:[^\"\\]|\\.)*\")+)\s*;", source)
    assert m, name
    return "".join(re.findall(r"\"((?:[^\"\\]|\\.)*)\"", m.group(1)))


def norm_ddl(text):
    text = text.replace("`", "").replace("'", "")
    return re.sub(r"\s+", "", text).replace("(", "(").lower()


class Wiring(unittest.TestCase):
    def setUp(self):
        self.store = read(HOST / "TbBossPlanStore.cpp")
        self.cmd = read(HOST / "TbHostBossPlanCmd.cpp")
        self.player = read(HOST / "player" / "TbPlayerCmd.cpp")
        self.scripts = read(SRC / "TbScripts.cpp")
        self.verbs = read(HOST / "TbAddonVerbs.cpp")
        self.info = read(HOST / "TbAddonInfo.cpp")

    def test_switch_default_and_flip(self):
        self.assertIn(f'GetBoolDefault("{KEY}", false, true)', self.store)
        self.assertRegex(self.store, r"Bump\(\)")
        self.assertIn("bossplan::LoadConfig();", self.player)
        self.assertIn("bossplan::LoadPlans();", self.scripts)

    def test_ddl_equal_in_module_and_migration(self):
        module = norm_ddl(cpp_literal(self.store, r"kCreate"))
        sql = read(ROOT / "forever" / "sql" / "characters" / "2026_12_22_00_tb_boss_plan.sql")
        body = re.sub(r"--[^\n]*", "", sql).strip().rstrip(";")
        self.assertEqual(module, norm_ddl(body))
        self.assertIn("CREATE TABLE IF NOT EXISTS `tortoise_bots_boss_plan`", sql)
        self.assertIn("PRIMARY KEY (`account`, `map`, `boss`)", sql)
        self.assertIn("tortoise_bots_boss_plan", read(ROOT / "forever" / "sql" / "README.md"))

    def test_tactics_hook_and_help(self):
        self.assertIn('verb == "tactics"', self.player)
        self.assertIn("bossplan::HandleTactics(player, AfterFirstWord(rest))", self.player)
        self.assertIn("help: .bot tactics", self.player)
        self.assertIn("kOffText", self.cmd)

    def test_verb_registered_and_capability_dynamic(self):
        self.assertIn('addon::RegisterVerb("bossplan"', self.cmd)
        self.assertIn("bossplan::RegisterAddonVerbsBossPlan();", self.scripts)
        dyn = self.verbs[self.verbs.index("void AppendDynamicVerbCaps"):]
        self.assertRegex(dyn, r'if \(bossplan::Enabled\(\)\)\s*caps\.push_back\("boss-plans"\);')
        self.assertNotIn('AdvertiseCap("boss-plans")', self.cmd)

    def test_every_answer_checks_the_switch_first(self):
        handler = self.cmd[self.cmd.index("void HandleBossPlan"):]
        self.assertLess(handler.index("!Enabled()"), handler.index("AccountOf(player)"))
        tactics = self.cmd[self.cmd.index("bool HandleTactics"):]
        self.assertLess(tactics.index("!Enabled()"), tactics.index("ParseTactics"))

    def test_feature_row(self):
        self.assertIn('{ "boss-plans", "TortoiseBots.Player.BossPlans", true, 0, "Boss plans" }', self.info)

    def test_shipped_configuration_and_docs(self):
        conf = read(ROOT / "forever" / "conf" / "tortoisebots.conf.dist")
        self.assertIn(f"{KEY} = 0", conf)
        self.assertIn(KEY, read(ROOT / "docs" / "server" / "configuration.md"))
        self.assertIn(KEY, read(ROOT / "docs" / "play" / "features.md"))
        commands = read(ROOT / "docs" / "play" / "commands" / "README.md")
        self.assertIn(".bot tactics", commands)
        addon = read(ROOT / "docs" / "play" / "commands" / "addon.md")
        for needle in ("bossplan", "boss-plans", "BOSSPLAN_BOSS"):
            self.assertIn(needle, addon)
        self.assertIn("Boss plans", read(ROOT / "docs" / "play" / "boss-tactics.md"))

    def test_new_sources_follow_the_build_shapes(self):
        # Compiled in both shapes: the store and the pure words. Slice-only by their TbHost name: the catalogue and the commands.
        for name in ("TbBossPlanStore.cpp", "TbBossPlanStore.h", "TbBossPlanWirePure.h"):
            self.assertTrue((HOST / name).exists())
        self.assertNotIn("TbHost", read(HOST / "TbBossPlanStore.cpp").replace("host/TbHost", ""))
        for name in ("TbHostBossPlanCatalog.cpp", "TbHostBossPlanCmd.cpp"):
            self.assertTrue((HOST / name).exists())

    def test_wire_words_compile_and_pass(self):
        gxx = shutil.which("g++")
        if not gxx:
            self.skipTest("no g++")
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "test_boss_plan_wire"
            subprocess.run([gxx, "-std=c++17", "-O1", "-Wall", "-Wextra", f"-I{ROOT}", f"-I{SRC}", f"-I{ROOT / 'ai'}",
                            str(TOOLS / "test_boss_plan_wire.cpp"), "-o", str(exe)], check=True)
            result = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main()
