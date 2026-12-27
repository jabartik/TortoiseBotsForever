#!/usr/bin/env python3
"""Wiring checks for the stand-pull shot abort key (TortoiseBots.Run.StandPullShotAbortYd, off by default).

The behaviour is tested in C++ (tools/test_dungeon_run_policy.cpp TestStandPullShotAbort*); this file pins the glue and
files that connect it: the key read by ReadConfig and copied by ApplyConfig, the shipped conf default, the docs row, the
facts coverage row, the generated headers, and the policy test registrations.

No compiler is needed: `python3 -I tools/test_standpull_shot_abort_wiring.py`
"""
import re
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.StandPullShotAbortYd"


def text(rel):
    return (ROOT / rel).read_text()


class KeyIsReadAndDefaultsOff(unittest.TestCase):
    def test_read_config_reads_the_key_with_default_zero(self):
        glue = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("c.standPullShotAbortYd = tbhost::livekeys::Get().standPullShotAbortYd;", glue)

    def test_apply_config_copies_the_key_into_facts(self):
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("float standPullShotAbortYd = 0.0f;", pure)
        self.assertIn("f.standPullShotAbortYd = c.standPullShotAbortYd;", pure)

    def test_policy_facts_flag_defaults_off(self):
        self.assertIn("float standPullShotAbortYd = 0.0f;", text("runtime/DungeonRunPolicy.h"))

    def test_shipped_conf_default_is_zero(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 0$")

    def test_docs_row_present(self):
        self.assertRegex(text("docs/server/configuration.md"), rf"(?m)^\| `{re.escape(KEY)}` \| `0` \|")

    def test_facts_coverage_row_and_table_line(self):
        tsv = text("forever/docs/RUN-S6-F-FIELDS.tsv")
        self.assertRegex(tsv, r"(?m)^standPullShotAbortYd\t\d+\tA\tconfig\t")
        self.assertIn('put("standPullShotAbortYd", C,', text("forever/tools/facts_f6_table.py"))


class PolicyWiring(unittest.TestCase):
    def setUp(self):
        self.policy = text("runtime/DungeonRunPolicy.h")

    def test_constants(self):
        self.assertIn("constexpr std::uint32_t kStandPullShotAbortsMax = 8;", self.policy)

    def test_counter_resets_with_the_recall_counter(self):
        self.assertIn("std::uint32_t standShotAborts = 0;", self.policy)
        self.assertIn("    r.standShotRecalls = 0;\n    r.standShotAborts = 0;\n", self.policy)

    def test_abort_event_and_pause_reason(self):
        self.assertIn('event.name = "stand-pull-shot-abort";', self.policy)
        self.assertIn('"8 shots lost sight"', self.policy)
        self.assertIn("r.phase != Phase::AwaitPull || r.standHoldStep != r.step || r.pullGuid == 0 ||", self.policy)

    def test_abort_returns_the_lost_pull_count(self):
        self.assertIn("--tried->second;", self.policy)
        self.assertIn("if (r.pulls > 0)\n            --r.pulls;", self.policy)


class GeneratedHeadersAreCurrent(unittest.TestCase):
    def test_decision_capture_header_is_up_to_date(self):
        result = subprocess.run([sys.executable, "-I", str(ROOT / "tools/gen_decision_capture.py"), "--check"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_run_policy_api_header_is_up_to_date(self):
        result = subprocess.run([sys.executable, "-I", str(ROOT / "tools/gen_run_policy_api.py"), "--check"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


def case_table(tests):
    """The rows of kCases, which main() walks and runs."""
    main = tests[tests.index("int main("):]
    assert "for (auto const& test : kCases)" in main and "test.run();" in main, "main does not run kCases"
    start = tests.index("static constexpr TestCase kCases[] =\n{")
    return tests[start:tests.index("\n};", start)] + "\n"


class PolicyTestsAreRegistered(unittest.TestCase):
    def test_named_cases_exist_and_run(self):
        tests = text("tools/test_dungeon_run_policy.cpp")
        for name in ("TestStandPullShotAbortKeyOffRecalls",
                     "TestStandPullShotAbortOverBound",
                     "TestStandPullShotAbortWithinBound",
                     "TestStandPullShotAbortInFight",
                     "TestStandPullShotAbortEighthPauses",
                     "TestStandPullShotAbortNoWalkUnchanged",
                     "TestStandPullShotAbortBodyUnchanged",
                     "TestStandPullShotAbortResetStep"):
            self.assertIn(f"static void {name}()\n", tests, f"{name} has no definition")
            self.assertIn(f"\n    RUN_CASE({name})\n", case_table(tests), f"{name} is not run by main")


if __name__ == "__main__":
    unittest.main()
