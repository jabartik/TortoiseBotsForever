#!/usr/bin/env python3
"""TortoiseBots.Dashboard.PathCapture (#1274): read only, off by default, nothing at all while off.

The pure part is tools/test_path_capture_policy.cpp. This checks the wiring in the feed: the key and its default, that the
one place that collects and sends is behind it, and that the collection asks for no path and writes no movement state.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FEEDS = (ROOT / "forever/src/host/cmd/TbCmdFeeds.cpp").read_text(encoding="utf-8")
CONF = (ROOT / "forever/conf/tortoisebots.conf.dist").read_text(encoding="utf-8")
failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


def body(name):
    at = re.search(rf"^void {name}\([^)]*\)\n\{{\n", FEEDS, re.M)
    if not at:
        check(False, f"{name} not found")
        return ""
    return FEEDS[at.end():FEEDS.index("\n}\n", at.end())]


check(re.search(r"^TortoiseBots\.Dashboard\.PathCapture = 0$", CONF, re.M), "conf.dist ships the key at 0")
check('GetBoolDefault("TortoiseBots.Dashboard.PathCapture", false)' in body("LoadFeeds"), "read with default off")
check("s.paths.Clear()" in body("LoadFeeds"), "switching it off forgets what was seen")
calls = [line.strip() for line in FEEDS.splitlines() if "SendPaths(" in line and not line.startswith("void ")]
check(len(calls) == 1, "one call of SendPaths")
check("if (s.pathCapture)\n            SendPaths(" in body("FillFeeds"), "and it is behind the key")
check("SendPaths(binding, binding.run.present || watch.combat);" in body("FillFeeds"), "only a run or a fight is watched")
send = FEEDS[FEEDS.index("void SendPaths("):FEEDS.index("\n}\n", FEEDS.index("void SendPaths("))]
check("BOT_PATHS" not in FEEDS, "the datagram is built only by the policy's BuildPayload")
check(FEEDS.count("PC::BuildPayload") == 1 and "PC::BuildPayload" in send, "sent from SendPaths alone")
for banned in ("PathGenerator", "getPathTo", "CalculatePath", "MovePoint", "MoveTo", "StopMoving", "MotionMaster",
               "setPath", "->Set(", ".Set(", "MoveSplineInit"):
    check(banned not in send, f"SendPaths must not use {banned}")
check(not re.search(r"\bmove\.\w+\s*(=[^=]|\+\+|\.clear)", send), "the movement memory is only read")
# The movement code itself knows nothing of the capture.
for path in (ROOT / "ai/playerbot").rglob("*.cpp"):
    text = path.read_text(encoding="utf-8", errors="replace")
    check("PathCapture" not in text, f"{path.name} mentions PathCapture")

for what in failed:
    print("FAIL:", what)
if failed:
    sys.exit(1)
print("test_path_capture_wiring: all checks passed")
