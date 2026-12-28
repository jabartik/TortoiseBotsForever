"""A follower under water in a dungeon climbs out to the dry side when the path round by the floor is far longer.

The pure thresholds and the recorded Blackfathom Deeps positions are in tools/test_underwater_shore_policy.cpp; this test
pins the follow-action wiring, the existing line and door checks, the guards against combat and bot-led runs, and runs the
pure test when a working C++ compiler is available.
"""
import math
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
FOLLOW = (ROOT / "ai/playerbot/strategy/actions/FollowActions.cpp").read_text()
FOLLOW_H = (ROOT / "ai/playerbot/strategy/actions/FollowActions.h").read_text()
POLICY = ROOT / "ai/playerbot/policy/move/UnderwaterShorePolicy.h"
MANUAL = (ROOT / "docs/play/dungeons-and-raids.md").read_text()


def body(source, signature):
    start = source.index("{", source.index(signature))
    depth = 0
    for i in range(start, len(source)):
        depth += (source[i] == "{") - (source[i] == "}")
        if depth == 0:
            return source[start:i + 1]
    raise AssertionError(signature)


class UnderwaterShoreWiring(unittest.TestCase):
    def test_policy_has_the_recorded_limits(self):
        self.assertTrue(POLICY.exists(), "the underwater shore policy header is missing")
        text = POLICY.read_text()
        for line in ("kUnderwaterShortcutMaxStraightYd = 40.0f", "kUnderwaterShortcutPathRatio = 3.0f",
                     "kUnderwaterShortcutEdgeAboveYd = 2.0f", "kUnderwaterShortcutProbeMs ="):
            self.assertIn(line, text)
        for name in ("UnderwaterShortcutWanted(", "UnderwaterEdgeInBand("):
            self.assertIn(name, text)
        # The recorded tank detour: straight 20.47 yd, the recorded loop well over three times that.
        straight = math.dist((-697, -80, -36), (-716, -83, -29))
        loop = math.dist((-697, -80, -36), (-694, -70, -37))
        loop += math.dist((-694, -70, -37), (-688, -48, -37))
        loop += math.dist((-688, -48, -37), (-688, -22, -35))
        loop += math.dist((-688, -22, -35), (-703, -1, -34))
        loop += math.dist((-703, -1, -34), (-724, -55, -37))
        loop += math.dist((-724, -55, -37), (-747, -64, -30))
        self.assertGreater(straight, 20.0)
        self.assertLess(straight, 40.0)
        self.assertGreater(loop, 3.0 * straight)

    def test_pure_policy_test_runs_with_a_working_compiler(self):
        compiler = shutil.which(os.environ.get("CXX", "c++"))
        self.assertIsNotNone(compiler)
        probe = subprocess.run([compiler, "--version"], capture_output=True, text=True)
        if probe.returncode != 0:
            self.skipTest("C++ compiler unavailable")
        with tempfile.TemporaryDirectory() as folder:
            executable = Path(folder) / "test_underwater_shore_policy"
            subprocess.run([compiler, "-std=c++17", str(ROOT / "tools/test_underwater_shore_policy.cpp"),
                            "-o", str(executable)], check=True)
            subprocess.run([str(executable)], check=True)

    def test_rule_runs_in_follow_before_ordinary_follow(self):
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertIn("FollowUnderwaterShortcut(followTarget)", execute)
        self.assertLess(execute.index("ai->OwnerShoreReady() && FollowOwnerShore("),
                        execute.index("FollowUnderwaterShortcut("))
        self.assertLess(execute.index("FollowUnderwaterShortcut("), execute.index("moved = Follow("))
        self.assertLess(execute.index("FollowUnderwaterShortcut("), execute.index("FollowOwnerSteps("))

    def test_rule_guards_and_actions(self):
        self.assertIn("bool FollowUnderwaterShortcut(Unit* followTarget);", FOLLOW_H)
        self.assertIn("uint32 underwaterShortcutSpline", FOLLOW_H)
        self.assertIn("uint32 underwaterShortcutProbeMs", FOLLOW_H)
        method = body(FOLLOW, "bool FollowAction::FollowUnderwaterShortcut(")
        for token in ("ai->IsRealPlayer(followTarget)", "bot->IsUnderWater()", "BotLiquidRead(bot, level, floor, hazard)",
                      "IsInCombat()", "BOT_STATE_COMBAT", "OwnerFollowRoleAllowed(TortoiseBots::run::RunRoleOf(bot))",
                      "InWaterForApproach(guide)", "LiveGroupMembers(group)", "getPathStepFrom(",
                      "UnderwaterShortcutWanted(", "BotSwimPolicy::SurfaceTargetZ(", "FollowGroundHeight(map",
                      "UnderwaterEdgeInBand(", "FollowLineOfSight(map", "PlayerDungeonShutDoorOnWay(ai, bot,",
                      "MoveTo2(edge,", "true, true)", "NoteFollowPlace(bot, guide,",
                      "underwaterShortcutSpline == bot->movespline->GetId()"):
            self.assertIn(token, method, token)
        self.assertNotIn("TeleportTo", method)
        self.assertNotIn("MoveJump", method)
        self.assertIn("ai->StopMoving();", method)

    def test_manual_describes_the_climb_out(self):
        self.assertIn("swims up to the surface", MANUAL)
        self.assertIn("at most two yards above the water", MANUAL)


if __name__ == "__main__":
    unittest.main()
