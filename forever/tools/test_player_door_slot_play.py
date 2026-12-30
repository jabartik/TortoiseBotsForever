#!/usr/bin/env python3
"""Plays the player-led door checks for follow spots and crowd sidesteps.

The real door reads and actions are cut out of the module sources and compiled against the fake corridor and cage row.
Calls g++: run on a build machine only.

Run: python3 -m unittest forever/tools/test_player_door_slot_play.py
"""
import pathlib
import re
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCENARIOS = ROOT / "forever/tools/player_door_slot_fakes/scenarios.cpp"
ACTION_CPP = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
MOVEMENT_CPP = "ai/playerbot/strategy/actions/MovementActions.cpp"
MEMORY_H = "ai/playerbot/strategy/values/LastMovementValue.h"
GROUND_H = "forever/src/host/TbGroundFollowWalk.h"

HELPERS = ("HasNearbyShutDoor", "WalkCrossesShutDoor", "FirstShutDoorOnRoute", "FollowDoorObject", "FollowDoorShut",
           "PlayerDungeonRealPlayer", "PlayerDungeonFollowLeader", "PlayerDungeonGates", "FollowFindClosedDoorOnSegment")
SPOTS = ("PlayerDungeonHasShutDoor", "PlayerDungeonFollowSpot", "PlayerDungeonFollowRouteBlocked",
         "PlayerDungeonShutDoorOnWay")


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def definition(source, name):
    """The first definition of the function `name` that starts at column 0, or "" when there is none."""
    pattern = re.compile(r"^[A-Za-z_][^\n;{}()]*?[ :&*]" + re.escape(name) + r"\s*\(", re.M)
    match = pattern.search(source)
    while match:
        brace = source.find("{", match.end())
        semi = source.find(";", match.end())
        if brace != -1 and (semi == -1 or brace < semi):
            break
        match = pattern.search(source, match.end())
    if not match:
        return ""
    depth = 0
    for index in range(source.index("{", match.end()), len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[match.start():index + 1] + "\n"
    raise AssertionError(f"unbalanced body of {name}")


def cuts():
    """The pieces of the module sources the played world includes, by file name."""
    cpp = text(ACTION_CPP)
    doors = re.search(r"^ *struct PlayerDungeonDoors\n.*?\} playerDungeonDoors;$", text(MEMORY_H), re.M | re.S)
    retry = re.search(r"^constexpr uint32 kPlayerDungeonDoorRetryMs = \d+;$", cpp, re.M)
    exception = definition(text(GROUND_H), "IgnoreBrdFakeDoor")
    if not doors or not retry or not exception:
        raise AssertionError("the door memory or its retry time was not found")
    found = {name: definition(cpp, name) for name in HELPERS + SPOTS}
    sidestep = "MoveOutOfCollisionAction::Execute"
    found[sidestep] = definition(text(MOVEMENT_CPP), sidestep)
    missing = [name for name, code in found.items() if not code]
    if missing:
        raise AssertionError(f"not found: {missing}")
    return {
        "doors.inc": doors.group(0) + "\n",
        "helpers.inc": "namespace ai {\n" + exception + "}\n" + retry.group(0) + "\n" +
        "\n".join(found[name] for name in HELPERS),
        "spots.inc": "\n".join(found[name] for name in SPOTS),
        "sidestep.inc": found[sidestep],
    }


class PlayerDoorSlotPlay(unittest.TestCase):
    def test_a_side_door_keeps_the_walk_and_a_door_across_the_way_stops_it(self):
        pieces = cuts()
        with tempfile.TemporaryDirectory(prefix="player-door-slot-") as tmp:
            folder = pathlib.Path(tmp)
            for name, code in pieces.items():
                (folder / name).write_text(code)
            exe = folder / "check"
            build = subprocess.run(
                ["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", str(folder), "-I", str(ROOT), str(SCENARIOS),
                 "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr[-4000:])
            out = subprocess.run([str(exe)], capture_output=True, text=True)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)
        self.assertIn("RESULT: PASS", out.stdout)


if __name__ == "__main__":
    unittest.main()
