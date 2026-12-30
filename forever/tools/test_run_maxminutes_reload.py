#!/usr/bin/env python3
"""Pins for #1265: `.reload config` re-reads AiPlayerbot.DungeonRunMaxMinutes (and the other run keys).

The run reads the cap every tick (forever/src/host/run/TbRun.cpp), so the reload only has to update
PlayerbotAIConfig::dungeonRunMaxMinutes. OnConfigLoad used to call only LoadEngineConfig(), whose EnsureConfig()
returns at once when the engine config is already ready, so the cap kept its start value. Now, when the engine
config is ready, the reload calls the engine bridge ReloadRunKeys() -> sPlayerbotAIConfig.ReloadDungeonRunKeys().

The behaviour is proved by compiling the extracted hook branch, reload method, cap assignment, real TbIniConfig
and time predicate with a stub ready engine.

Run: python3 -m unittest forever/tools/test_run_maxminutes_reload.py
"""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCRIPTS = ROOT / "forever" / "src" / "TbScripts.cpp"
BRAIN_CPP = ROOT / "forever" / "src" / "host" / "TbEngineBrain.cpp"
BRAIN_H = ROOT / "forever" / "src" / "host" / "TbEngineBrain.h"
CONFIG_CPP = ROOT / "ai" / "playerbot" / "PlayerbotAIConfig.cpp"
POLICY_H = ROOT / "runtime" / "DungeonRunPolicy.h"
INI_CPP = ROOT / "forever" / "src" / "host" / "TbIniConfig.cpp"


def read(path):
    return path.read_text(encoding="utf-8")


