#!/usr/bin/env python3
"""Wiring checks for the fight-tether idle guard (TortoiseBots.Run.TetherIdleGuard, off by default; brd-r23-1217 Fix B).

The behaviour is tested in C++ (tools/test_fight_tether_policy.cpp, the ring and wake policy). This file pins the pieces that connect
it: the key read by the run glue with default false, the policy field it sets, its default in the shipped conf, its docs row, the
guard's place in FightTetherSupervise (after the headway note, which a refusal counts as, and before the hazard reads, which it
re-asks after a moved point), and the guard being gated on the key.

No compiler is needed: `python3 -m unittest tools/test_tether_idle_guard_wiring.py`
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.TetherIdleGuard"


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


class KeyIsReadAndDefaultsOff(unittest.TestCase):
    def test_run_glue_reads_the_key_with_default_false(self):
        glue = text("forever/src/host/run/TbRun.cpp")
        self.assertIn(f'out.idleGuard = sConfigMgr->GetBoolDefault("{KEY}", false);', glue)

    def test_policy_carries_the_flag_and_defaults_off(self):
        policy = text("ai/playerbot/policy/combat/FightTetherPolicy.h")
        self.assertIn("bool idleGuard = false;", policy)

    def test_shipped_conf_default_is_zero(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 0$")

    def test_docs_row_present(self):
        docs = text("docs/server/configuration.md")
        self.assertIn(f"| `{KEY}` | `0` |", docs)


class GuardInTheSupervise(unittest.TestCase):
    def setUp(self):
        self.body = function_body(text("ai/playerbot/strategy/actions/ReachTargetActions.cpp"),
                                  "bool ai::FightTetherSupervise(PlayerbotAI* ai, Player* bot, float& wx, float& wy, float& wz)")

    def test_guard_is_gated_on_the_tether_flag(self):
        self.assertIn("if (tether.idleGuard)", self.body)
        self.assertIn("ai::FightTetherIdleGuardWanted(tether,", self.body)

    def test_guard_picks_its_point_from_the_ring(self):
        self.assertIn("ai::FightTetherIdleRingPick(", self.body)
        self.assertIn("FightTetherRingRadiusYd(tether, m)", self.body)

    def test_guard_runs_after_the_headway_note_and_before_the_hazard_read(self):
        headway = self.body.index("FightTetherNoteWalkHeadway(walked")
        guard = self.body.index("if (tether.idleGuard)")
        hazard_branch = self.body.index("if (hazardNear)")
        self.assertLess(headway, guard)
        self.assertLess(guard, hazard_branch)

    def test_guard_refusal_is_logged_and_moved_point_rechecks_hazards(self):
        self.assertIn("keeps %s off idle %u (%.1f yd): no clear point", self.body)
        self.assertIn("hazardNear = FightTetherHazardNear(ai, bot, wx, wy, wz, hazardAtMember);", self.body)

    def test_the_hazard_flag_is_not_const_any_more(self):
        self.assertIn("bool hazardNear = FightTetherHazardNear(", self.body)


class PolicyHelpersPresent(unittest.TestCase):
    def test_pure_ring_and_wake_policy_is_declared(self):
        policy = text("ai/playerbot/policy/combat/FightTetherPolicy.h")
        for name in ("FightTetherIdleGuardWanted", "FightTetherRingRadiusYd", "FightTetherRingPoint",
                     "FightTetherPointWakesIdle", "FightTetherIdleRingPick"):
            self.assertRegex(policy, rf"inline [^\n]*\b{name}\(")

    def test_slack_and_ring_constants_match_the_spec(self):
        policy = text("ai/playerbot/policy/combat/FightTetherPolicy.h")
        self.assertRegex(policy, r"kFightTetherIdleSlackYd = 2\.0f;")
        self.assertRegex(policy, r"kFightTetherRingMarginYd = 3\.0f;")
        self.assertRegex(policy, r"kFightTetherRingPoints = 24;")

    def test_cpp_tests_cover_the_guard(self):
        tests = text("tools/test_fight_tether_policy.cpp")
        for name in ("FightTetherIdleGuardWanted", "FightTetherPointWakesIdle", "FightTetherIdleRingPick"):
            self.assertIn(name, tests)


if __name__ == "__main__":
    unittest.main()
