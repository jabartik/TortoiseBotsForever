"""Wiring pins: a direct step's action sleep survives the order wake cleanup, and a refused spline launch claims no spline.

tools/test_remote_commander_policy.cpp proves the pure rules (the sleep after the wake, the 9100/4000/0 ms answers and the
launch gate). These pins prove the live order path reaches them: RunVerb records the wanted sleep instead of setting the
clock that Run's wake cleanup wipes, Run applies it after ClearActionClock, and only a positive Launch() tags the spline
and starts the crossing sleep.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ORDERS = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
DISPATCH = (ROOT / "forever/src/host/TbOrderDispatchPure.h").read_text()
POLICY = (ROOT / "runtime/RemoteCommanderPolicy.h").read_text()


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, f"function not found: {signature_regex}"
    start = source.index("{", m.end() - 1 if source[m.end() - 1] == "{" else m.end())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class DirectMoveSleepWiring(unittest.TestCase):
    def test_direct_sleep_is_applied_after_the_wake_cleanup(self):
        run = function_body(ORDERS, r"std::string Run\(Player\* bot, PlayerbotAI\* ai, Order const& o\)\s*\{")
        self.assertIn("std::string const result = RunOrderDispatch(o.verb,", run)
        self.assertIn("[&](uint32& directSleepMs) { return RunVerb(bot, ai, o, directSleepMs); },", run)
        self.assertIn("[&] { ai->ClearActionClock(); },", run)
        self.assertIn("[&](uint32 sleepMs) { ai->SetActionDuration(sleepMs); });", run)
        # The shared dispatch runs the wake cleanup before applying the direct sleep.
        self.assertIn("std::string const result = runVerb(directSleepMs);", DISPATCH)
        self.assertIn("bool const woke = ai::OrderWakesBot(verb) && (result == \"ok\" || result.compare(0, 7, \"pending\") == 0);", DISPATCH)
        wake = DISPATCH.index("clearActionClock();")
        apply_sleep = DISPATCH.index("DirectMoveClockAfterWake(")
        self.assertLess(wake, apply_sleep)
        self.assertIn("DirectMoveClockAfterWake(woke, 0, directSleepMs, inCombat())", DISPATCH)
        self.assertIn("setActionDuration(sleepMs);", DISPATCH[apply_sleep:])
        # RunVerb records the wanted sleep; it does not set the clock before Run wipes it.
        fn = function_body(ORDERS, r"std::string RunVerb\(Player\* bot, PlayerbotAI\* ai, Order const& o, uint32& directSleepMs\)\s*\{")
        move = fn[fn.index('if (o.verb == "move-direct")'):fn.index('if (o.verb == "pullback")')]
        self.assertNotIn("SetActionDuration", move)
        self.assertIn("directSleepMs = RemoteCommander::DirectMoveSleepMs(length, speed, sPlayerbotAIConfig.reactDelay, false);", move)
        self.assertIn("directSleepMs = launched.sleepMs;", move)

    def test_only_a_launched_spline_is_tagged_and_sleeps(self):
        fn = function_body(ORDERS, r"std::string RunVerb\(Player\* bot, PlayerbotAI\* ai, Order const& o, uint32& directSleepMs\)\s*\{")
        move = fn[fn.index('if (o.verb == "move-direct")'):fn.index('if (o.verb == "pullback")')]
        self.assertIn("int32 const launchMs = init.Launch();", move)
        self.assertIn("RemoteCommander::DirectFollowerLaunchResult(\n                launchMs,", move)
        self.assertIn("ai->GetAiObjectContext()->GetValue<ai::LastMovement&>(\"last movement\")->Get().directFollowerSplineId = launched.splineId;", move)
        self.assertIn("inline DirectFollowerLaunch DirectFollowerLaunchResult(int32_t launchDurationMs, uint32_t splineId, uint32_t wantedSleepMs)", POLICY)
        self.assertIn("if (launchDurationMs <= 0)\n        return {};", POLICY)

    def test_policy_applies_the_direct_sleep_after_the_wake(self):
        self.assertIn("inline uint32_t DirectMoveClockAfterWake(bool woke, uint32_t sleepBeforeWakeMs, uint32_t directSleepMs, bool inCombat)", POLICY)
        self.assertIn("uint32_t const surviving = woke ? 0u : sleepBeforeWakeMs;", POLICY)
        self.assertIn("inline uint32_t DirectMoveSleepMs(float lengthYd, float speedYdPerSec, uint32_t reactDelayMs, bool follower)", POLICY)


if __name__ == "__main__":
    unittest.main()
