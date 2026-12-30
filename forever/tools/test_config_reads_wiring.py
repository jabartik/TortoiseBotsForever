#!/usr/bin/env python3
"""The core warns at every read of a setting the conf lacks. So every read of ours is quiet, one summary line names how
many are missing, and no read runs outside a config load: what the running server asks for is in TbLiveKeys.

Run: python3 forever/tools/test_config_reads_wiring.py
"""
import pathlib
import re
import subprocess
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
READ = re.compile(r"sConfigMgr->Get\w+Default\s*\(")

# Functions that run only at a config load or once at the start.
LOADERS = {
    "BotMgr::LoadConfig", "LoadConfig", "LoadFeeds", "Load", "ConfigMs", "ReadRestLines", "SecondsOf", "OnConfigLoad",
    "OnWorldInitialized", "LogMissing", "DataFilePath", "LogsDirPath", "Start", "ReadConfigPair", "ServerTcpPorts",
    "RefillAtStartup", "PlayerbotAIConfig::Initialize", "LogDungeonSettingsAtStartup",
}
# Reads that run while the server runs and stay live, each with its reason.
LIVE = {
    "forever/src/host/TbAddonInfo.cpp": "`.tb feature` and `.tb conf` list the keys as the conf has them now",
    "forever/src/host/TbEngineBrain.cpp": "EnsureConfig, once, at the first engine start",
    "forever/src/host/hire/TbHireLifecycle.cpp": "a function static: one read a run",
    "forever/src/host/TbHostAhBot.cpp": "BuyerRefusal reads once (refusalRead)",
    "ai/playerbot/PlayerbotAIConfig.cpp": "logsDirPath asks the core's own LogsDir, which worldserver.conf always has",
}


def sources():
    for top in ("forever/src", "ai", "runtime"):
        for path in sorted((ROOT / top).rglob("*")):
            if path.suffix in (".cpp", ".h"):
                yield path


def code(path):
    """The file with // comments blanked (the reads are never inside /* */ here)."""
    return "\n".join(re.sub(r"//.*", "", line) for line in path.read_text(encoding="utf-8", errors="replace").split("\n"))


def call_args(text, start):
    """The top-level arguments of the call whose '(' is at start."""
    depth, args, last, i, quote = 0, [], start + 1, start, None
    while i < len(text):
        c = text[i]
        if quote:
            if c == "\\":
                i += 1
            elif c == quote:
                quote = None
        elif c in "\"'":
            quote = c
        elif c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
            if depth == 0:
                args.append(text[last:i].strip())
                return args
        elif c == "," and depth == 1:
            args.append(text[last:i].strip())
            last = i + 1
        i += 1
    raise AssertionError("unbalanced call")


def enclosing(text, pos):
    """The name of the function the offset is in: the nearest header before an unclosed '{' that is not a statement."""
    depth = 0
    for i in range(pos, -1, -1):
        c = text[i]
        if c == "}":
            depth += 1
        elif c == "{":
            if depth:
                depth -= 1
                continue
            head = text[:i].rstrip()
            cut = max(head.rfind(";"), head.rfind("{"), head.rfind("}"))
            head = head[cut + 1:].strip()
            m = re.search(r"([A-Za-z_][\w:]*)\s*\([^()]*(?:\([^()]*\)[^()]*)*\)\s*(?:const\s*)?(?:override\s*)?$", head)
            if not m or m.group(1) in ("if", "for", "while", "switch", "catch") or "](" in head or head.endswith("]"):
                continue
            return m.group(1)
    return "?"


class ConfigReads(unittest.TestCase):
    def reads(self):
        for path in sources():
            text = code(path)
            for m in READ.finditer(text):
                name = path.relative_to(ROOT).as_posix()
                yield name, text.count("\n", 0, m.start()) + 1, text, m

    def test_every_read_is_quiet(self):
        loud = ["%s:%d" % (name, line) for name, line, text, m in self.reads()
                if len(call_args(text, m.end() - 1)) != 3 or call_args(text, m.end() - 1)[2] != "true"]
        self.assertEqual([], loud, "a read without quiet = true logs a warning at every call: %d" % len(loud))

    def test_no_read_outside_a_config_load(self):
        stray = []
        for name, line, text, m in self.reads():
            if name == "forever/src/host/TbLiveKeys.cpp" or name in LIVE:
                continue
            if enclosing(text, m.start()) not in LOADERS:
                stray.append("%s:%d in %s" % (name, line, enclosing(text, m.start())))
        self.assertEqual([], stray, "a read while the server runs: put it in TbLiveKeys: %d" % len(stray))

    def test_key_list_matches_the_dist(self):
        self.assertEqual(0, subprocess.run([sys.executable, str(ROOT / "forever" / "tools" / "gen_config_keys.py"),
                                            "--check"]).returncode)

    def test_live_key_defaults_are_the_shipped_ones(self):
        dist = (ROOT / "forever" / "conf" / "tortoisebots.conf.dist").read_text(encoding="utf-8")
        live = code(ROOT / "forever" / "src" / "host" / "TbLiveKeys.cpp")
        shipped = dict(re.findall(r'^([A-Za-z][A-Za-z0-9_.]+)\s*=\s*"?([^"\n]*?)"?\s*$', dist, re.M))
        read = re.findall(r'(?:flag|number)\("([^"]+)", (true|false|-?\d+)\)', live)
        self.assertGreater(len(read), 30)
        for key, fallback in read:
            if key.startswith("TortoiseBots.") and key not in ("TortoiseBots.Pool.ScatterMinLevel",
                                                               "TortoiseBots.Dashboard.HttpPort"):
                want = {"true": "1", "false": "0"}.get(fallback, fallback)
                self.assertEqual(want, shipped.get(key), key)

    def test_live_keys_load_first_and_one_summary(self):
        scripts = code(ROOT / "forever" / "src" / "TbScripts.cpp")
        for hook in ("void OnConfigLoad(bool reload) override", "void OnWorldInitialized() override"):
            body = scripts[scripts.index(hook):]
            self.assertIn("tbhost::livekeys::LoadConfig();", body[:200], hook)
        self.assertEqual(1, scripts.count("tbhost::livekeys::LogMissing();"))


if __name__ == "__main__":
    unittest.main()
