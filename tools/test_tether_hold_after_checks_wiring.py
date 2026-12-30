#!/usr/bin/env python3
"""Wiring checks for the fight-tether target hold after the walk checks (TortoiseBots.Run.TetherHoldAfterChecks, off by default; #1265).

The hold must not be stamped for a walk the host refuses or fails to remember. Off (today), FightTetherSupervise stamps it when the
policy chose the walk; on, the host stamps it in SuperviseFightTether only after PartyWalkAllowed, StandLeashWalkBackVetoed and
StandLeashWalkBackRemember pass. The hold's own policy is tested in tools/test_fight_tether_policy.cpp.

No compiler is needed: `python3 -m unittest tools/test_tether_hold_after_checks_wiring.py`
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.TetherHoldAfterChecks"


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, signature):
    start_sig = source.index(signature)
    start = source.index("{", start_sig)
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class KeyPlumbing(unittest.TestCase):
    def test_run_glue_reads_the_key_with_default_false(self):
        glue = text("forever/src/host/run/TbRun.cpp")
        self.assertIn("out.holdAfterChecks = tbhost::livekeys::Get().tetherHoldAfterChecks;", glue)

    def test_policy_carries_the_flag_and_defaults_off(self):
        policy = text("ai/playerbot/policy/combat/FightTetherPolicy.h")
        self.assertIn("bool holdAfterChecks = false;", policy)

    def test_shipped_conf_default_is_zero(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 0$")
        self.assertIn(f"#    {KEY}", conf)

    def test_docs_row_present(self):
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `0` |", docs)


class HoldAfterTheWalkChecks(unittest.TestCase):
    def test_supervise_holds_only_when_the_key_is_off(self):
        body = function_body(text("ai/playerbot/strategy/actions/ReachTargetActions.cpp"),
                             "bool ai::FightTetherSupervise(PlayerbotAI* ai, Player* bot, float& wx, float& wy, float& wz)")
        self.assertIn("if (!FightTetherHoldAwaitsWalk(tether))", body)
        gate = body.index("if (!FightTetherHoldAwaitsWalk(tether))")
        self.assertLess(gate, body.index("FightTetherHoldTarget("))

    def test_host_stamps_the_hold_only_after_the_walk_checks_and_remember(self):
        orders = text("forever/src/host/TbOrders.cpp")
        body = function_body(orders, "void SuperviseFightTether(Player* bot, PlayerbotAI* ai, bool leashWalked)")
        call = body.index("ai::FightTetherHoldCurrentTarget(ai, bot);")
        for check in ("PartyWalkAllowed(ai, wx, wy, wz)", "ai::StandLeashWalkBackVetoed(ai, bot, wx, wy, wz)",
                      "ai::StandLeashWalkBackRemember(ai, bot)", "RecordGuardedPartyWalk(bot, wx, wy, wz)"):
            self.assertLess(body.index(check), call, check)

    def test_hold_current_target_is_deferred_and_stamps_the_hold(self):
        cpp = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.assertIn("void FightTetherHoldCurrentTarget(PlayerbotAI* ai, Player* bot);",
                      text("ai/playerbot/FightTetherGlue.h"))
        body = function_body(cpp, "void ai::FightTetherHoldCurrentTarget(PlayerbotAI* ai, Player* bot)")
        self.assertIn("!FightTetherHoldAwaitsWalk(tether)", body)
        self.assertIn('GetValue<Unit*>("current target")', body)
        self.assertIn("FightTetherHoldTarget(", body)

    def test_cpp_policy_test_pins_the_default_off(self):
        tests = text("tools/test_fight_tether_policy.cpp")
        self.assertIn("FightTetherHoldAwaitsWalk(t)", tests)
        policy = text("ai/playerbot/policy/combat/FightTetherPolicy.h")
        self.assertRegex(policy, r"inline bool FightTetherHoldAwaitsWalk\(FightTether const& t\)")


if __name__ == "__main__":
    unittest.main()