def brace_block(source, open_brace):
    depth = 0
    for i in range(open_brace, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[open_brace:i + 1]
    raise AssertionError("unbalanced braces")


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, "function not found: %s" % signature_regex
    return brace_block(source, source.index("{", m.end() - 1 if source[m.end() - 1] == "{" else m.end()))


def hook_branch(scripts):
    body = function_body(scripts, r"void OnConfigLoad\(bool reload\)\s*(?:override\s*)?\{")
    m = re.search(r"if \(reload && BotMgr::Instance\(\)\.Enabled\(\) && TortoiseBots::engine::Built\(\)\)\s*", body)
    assert m, "OnConfigLoad has no reload/enabled/built guard"
    rest = body[m.end():]
    if rest.startswith("{"):
        return brace_block(rest, 0)
    return rest[:rest.index(";") + 1].strip()


def reload_method(config_cpp):
    m = re.search(r"bool PlayerbotAIConfig::ReloadDungeonRunKeys\(\)\s*\{", config_cpp)
    assert m, "PlayerbotAIConfig::ReloadDungeonRunKeys not found"
    start = config_cpp.index("{", m.end() - 1)
    return config_cpp[m.start():start + len(brace_block(config_cpp, start))]


def cap_assignment(config_cpp):
    body = function_body(config_cpp, r"void PlayerbotAIConfig::LoadDungeonRunKeys\(\)\s*\{")
    m = re.search(r"^[ \t]*dungeonRunMaxMinutes\s*=\s*[^;]+;", body, re.M)
    assert m, "LoadDungeonRunKeys has no dungeonRunMaxMinutes assignment"
    return m.group(0).strip()


def time_predicate(policy_h):
    m = re.search(r"TB_RUN_FN\s+bool\s+RunTimeLimitReached\([^)]*\)\s*\{", policy_h)
    assert m, "RunTimeLimitReached not found"
    start = policy_h.index("{", m.end() - 1)
    return policy_h[m.start():start + len(brace_block(policy_h, start))]


def bridge_definition(brain_cpp):
    m = re.search(r"bool ReloadRunKeys\(\)\s*\{", brain_cpp)
    if not m:
        return "bool ReloadRunKeys() { return false; }"
    start = brain_cpp.index("{", m.end() - 1)
    return brain_cpp[m.start():start + len(brace_block(brain_cpp, start))]


def build_harness(sources):
    hook = hook_branch(sources["scripts"])
    cap = cap_assignment(sources["config_cpp"])
    method = reload_method(sources["config_cpp"])
    predicate = time_predicate(sources["policy"])
    bridge = bridge_definition(sources["brain_cpp"])
    return r"""
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include "host/TbIniConfig.h"

#define TB_RUN_FN

struct LogStub {
    template <typename... A> void outError(char const*, A&&...) const {}
    template <typename... A> void outString(char const*, A&&...) const {}
};
static LogStub sLog;

class PlayerbotAIConfig {
public:
    bool enabled = true;
    bool dungeonSelfClear = true;
    bool dungeonRunWalkBackAfterWonFight = false;
    uint32 dungeonRunMaxMinutes = 0;
    TbIniConfig config;
    void LoadDungeonRunKeys();
    void LoadObservabilityRaids() {}
    bool ReloadDungeonRunKeys();
};

PlayerbotAIConfig sPlayerbotAIConfig;

void PlayerbotAIConfig::LoadDungeonRunKeys()
{
    __CAP__
}

__RELOAD_METHOD__

__TIME_PREDICATE__

class BotMgr {
public:
    static BotMgr& Instance() { static BotMgr m; return m; }
    bool Enabled() const { return true; }
};

int g_loadEngineConfigCalls = 0;
void LoadEngineConfig() { ++g_loadEngineConfigCalls; }

namespace TortoiseBots { namespace engine {
bool Built() { return true; }
bool ConfigReady() { return true; }
__BRIDGE__
} }

void ConfigHook(bool reload)
{
    __HOOK__
}

static bool Expect(bool cond, char const* what)
{
    if (!cond)
        std::printf("FAIL: %s\n", what);
    return cond;
}

static bool WriteConf(char const* path, int maxMinutes)
{
    FILE* f = std::fopen(path, "w");
    if (!f)
        return false;
    std::fprintf(f, "[AiPlayerbotConf]\nAiPlayerbot.Enabled = 1\nAiPlayerbot.DungeonRunMaxMinutes = %d\n", maxMinutes);
    std::fclose(f);
    return true;
}

int main()
{
    char const* path = "aiplayerbot.conf";
    if (!WriteConf(path, 180))
        return 2;
    if (!sPlayerbotAIConfig.config.SetSource(path))
        return 3;
    sPlayerbotAIConfig.LoadDungeonRunKeys();
    bool ok = true;
    ok &= Expect(sPlayerbotAIConfig.dungeonRunMaxMinutes == 180, "initial cap 180");
    if (!WriteConf(path, 300))
        return 2;

    // No reload keeps 180: the file changed, the running value did not.
    ok &= Expect(sPlayerbotAIConfig.dungeonRunMaxMinutes == 180, "no reload kept 180");
    ok &= Expect(RunTimeLimitReached(180ull * 60000ull, sPlayerbotAIConfig.dungeonRunMaxMinutes), "180 stops the 180 cap");
    ok &= Expect(!RunTimeLimitReached(179ull * 60000ull, sPlayerbotAIConfig.dungeonRunMaxMinutes), "179 is below the 180 cap");

    ConfigHook(true);
    ok &= Expect(sPlayerbotAIConfig.dungeonRunMaxMinutes == 300, "reload applied 300");
    ok &= Expect(!RunTimeLimitReached(180ull * 60000ull, sPlayerbotAIConfig.dungeonRunMaxMinutes), "reload allows minute 180");
    ok &= Expect(!RunTimeLimitReached(299ull * 60000ull, sPlayerbotAIConfig.dungeonRunMaxMinutes), "reload allows minute 299");
    ok &= Expect(RunTimeLimitReached(300ull * 60000ull, sPlayerbotAIConfig.dungeonRunMaxMinutes), "reload stops at 300");
    ok &= Expect(g_loadEngineConfigCalls == 0, "a ready engine reload does not call LoadEngineConfig");

    // A missing file leaves the reloaded keys as they were.
    std::remove(path);
    ConfigHook(true);
    ok &= Expect(sPlayerbotAIConfig.dungeonRunMaxMinutes == 300, "missing file preserved 300");

    // Zero disables the expiry.
    if (!WriteConf(path, 0))
        return 2;
    ConfigHook(true);
    ok &= Expect(sPlayerbotAIConfig.dungeonRunMaxMinutes == 0, "zero reload applied");
    ok &= Expect(!RunTimeLimitReached(1000000ull * 60000ull, sPlayerbotAIConfig.dungeonRunMaxMinutes), "zero disables expiry");

    if (!ok)
        return 1;
    std::printf("RESULT: PASS\n");
    return 0;
}
""".replace("__CAP__", cap).replace("__RELOAD_METHOD__", method).replace("__TIME_PREDICATE__", predicate).replace("__BRIDGE__", bridge).replace("__HOOK__", hook)


def sources():
    return {
        "scripts": read(SCRIPTS),
        "brain_cpp": read(BRAIN_CPP),
        "brain_h": read(BRAIN_H),
        "config_cpp": read(CONFIG_CPP),
        "policy": read(POLICY_H),
    }


class MaxMinutesReloadWiring(unittest.TestCase):
    def test_hook_reloads_run_keys_when_the_engine_config_is_ready(self):
        hook = hook_branch(read(SCRIPTS))
        self.assertRegex(
            hook,
            r"if \(TortoiseBots::engine::ConfigReady\(\)\)\s*TortoiseBots::engine::ReloadRunKeys\(\);"
            r"\s*else\s*\{\s*LoadEngineConfig\(\);",
            "OnConfigLoad must reload the run keys when ready, else retry LoadEngineConfig")

    def test_bridge_forwards_to_the_engine_reload(self):
        self.assertIn("bool ReloadRunKeys();", read(BRAIN_H))
        brain_cpp = read(BRAIN_CPP)
        self.assertIn("sPlayerbotAIConfig.ReloadDungeonRunKeys()", bridge_definition(brain_cpp))
        self.assertEqual(2, brain_cpp.count("bool ReloadRunKeys()"),
                         "TbEngineBrain.cpp must define the slice bridge and its slice-off stub")

    def test_reload_method_refreshes_the_whole_run_key_set(self):
        method = reload_method(read(CONFIG_CPP))
        self.assertIn("LoadDungeonRunKeys();", method)
        self.assertIn("LoadObservabilityRaids();", method)
        self.assertIn('"AiPlayerbot.DungeonRunMaxMinutes"', read(CONFIG_CPP))

    def test_harness_compiles_and_passes(self):
        if shutil.which("g++") is None:
            raise unittest.SkipTest("no g++")
        build = Path(tempfile.mkdtemp(prefix="tbf1265-"))
        try:
            fakes = build / "fakes"
            fakes.mkdir()
            (fakes / "Define.h").write_text(
                "#pragma once\n#include <cstdint>\n"
                "using uint8 = uint8_t;\nusing int8 = int8_t;\nusing uint16 = uint16_t;\nusing int16 = int16_t;\n"
                "using uint32 = uint32_t;\nusing int32 = int32_t;\nusing uint64 = uint64_t;\nusing int64 = int64_t;\n",
                encoding="utf-8")
            harness = build / "harness.cpp"
            harness.write_text(build_harness(sources()), encoding="utf-8")
            binary = build / "harness"
            cmd = ["g++", "-std=c++20", "-O1", "-Wall", "-Wextra",
                   "-I", str(fakes), "-I", str(ROOT / "forever" / "src"),
                   str(harness), str(INI_CPP), "-o", str(binary)]
            built = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
            self.assertEqual(built.returncode, 0, "did not compile:\n%s%s" % (built.stdout, built.stderr))
            ran = subprocess.run([str(binary)], cwd=build, capture_output=True, text=True, timeout=120)
            self.assertEqual(ran.returncode, 0, "failed:\n%s%s" % (ran.stdout, ran.stderr))
            self.assertIn("RESULT: PASS", ran.stdout)
        finally:
            shutil.rmtree(build, ignore_errors=True)


if __name__ == "__main__":
    unittest.main()
