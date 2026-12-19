#!/usr/bin/env python3
"""Wiring checks for the stand-pull walker sight-ahead key (TortoiseBots.Run.StandPullShotLosAhead, off by default).

The behaviour is tested in C++ (tools/test_dungeon_run_policy.cpp TestStandPullShotLosAhead*); this file pins the host
glue and files that connect it: the ahead sight query and cast-result read, the key loader/template/docs, the facts
coverage table, the generated headers, and the policy test registrations.

No compiler is needed: `python3 -I tools/test_standpull_shot_los_ahead_wiring.py`
"""
import re
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.StandPullShotLosAhead"


def text(rel):
    return (ROOT / rel).read_text()


class KeyIsReadAndDefaultsOff(unittest.TestCase):
    def test_loader_reads_the_key(self):
        loader = text("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn('tuning.standPullShotLosAhead = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandPullShotLosAhead", defaults.standPullShotLosAhead);', loader)

    def test_tuning_struct_defaults_off(self):
        tuning = text("runtime/DungeonRunTuning.h")
        self.assertIn("bool standPullShotLosAhead = false;", tuning)
        self.assertIn("a.standPullShotLosAhead == b.standPullShotLosAhead", tuning)

    def test_policy_defaults_off(self):
        self.assertIn('static_assert(RunTuning{}.standPullShotLosAhead == false, "TortoiseBots.Run.StandPullShotLosAhead default is off");',
                      text("runtime/DungeonRunPolicy.h"))

    def test_shipped_conf_default_is_zero(self):
        self.assertRegex(text("forever/conf/tortoisebots.conf.dist"), rf"(?m)^{re.escape(KEY)} = 0$")

    def test_docs_rows_present(self):
        self.assertRegex(text("docs/server/configuration.md"), rf"(?m)^\| `{re.escape(KEY)}` \| `0` \|")
        self.assertIn("| `StandPullShotLosAhead` | `0` |", text("docs/play/dungeon-run-leader.md"))

    def test_template_documents_reload(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        block = re.search(rf"(?:^#.*\n|\n)+^TortoiseBots\.Run\.StandPullShotLosAhead\s*=", conf, re.M)
        self.assertIsNotNone(block)
        self.assertIn(".reload config", block.group(0))
        self.assertIn("next tick", block.group(0))


class HostSightAndCastGlue(unittest.TestCase):
    def setUp(self):
        self.glue = text("forever/src/host/run/TbRunFacts.cpp")
        self.pure = text("forever/src/host/run/TbRunFactsPure.h")

    def test_ahead_point_uses_movespline_waypoint_and_walk_speed(self):
        at = self.glue.index("void AheadPointOf(")
        body = self.glue[at:self.glue.index("bool WalksWaypointPath(Creature* creature)", at)]
        self.assertIn("creature->movespline->FinalDestination()", body)
        self.assertIn("GetCurrentWaypointInfo()", body)
        self.assertIn("sWaypointMgr->GetPath(pathId)", body)
        self.assertIn("creature->GetSpeed(MOVE_WALK)", body)
        self.assertIn("std::min(dist, maxYd)", body)

    def test_fill_stand_pull_units_asks_the_ahead_sight(self):
        at = self.glue.index("fx::FillStandPullUnits(f, [&c, sightStand, bodyRow]")
        body = self.glue[at:self.glue.index("}, shotStand);", at)]
        self.assertIn("DungeonRun::Tuning().standPullShotLosAhead", body)
        self.assertIn("AheadPointOf(creature, aheadX, aheadY, aheadZ)", body)
        self.assertIn("o.losStandAhead = IsInLineOfSightCompat(", body)

    def test_facts_carry_los_stand_ahead(self):
        self.assertIn("bool losStandAhead = false;", text("runtime/DungeonRunPolicy.h"))
        self.assertIn("bool losStandAhead = false;", self.pure)
        self.assertIn("u.losStandAhead = u.losStandKnown && o.losStandAhead;", self.pure)

    def test_session_reads_a_failure_by_reason(self):
        header = text("forever/src/TbBotSession.h")
        source = text("forever/src/TbBotSession.cpp")
        self.assertIn("bool TakeSpellFailureReason(uint32_t reason, uint64_t afterSerial, CastResult& out);", header)
        self.assertIn("bool BotSession::TakeSpellFailureReason(uint32 reason, uint64 afterSerial, CastResult& out)", source)
        self.assertIn("it->result.reason == reason && it->serial > afterSerial", source)

    def test_cast_baseline_and_line_of_sight_fact(self):
        self.assertIn("std::uint64_t castFailureSerial = 0;", self.glue)
        self.assertIn("bool castFailureRead = false;", self.glue)
        self.assertIn("c.state->castFailureSerial = session->CastFailureSerial();", self.glue)
        self.assertIn("session->TakeSpellFailureReason(uint32(SPELL_FAILED_LINE_OF_SIGHT), c.state->castFailureSerial, failure)", self.glue)
        self.assertIn("f.pullCastLosFailed = true;", self.glue)
        self.assertIn('#include "TbBotSession.h"', self.glue)

    def test_facts_coverage_row_and_table_line(self):
        tsv = text("forever/docs/RUN-S6-F-FIELDS.tsv")
        self.assertRegex(tsv, r"(?m)^pullCastLosFailed\t\d+\tA\tfilled\t")
        self.assertIn('put("pullCastLosFailed", F,', text("forever/tools/facts_f6_table.py"))


class PolicyUsesIt(unittest.TestCase):
    def setUp(self):
        self.policy = text("runtime/DungeonRunPolicy.h")

    def test_helper_and_gate_checks(self):
        self.assertIn("inline bool StandPullLosAheadOk(const UnitFact& u)", self.policy)
        self.assertIn("return !Tuning().standPullShotLosAhead || !u.losStandKnown || u.losStandAhead;", self.policy)
        self.assertIn("u.losLead && shotYdOf(u) <= inShot && StandPullLosAheadOk(u)", self.policy)
        self.assertIn("StandPullLosAheadOk(u) && (Tuning().patrollerShotGate", self.policy)
        self.assertIn("StandPullShotYd(*st, *u, Tuning().patrollerShotGate) <= f.leadShotYd - kStandPullMarginYd &&\n            StandPullLosAheadOk(*u)", self.policy)
        self.assertIn("StandPullLosAheadOk(*pick)", self.policy)
        self.assertIn("StandPullPatrollerWaits(r, &s, u) || !StandPullLosAheadOk(u)", self.policy)

    def test_await_pull_ends_on_lost_sight(self):
        at = self.policy.index("inline void AwaitPull(Run& r, const Facts& f)")
        body = self.policy[at:self.policy.index("// Forwarded for StandPullShotWalkBound", at)]
        self.assertIn("Tuning().standPullShotLosAhead && f.pullCastLosFailed && !f.anyInCombat && !f.leadInCombat", body)
        self.assertIn("--tried->second;", body)
        self.assertIn("--r.pulls;", body)
        self.assertIn("EnterPhase(r, Phase::Begin);", body)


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
        for name in ("TestStandPullShotLosAheadHoldsTheGateShot",
                     "TestStandPullShotLosAheadDoesNotTakeANoSightStepOff",
                     "TestStandPullShotLosAheadKeepsWaitingForThePatroller",
                     "TestStandPullShotLosAheadEndsAPullWhoseCastFailed",
                     "TestStandPullShotLosAheadFillsTheUnitFact"):
            self.assertIn(f"static void {name}()\n", tests, f"{name} has no definition")
            self.assertIn(f"    {name}();\n", tests, f"{name} is not called from main")


if __name__ == "__main__":
    unittest.main()
