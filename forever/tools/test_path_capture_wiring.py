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
check('GetBoolDefault("TortoiseBots.Dashboard.PathCapture", false, true)' in body("LoadFeeds"), "read with default off")
check("s.paths.Clear()" not in body("LoadFeeds"), "switching it off keeps what was sent until it is taken back")
calls = [line.strip() for line in FEEDS.splitlines() if "SendPaths(" in line and not line.startswith("void ")]
check(len(calls) == 2, "two calls of SendPaths: the watch, and the take-back with the feeds off")
fill = body("FillFeeds")
check("if (s.pathCapture || s.paths.Size())\n            SendPaths(" in fill, "behind the key, or for what was sent before it went off")
check("SendPaths(binding, s.pathCapture && (binding.run.present || watch.combat));" in fill,
      "only a run or a fight is watched, and nothing with the key off")
off = fill[:fill.index("s.paths.Clear();")]
check("SendPaths(binding, false);" in off, "feeds off takes the records back before forgetting them")
send = FEEDS[FEEDS.index("void SendPaths("):FEEDS.index("\n}\n", FEEDS.index("void SendPaths("))]
check("BOT_PATHS" not in FEEDS, "the datagram is built only by the policy's BuildPayload")
check(FEEDS.count("PC::BuildPayload") == 1 and "PC::BuildPayload" in send, "sent from SendPaths alone")
for banned in ("PathGenerator", "getPathTo", "CalculatePath", "MovePoint", "MoveTo", "StopMoving", "MotionMaster",
               "setPath", "->Set(", ".Set(", "MoveSplineInit"):
    check(banned not in send, f"SendPaths must not use {banned}")
check(not re.search(r"\bmove\.\w+\s*(=[^=]|\+\+|\.clear)", send), "the movement memory is only read")
# The movement code: the destination MoveTo2 was asked for is noted by exactly two writes behind the switch, and read by none.
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text(encoding="utf-8")
SWITCH = "if (TortoiseBots::PathCapture::noteRequests.load(std::memory_order_relaxed))\n"
ASKED = ("    " + SWITCH + "    {\n        lastMove.requestedEnd = endPosRequested;\n"
         "        lastMove.requestedTry = lastMove.moveTries;\n        lastMove.requestedSplineId = 0;\n    }\n")
LAUNCHED = "    " + SWITCH + "        lastMove.requestedSplineId = dispatchLaunched ? lastMove.splineId : 0;\n"
start = MOVE.index("bool MovementAction::MoveTo2(")
move_to = MOVE[start:MOVE.index("\n}\n", start)]
check(move_to.count(ASKED) == 1 and "++lastMove.moveTries;" in move_to.split(ASKED)[0], "the destination is noted after the try is counted")
check(move_to.count(LAUNCHED) == 1 and move_to.index(LAUNCHED) > move_to.index("DispatchMovement("),
      "and the spline after the dispatch")
left = MOVE.replace(ASKED, "").replace(LAUNCHED, "")
for word in ("requestedEnd", "requestedTry", "requestedSplineId", "noteRequests"):
    check(word not in left, f"MovementActions.cpp uses {word} outside the two writes")
FEEDS = (ROOT / "forever/src/host/cmd/TbCmdFeeds.cpp").read_text(encoding="utf-8")
check("(launched || refused) && move.requestedEnd.isValid() &&" in FEEDS, "a broken destination (NaN) is never sent: it would spoil the JSON")
MEMORY = "ai/playerbot/strategy/values/LastMovementValue.h"
for path in (ROOT / "ai/playerbot").rglob("*"):
    if path.suffix not in (".cpp", ".h") or path.name == "MovementActions.cpp":
        continue
    text = path.read_text(encoding="utf-8", errors="replace")
    if path.relative_to(ROOT).as_posix() == MEMORY:
        text = re.sub(r"^ *(requestedEnd|requestedTry|requestedSplineId) = other\.\1;\n", "", text, flags=re.M)
        text = re.sub(r"^ *(WorldPosition requestedEnd|uint32 requestedTry = 0|uint32 requestedSplineId = 0);\n", "", text, flags=re.M)
        text = re.sub(r"^ *//.*\n", "", text, flags=re.M)
    for word in ("requestedEnd", "requestedTry", "requestedSplineId", "noteRequests", "PathCapture"):
        check(word not in text, f"{path.name} mentions {word}")
check("PC::noteRequests.store(s.pathCapture" in body("LoadFeeds"), "the switch follows the key")
check("move.requestedSplineId == sample.splineId" in send and "move.requestedTry == move.moveTries" in send,
      "sent only for the walk it launched or a refused newest try")

for what in failed:
    print("FAIL:", what)
if failed:
    sys.exit(1)
print("test_path_capture_wiring: all checks passed")
