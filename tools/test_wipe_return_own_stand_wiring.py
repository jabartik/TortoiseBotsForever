#!/usr/bin/env python3
"""Wiring checks for the wipe return's own-stand exemption (TortoiseBots.Run.WipeReturnOwnStand, off by default).

The behaviour is tested in C++ (tools/test_dungeon_run_policy.cpp TestWipeReturnOwnStand*); this file pins the glue
and files that connect it: the key read by ReadConfig and copied by ApplyConfig, the shipped conf default, the docs
row, the facts coverage row, the single Run marker and its one clear, the two refusal call sites, and that
ScopeStandPullFacts and TbRun.cpp are unchanged from tbf/live/rolling.

No compiler is needed: `python3 -I tools/test_wipe_return_own_stand_wiring.py`
"""
import re
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.WipeReturnOwnStand"


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, name):
    m = re.search(r"^[^\n]*\b" + re.escape(name) + r"\s*\([^)]*\)\s*\{", source, re.M)
    if not m:
        raise AssertionError(f"{name} not found")
    start = source.index("{", m.start())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[m.start():i + 1]
    raise AssertionError(f"{name} has no closing brace")


def git_show(rel):
    r = subprocess.run(["git", "-C", str(ROOT), "show", f"tbf/live/rolling:{rel}"],
                       capture_output=True, text=True)
    return r.stdout if r.returncode == 0 else None


def without_ledge_hold_function(source):
    i = source.find("bool LedgeHoldOfMember(")
    if i < 0:
        return source
    start = source.index("{", i)
    depth = 0
    for j in range(start, len(source)):
        if source[j] == "{":
            depth += 1
        elif source[j] == "}":
            depth -= 1
            if depth == 0:
                return source[:i].rstrip() + "\n\n" + source[j + 1:].lstrip()
    raise AssertionError("LedgeHoldOfMember has no closing brace")


def tb_run_equal(base, current):
    return without_ledge_hold_function(base) == without_ledge_hold_function(current)


