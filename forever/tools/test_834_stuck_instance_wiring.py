"""Wiring pins for the instance guard on the stuck rescue: a run's bot is never relocated out of its dungeon.

The decision is pure (ai/playerbot/policy/travel/LongStuckRescuePolicy.h) and
forever/tools/test_long_stuck_rescue_policy.cpp exercises it standalone. These pins prove the decision is
reached from the live code: the long-stuck triggers do not fire inside an instance, the unstuck action
refuses the hearth/repop chain there, and the repop action is useless inside one. The mutation at the end
shows the standalone test catches the old rule (a dungeon bot may be relocated).

Run: python3 -m unittest forever/tools/test_834_stuck_instance_wiring.py
"""
import pathlib
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
POLICY_REL = pathlib.Path("ai/playerbot/policy/travel/LongStuckRescuePolicy.h")
POLICY = (ROOT / POLICY_REL).read_text()
UNSTUCK = (ROOT / "ai/playerbot/strategy/actions/UnstuckAction.cpp").read_text()
TRIGGERS = (ROOT / "ai/playerbot/strategy/triggers/StuckTriggers.h").read_text()
RELEASE = (ROOT / "ai/playerbot/strategy/actions/ReleaseSpiritAction.h").read_text()
TEST_CPP = ROOT / "forever/tools/test_long_stuck_rescue_policy.cpp"

GUARD = "StuckRescueMayRelocate(bot"
INSTANCE_EXPR = "GetMap()->Instanceable()"
LIVE_TRIGGER_GUARD = "bot && bot->IsAlive() && !StuckRescueMayRelocate(bot"
LIVE_REPOP_GUARD = "bot->IsAlive() && !StuckRescueMayRelocate(bot"


def block(text, start_marker, end_marker):
    start = text.index(start_marker)
    end = text.index(end_marker, start)
    return text[start:end]


def func(text, signature):
    """The text of the function whose definition line contains `signature` (up to its closing brace)."""
    i = text.index(signature)
    j = text.index("{", i)
    depth = 0
    for k in range(j, len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[i:k + 1]
    raise AssertionError(signature)


def compile_and_run(source, binary, includes):
    if shutil.which("g++") is None:
        raise unittest.SkipTest("no g++")
    args = ["g++", "-std=c++17", "-O1", "-Wall", "-Wextra"]
    for include in includes:
        args += ["-I", str(include)]
    args += [str(source), "-o", str(binary)]
    built = subprocess.run(args, capture_output=True, text=True, timeout=120)
    if built.returncode != 0:
        raise AssertionError("compile failed:\n" + built.stdout + built.stderr)
    return subprocess.run([str(binary)], capture_output=True, text=True, timeout=120)


class RescueRule(unittest.TestCase):
    def test_the_rule_is_a_place_rule_not_a_target_rule(self):
        self.assertIn("inline bool StuckRescueMayRelocate(bool onInstanceMap)", POLICY)
        self.assertIn("return !onInstanceMap;", POLICY)

    def test_a_dungeon_or_raid_bot_is_never_relocated(self):
        build = pathlib.Path(tempfile.mkdtemp(prefix="tbf834-"))
        try:
            ran = compile_and_run(TEST_CPP, build / "pure", [ROOT])
            self.assertEqual(0, ran.returncode, ran.stdout + ran.stderr)
            self.assertIn("RESULT: PASS", ran.stdout)
        finally:
            shutil.rmtree(build, ignore_errors=True)


class TriggersStayQuietInside(unittest.TestCase):
    def test_both_long_stuck_triggers_read_the_rule(self):
        self.assertIn('#include "playerbot/policy/travel/LongStuckRescuePolicy.h"', TRIGGERS)
        move = block(TRIGGERS, "class MoveLongStuckTrigger", "class CombatStuckTrigger")
        combat = block(TRIGGERS, "class CombatLongStuckTrigger", "class LeaderIsAfkTrigger")
        self.assertIn(LIVE_TRIGGER_GUARD, move)
        self.assertIn(INSTANCE_EXPR, move)
        self.assertIn(LIVE_TRIGGER_GUARD, combat)
        self.assertIn(INSTANCE_EXPR, combat)

    def test_the_guard_is_read_before_the_stuck_clocks(self):
        # The guard has to come before the work that leads to the rescue (the progress reads and the
        # TellDebug rows), not after the action was already selected.
        move = block(TRIGGERS, "class MoveLongStuckTrigger", "class CombatStuckTrigger")
        self.assertLess(move.index(LIVE_TRIGGER_GUARD), move.index('"time since last change", "experience"'))
        combat = block(TRIGGERS, "class CombatLongStuckTrigger", "class LeaderIsAfkTrigger")
        self.assertLess(combat.index(LIVE_TRIGGER_GUARD), combat.index('"time since last change", "experience"'))


class ActionsRefuseTheChainInside(unittest.TestCase):
    def test_the_unstuck_action_refuses_the_relocation_chain(self):
        self.assertIn('#include "playerbot/policy/travel/LongStuckRescuePolicy.h"', UNSTUCK)
        rescue = func(UNSTUCK, "static bool LongStuckRescue(")
        self.assertIn(GUARD, rescue)
        self.assertIn(INSTANCE_EXPR, rescue)
        # The guard answers with the reset-only action, and no relocation call may run before it.
        self.assertLess(rescue.index(GUARD), rescue.index('DoSpecificAction("hearthstone"'))
        self.assertIn('TellDebug(master, "Unstuck: inside a dungeon or raid; resetting instead of relocating."',
                      rescue)

    def test_the_repop_action_is_useless_inside_an_instance(self):
        self.assertIn('#include "playerbot/policy/travel/LongStuckRescuePolicy.h"', RELEASE)
        repop = block(RELEASE, "class RepopAction", "class SelfResurrectAction")
        useful = func(repop, "virtual bool isUseful() override")
        self.assertIn(LIVE_REPOP_GUARD, useful)
        self.assertIn(INSTANCE_EXPR, useful)
        self.assertLess(useful.index(LIVE_REPOP_GUARD), useful.index("return true;"))


class MutationCaught(unittest.TestCase):
    def test_the_old_rule_fails_the_standalone_test(self):
        # The mutation is the bug: a dungeon bot is allowed to be relocated. The test must reject it.
        mutated = POLICY.replace("return !onInstanceMap;", "return true;")
        self.assertNotEqual(POLICY, mutated)
        build = pathlib.Path(tempfile.mkdtemp(prefix="tbf834-mut-"))
        try:
            include_root = build / "include"
            target = include_root / POLICY_REL
            target.parent.mkdir(parents=True)
            target.write_text(mutated)
            ran = compile_and_run(TEST_CPP, build / "mutated", [include_root, ROOT])
            self.assertNotEqual(0, ran.returncode, "the mutated rule must not pass")
            self.assertIn("RESULT: FAIL", ran.stdout)
        finally:
            shutil.rmtree(build, ignore_errors=True)


if __name__ == "__main__":
    unittest.main()
