#!/usr/bin/env python3
"""Plays the shut-door rules of a player's dungeon group for the walks to an enemy (#1319): who the rules are for, the kept
read of a way, the enemy set aside and picked up again. The functions are cut out of the module sources and compiled against
the small world of player_door_walk_fakes/scenarios.cpp. Calls g++: run on a build machine only.

Run: python3 -m unittest forever/tools/test_player_door_walk_play.py
"""
import pathlib
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "forever/tools"))
from test_raise_action_play import definition, text  # noqa: E402

SCENARIOS = ROOT / "forever/tools/player_door_walk_fakes/scenarios.cpp"
REACH = "ai/playerbot/strategy/actions/ReachTargetActions.cpp"
MEMORY = "ai/playerbot/strategy/values/LastMovementValue.h"
MOVEMENT = "ai/playerbot/strategy/actions/MovementActions.cpp"


class PlayerDoorWalkPlay(unittest.TestCase):
    def test_the_real_door_rules(self):
        cpp = text(REACH)
        names = ("PlayerDungeonRealPlayer",
                 "PlayerDungeonFollowLeader", "PlayerDungeonGates", "HasNearbyShutDoor", "PlayerDungeonHasShutDoor",
                 "PlayerDungeonShutDoorOnWay", "PlayerDungeonLeapShut", "WayToFiringPoint", "PlayerDungeonEnemyBehindDoor",
                 "PlayerDungeonFollowRouteBlocked", "PlayerDungeonFollowDoorNet")
        code = [definition(cpp, name) for name in names]
        for name, found in zip(names, code):
            self.assertTrue(found, f"function {name} not found")
        running_gate = definition(cpp, "RunWalkDoorGate")
        code[:0] = [
            running_gate, definition(cpp[cpp.index(running_gate) + len(running_gate):], "RunWalkDoorGate"),
            definition(cpp, "RunRouteDoorVetoed"),
            definition(cpp, "RunWalkDoorVetoed"),
            definition(cpp, "ClickGateWalkRunning"),
            definition(cpp, "StopClosedClickGateWalk"),
            definition(cpp, "RunWalkDoorNet"),
        ]
        doors = re.search(r"struct PlayerDungeonDoors\s*\{.*?\} playerDungeonDoors;", text(MEMORY), re.S)
        self.assertIsNotNone(doors, "struct PlayerDungeonDoors not found")
        retry = re.search(r"^constexpr uint32 kPlayerDungeonDoorRetryMs = \d+;", cpp, re.M)
        self.assertIsNotNone(retry, "kPlayerDungeonDoorRetryMs not found")
        checked = re.search(r"bool const followWalk = .*?bool const checkedWalk =[^;]*;", text(MOVEMENT), re.S)
        self.assertIsNotNone(checked, "the checked walks of MoveTo2 not found")
        # The hand-over to the ship follow (test_transport_follow_wiring.py covers it) returns before any door is asked.
        ship = re.compile(r"    if \(followWalk && \(TransportOfCompat\(bot\).*?\n        return true;\n", re.S)
        self.assertEqual(len(ship.findall(checked.group(0))), 1, "the ship hand-over of MoveTo2 not found")
        walks = ship.sub("", checked.group(0))
        with tempfile.TemporaryDirectory() as tmp:
            folder = pathlib.Path(tmp)
            (folder / "memory.inc").write_text(doors.group(0) + "\n")
            (folder / "code.inc").write_text(retry.group(0) + "\n" + "\n".join(code))
            (folder / "walk.inc").write_text(
                "static bool CheckedWalk(std::string const& name, char const* castCancelSite, "
                "ai::StandLeashSource leashSource)\n{\n    auto const getName = [&] { return name; };\n    "
                + walks + "\n    return checkedWalk;\n}\n")
            exe = folder / "play"
            built = subprocess.run(["g++", "-std=c++17", "-O0", "-I", tmp, "-I", str(ROOT), "-I", str(ROOT / "ai"),
                                    str(SCENARIOS), "-o", str(exe)], capture_output=True, text=True, timeout=140)
            self.assertEqual(built.returncode, 0, built.stderr[-4000:])
            ran = subprocess.run([str(exe)], capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stdout[-3000:] + ran.stderr[-2000:])


if __name__ == "__main__":
    unittest.main()