class KeyIsReadAndDefaultsOff(unittest.TestCase):
    def test_read_config_reads_the_key_with_default_zero(self):
        glue = text("forever/src/host/run/TbRunFacts.cpp")
        body = function_body(glue, "ReadConfig")
        self.assertIn(f'c.wipeReturnOwnStand = sConfigMgr->GetBoolDefault("{KEY}", false);', body)

    def test_apply_config_copies_the_key_into_facts(self):
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("bool wipeReturnOwnStand = false;", pure)
        self.assertIn("f.wipeReturnOwnStand = c.wipeReturnOwnStand;",
                      function_body(pure, "ApplyConfig"))

    def test_policy_facts_flag_defaults_off(self):
        self.assertIn("bool wipeReturnOwnStand = false;", text("runtime/DungeonRunPolicy.h"))

    def test_shipped_conf_default_is_zero(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 0$")

    def test_docs_row_present(self):
        self.assertRegex(text("docs/server/configuration.md"), rf"(?m)^\| `{re.escape(KEY)}` \| `0` \|")

    def test_facts_coverage_row_and_table_line(self):
        tsv = text("forever/docs/RUN-S6-F-FIELDS.tsv")
        self.assertRegex(tsv, r"(?m)^wipeReturnOwnStand\t\d+\tA\tconfig\t")
        self.assertIn('put("wipeReturnOwnStand", C,', text("forever/tools/facts_f6_table.py"))


class PolicyWiring(unittest.TestCase):
    def setUp(self):
        self.policy = text("runtime/DungeonRunPolicy.h")

    def test_marker_field_and_writes(self):
        self.assertIn("std::size_t wipedPullStep = static_cast<std::size_t>(-1);", self.policy)
        writes = [m.start() for m in re.finditer(r"\br\.wipedPullStep\s*=(?!=)", self.policy)]
        self.assertEqual(len(writes), 3, "wipedPullStep must be written only at set, NextStep clear and EndRunEarly")
        set_pos = self.policy.index(
            "if (wipe && f.wipeReturnOwnStand && s->kind == PlanStepKind::Pull && StandPullFightPoint(r, *s))\n"
            "        r.wipedPullStep = r.step;")
        next_pos = self.policy.index(
            "r.step = StepAfter(r, full);\n"
            "    if (r.wipedPullStep != static_cast<std::size_t>(-1) && r.step > r.wipedPullStep)\n"
            "        r.wipedPullStep = static_cast<std::size_t>(-1);")
        end_pos = self.policy.index(
            "r.wipeReturnStandRow = false;\n    r.wipedPullStep = static_cast<std::size_t>(-1);\n"
            "    r.standRefused = false;")
        set_write = set_pos + len("if (wipe && f.wipeReturnOwnStand && s->kind == PlanStepKind::Pull && StandPullFightPoint(r, *s))\n        ")
        next_write = next_pos + len("r.step = StepAfter(r, full);\n    if (r.wipedPullStep != static_cast<std::size_t>(-1) && r.step > r.wipedPullStep)\n        ")
        end_write = end_pos + len("r.wipeReturnStandRow = false;\n    ")
        self.assertIn(set_write, writes)
        self.assertIn(next_write, writes)
        self.assertIn(end_write, writes)

    def test_exemption_definition(self):
        body = function_body(self.policy, "WipeOwnStandExempt")
        self.assertIn("WipeOwnStandExempt(const Run& r, const Facts& f, std::size_t pullIdx)", body)
        for part in ("f.wipeReturnOwnStand", "r.wipedPullStep == pullIdx", "f.leadAlive", "!f.anyInCombat"):
            self.assertIn(part, body)

    def test_own_stand_helper_uses_existing_identity(self):
        body = function_body(self.policy, "OwnStandStillHeld")
        self.assertIn("PointInLiquid", body)
        self.assertIn("LiveHostileHoldsPoint", body)
        self.assertIn("OwnPullUnit(f, pull, u)", body)

    def test_helpers_are_called_only_at_refusals_a_and_b(self):
        a_start = self.policy.index("inline bool StandFightBackMoveClearGate")
        a_end = self.policy.index("inline void MoveStep", a_start)
        b_start = self.policy.index("inline const UnitFact* PatrolStandPullGate")
        b_end = self.policy.index("inline bool StandFightBackMoveClearGate", b_start)
        for name in ("WipeOwnStandExempt", "OwnStandStillHeld"):
            calls = []
            for m in re.finditer(r"\b" + name + r"\s*\(", self.policy):
                line_start = self.policy.rfind("\n", 0, m.start()) + 1
                if "inline bool" not in self.policy[line_start:m.start()]:
                    calls.append(m.start())
            self.assertEqual(len(calls), 2, f"{name} must have exactly the two refusal call sites")
            self.assertEqual(sum(1 for c in calls if a_start < c < a_end), 1,
                             f"{name} must be called at refusal A")
            self.assertEqual(sum(1 for c in calls if b_start < c < b_end), 1,
                             f"{name} must be called at refusal B")

    def test_refusal_a_filtered_read_and_pass_note(self):
        body = function_body(self.policy, "StandFightBackMoveClearGate")
        self.assertIn("if (!OwnPullUnit(f, pull, u))", body)
        self.assertIn("standOthers.push_back(u);", body)
        self.assertIn("std::vector<StandPackReach> const& standRead = exempt ? standOthers : *read;", body)
        self.assertIn("PackOnTheWay(r, f, standRead,", body)
        self.assertIn("StandPullReturnPatrol(r, f, s, StandPullClearYd(pull), returnPathYd, returnNearPath) != nullptr", body)
        self.assertIn("is held only by its own pack (entries ", body)

    def test_refusal_b_stand_test_uses_helper(self):
        body = function_body(self.policy, "PatrolStandPullGate")
        self.assertIn("OwnStandStillHeld(f, s, *st, *RescueLiveReachFull(f, st->x, st->y, st->z))", body)


class UnchangedSharedCode(unittest.TestCase):
    def test_scope_stand_pull_facts_is_byte_equal_to_rolling(self):
        current = function_body(text("runtime/DungeonRunPolicy.h"), "ScopeStandPullFacts")
        base_src = git_show("runtime/DungeonRunPolicy.h")
        if base_src is None:
            self.assertNotIn("wipeReturnOwnStand", current)
            self.assertNotIn("wipedPullStep", current)
        else:
            self.assertEqual(function_body(base_src, "ScopeStandPullFacts"), current)

    def test_tb_run_cpp_is_byte_equal_to_rolling(self):
        current = text("forever/src/host/run/TbRun.cpp")
        base = git_show("forever/src/host/run/TbRun.cpp")
        if base is None:
            self.assertNotIn("WipeReturnOwnStand", current)
            self.assertNotIn("wipedPullStep", current)
        else:
            # Rolling may already contain another branch's own function (the ledge hold v2, #1265): normalize both sides,
            # so everything else of TbRun.cpp stays byte-equal to rolling.
            self.assertTrue(tb_run_equal(base, current))

    def test_tb_run_comparison_normalizes_both_sides(self):
        current = text("forever/src/host/run/TbRun.cpp")
        self.assertTrue(tb_run_equal(current, current))


class GeneratedHeadersAreCurrent(unittest.TestCase):
    def test_decision_capture_header_is_up_to_date(self):
        result = subprocess.run([sys.executable, "-I", str(ROOT / "tools/gen_decision_capture.py"), "--check"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_run_policy_api_header_is_up_to_date(self):
        result = subprocess.run([sys.executable, "-I", str(ROOT / "tools/gen_run_policy_api.py"), "--check"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


class PolicyTestsAreRegistered(unittest.TestCase):
    def test_named_cases_exist_and_run(self):
        tests = text("tools/test_dungeon_run_policy.cpp")
        for name in ("TestWipeReturnOwnStandKeyOffRefusesTheOwnStandOnEveryResume",
                     "TestWipeReturnOwnStandKeyOnWalksToTheStandOnce",
                     "TestWipeReturnOwnStandThreeResumesOnePass",
                     "TestWipeReturnOwnStandMemberInCombatRefused",
                     "TestWipeReturnOwnStandForeignEntryOnStandRefused",
                     "TestWipeReturnOwnStandSameEntryFarFromPullRefused",
                     "TestWipeReturnOwnStandNoWipeResumeRefused",
                     "TestWipeReturnOwnStandWipeOnAnotherPullRefused",
                     "TestWipeReturnOwnStandLiquidStandPausesToday",
                     "TestWipeReturnOwnStandForeignPatrolRefused",
                     "TestWipeReturnOwnStandForeignPackOnLineRefused",
                     "TestWipeReturnOwnStandSiteB",
                     "TestWipeReturnOwnStandMarkerLifetime",
                     "TestWipeReturnOwnStandReloadFlipsOnSameRun",
                     "TestWipeReturnOwnStandOrdinaryPullUnchanged"):
            self.assertIn(f"static void {name}()\n", tests, f"{name} has no definition")
            self.assertIn(f"    {name}();\n", tests, f"{name} is not called from main")


if __name__ == "__main__":
    unittest.main()
