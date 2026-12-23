#!/usr/bin/env python3
"""Wiring checks for the stand-pull assist-clear shot hold (TortoiseBots.Run.StandPullAssistClear, off by default).

The behaviour is tested in C++ (tools/test_dungeon_run_policy.cpp TestStandPullAssistClear*); this file pins the host
glue, flag validation, key loader/template/docs, events and generated headers.

No compiler is needed: `python3 -I tools/test_standpull_assist_clear_wiring.py`
"""
import re
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.StandPullAssistClear"
MARGIN = "TortoiseBots.Run.StandPullAssistMarginYd"


def text(rel):
    return (ROOT / rel).read_text()


class PlanFlagIsValidated(unittest.TestCase):
    def test_flag_defined_on_bit_20(self):
        plan = text("ai/playerbot/DungeonPlanPolicy.h")
        self.assertIn("constexpr std::uint32_t kPlanFlagStandPullAssistClear = 1048576;", plan)
        self.assertIn("(step.flags & kPlanFlagStandPullAssistClear) && step.kind != PlanStepKind::Rest &&", plan)
        self.assertIn("step.kind != PlanStepKind::Pull)", plan)
        self.assertIn("!(step.flags & kPlanFlagStandPullNoWalk)", plan)
        self.assertIn("(step.flags & kPlanFlagStandPullBody) || (step.flags & kPlanFlagStealthBait)", plan)


class KeysAreReadAndDefaultOff(unittest.TestCase):
    def test_loader_reads_both_keys(self):
        loader = text("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn('tuning.standPullAssistClear = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandPullAssistClear", defaults.standPullAssistClear, true);', loader)
        self.assertIn('BoundedFloat("TortoiseBots.Run.StandPullAssistMarginYd",', loader)
        self.assertIn("0.0f, 5.0f,", loader)

    def test_tuning_struct_defaults_and_compare(self):
        tuning = text("runtime/DungeonRunTuning.h")
        self.assertIn("bool standPullAssistClear = false;", tuning)
        self.assertIn("float standPullAssistMarginYd = 0.5f;", tuning)
        self.assertIn("a.standPullAssistClear == b.standPullAssistClear", tuning)
        self.assertIn("a.standPullAssistMarginYd == b.standPullAssistMarginYd", tuning)

    def test_policy_static_asserts(self):
        policy = text("runtime/DungeonRunPolicy.h")
        self.assertIn('static_assert(RunTuning{}.standPullAssistClear == false, "TortoiseBots.Run.StandPullAssistClear default is off");', policy)
        self.assertIn('static_assert(RunTuning{}.standPullAssistMarginYd == 0.5f, "TortoiseBots.Run.StandPullAssistMarginYd default is 0.5");', policy)

    def test_conf_and_docs(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, rf"(?m)^{re.escape(KEY)} = 0$")
        self.assertRegex(conf, rf"(?m)^{re.escape(MARGIN)} = 0\.5$")
        self.assertIn(".reload config", conf[conf.index("#    TortoiseBots.Run.StandPullAssistClear"):conf.index(KEY + " = 0")])
        docs = text("docs/server/configuration.md")
        self.assertRegex(docs, rf"(?m)^\| `{re.escape(KEY)}` \| `0` \|")
        self.assertRegex(docs, rf"(?m)^\| `{re.escape(MARGIN)}` \| `0\.5` \|")
        leader = text("docs/play/dungeon-run-leader.md")
        self.assertIn("| `StandPullAssistClear` | `0` |", leader)
        self.assertIn("| `StandPullAssistMarginYd` | `0.5` |", leader)
        self.assertIn("`1048576` | `rest`, `pull`", leader)


class HostFactsScan(unittest.TestCase):
    def setUp(self):
        self.glue = text("forever/src/host/run/TbRunFacts.cpp")
        self.pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.policy = text("runtime/DungeonRunPolicy.h")

    def test_one_scan_raw_before_waypoint_filter_and_truncation(self):
        at = self.glue.index("if (row && fx::StandPatrolsWanted(f, rec.run))")
        block = self.glue[at:self.glue.index("// kPlanFlagStandPullBody: the body pull's way scan", at)]
        self.assertEqual(block.count("Cell::VisitAllObjects("), 1)
        raw_at = block.index("std::vector<fx::StandAssistObs> assistRaw;")
        filter_at = block.index("std::vector<fx::StandPatrolObs> seen;")
        self.assertLess(raw_at, filter_at)
        self.assertLess(raw_at, block.index("seen.size() >= 4 * fx::kMaxListed"))
        self.assertIn("row->flags & ai::kPlanFlagStandPullAssistClear", block)
        self.assertIn("AheadPointOf(creature, ahead.points)", block)
        self.assertIn("fx::StandAssistSamplesOf", block)
        self.assertIn("BoundSpawnsOfStep(*held, UnitsOfPlan(rec.run.plan->name), c.map, row->leg, row->seq, &rec.repullShared)", block)
        self.assertIn("hc->CanAssistTo(targetCr, c.lead, true)", block)
        self.assertIn("IsWithinLOSInMapCompat(targetCr, hc)", block)
        self.assertIn("IsInLineOfSightCompat(c.map, tx, ty, tz + 2.0f, hx, hy, hz + 2.0f)", block)
        # Review r5: per-target grid coverage and bounded grid loading for the widened scan.
        self.assertIn("StandAssistAreaLoaded", block)
        self.assertIn("StandAssistCovered", block)
        self.assertIn("StandAssistLoadTargetArea", block)
        self.assertIn("kStandAssistGridLoadCap", block)
        self.assertIn("LoadGrid(", block)
        self.assertNotIn("GridsLoadedAround(c.map", block)
        self.assertIn("fx::FillStandAssistTarget", block)
        # M1 (review r1): every dispatch target is scanned and stored by target handle, including recorded survivors
        # and the away-formation targets.
        self.assertIn("standAssistByHandle", block)
        self.assertIn("f.packNearestLeft", block)
        self.assertIn("f.stepFightUnits", block)
        self.assertIn("f.stepPackSpawns", block)
        self.assertIn("f.standPullOwnBodies", block)
        # M3 (review r1): the configured core assistance radius sizes the scan and the blocker check.
        self.assertIn("CONFIG_CREATURE_FAMILY_ASSISTANCE_RADIUS", self.glue)
        self.assertIn("f.standAssistRadiusYd", block)

    def test_pure_helper_and_unit_fact_fields(self):
        self.assertIn("struct StandAssistObs", self.pure)
        self.assertIn("kStandAssistOffsetsMs[] = {0, 500, 1000, 1250, 1500, 1750, 2000, 2250}", self.pure)
        self.assertIn("inline void FillStandAssistTarget(", self.pure)
        self.assertIn("inline float StandAssistScanReachYd(", self.pure)
        self.assertIn("inline bool StandAssistCovered(", self.pure)
        self.assertIn("inline bool StandAssistAreaLoaded(", self.pure)
        self.assertIn("inline std::size_t StandAssistLoadTargetArea(", self.pure)
        self.assertIn("2.0f * DungeonRun::kStandPullAssistTravelYd", self.pure)
        self.assertIn("if (!covered)", self.pure)
        self.assertIn("if (!o.alive || !o.unfriendly || !o.idle || o.handle == t.guid)", self.pure)
        self.assertIn("m.first == o.entry && m.second == o.spawnId", self.pure)
        self.assertIn("bool assistRead = false;", self.policy)
        self.assertIn("std::uint32_t assistCount = 0;", self.policy)
        self.assertIn("std::vector<StandAssistBlocker> assistBlockers;", self.policy)
        self.assertIn("u.spawnId = c.spawnId;", self.pure)
        self.assertIn("o.spawnId = creature->GetSpawnId();", self.glue)
        self.assertIn("float standAssistRadiusYd = 10.0f;", self.policy)
        self.assertIn("std::unordered_map<std::uint64_t, StandAssistRead> standAssistByHandle;", self.policy)
        self.assertIn("struct StandAssistRead", self.policy)
        # the core's configured radius is read into the facts before the scan is sized
        glue = self.glue
        self.assertIn("sWorld->getFloatConfig(CONFIG_CREATURE_FAMILY_ASSISTANCE_RADIUS)", glue)
        self.assertLess(glue.index("f.standAssistRadiusYd ="), glue.index("fx::StandPatrolScanYd(f, rec.run)"))
        self.assertIn("StandAssistScanReachYd(f.standAssistRadiusYd,", self.pure)


class PolicyUsesIt(unittest.TestCase):
    def setUp(self):
        self.policy = text("runtime/DungeonRunPolicy.h")

    def test_helper_and_guards(self):
        p = self.policy
        self.assertIn("inline bool StandPullAssistRow(", p)
        self.assertIn("inline bool StandPullAssistBlocks(const UnitFact& u)", p)
        self.assertIn("inline bool StandPullAssistHoldTick(", p)
        self.assertIn("r.assistBlockedMs += dt;", p)
        self.assertIn("r.stepIdleMs = dt > r.stepIdleMs ? 0 : r.stepIdleMs - dt;", p)
        self.assertIn("r.standPullMs -= dt;", p)
        self.assertIn("kStandPullAssistHoldMs = 120000", p)
        self.assertIn("kStandPullAssistEventMs = 5000", p)
        # M2 (review r1): an assist hold suppresses only SapWait; the party's stand-position recovery still runs.
        self.assertNotIn("if (r.assistHoldTick)\n            return;", p)
        self.assertIn("if (!r.assistHoldTick && r.state == State::Running && order.empty() && SapWait(r, f, dt, order))", p)
        # M1 (review r1): assist reads are looked up by target handle for every dispatch target.
        self.assertIn("ApplyStandAssistRead(f, stored)", p)
        # M3 (review r1): the configured core radius drives the blocker check and the texts; a disabled radius holds nothing.
        self.assertIn("inline float StandPullAssistLimitYd(const Facts& f)", p)
        self.assertIn("f.standAssistRadiusYd > 0.0f", p)
        self.assertIn("float const limitYd = StandPullAssistLimitYd(f);", p)
        # Both gate authorizations and the PlainPull veto call the guard; PullUnit guards alternate picks/retries.
        self.assertEqual(p.count("StandPullAssistHoldTick(r, f, s, *pick, dt, false)"), 1)
        self.assertEqual(p.count("StandPullAssistHoldTick(r, f, s, *pick, dt, true)"), 2)
        self.assertIn("StandPullAssistHoldTick(r, f, *assistStep, u, dt, false)", p)
        # Reset paths.
        self.assertIn("r.assistBlockedMs = 0;", p)

    def test_events_are_in_table_and_docs(self):
        for name in ("stand-assist-hold", "stand-assist-clear", "stand-assist-timeout"):
            self.assertIn(name, self.policy)
            self.assertIn(name, text("docs/server/settings/dungeons-raids.md"))
            self.assertIn(name, text("docs/server/configuration.md"))
            self.assertIn(name, text("docs/play/dungeon-run-leader.md"))
        self.assertIn('event.name = "stand-assist-hold";', self.policy)
        self.assertIn('event.name = "stand-assist-clear";', self.policy)
        self.assertIn('event.name = "stand-assist-timeout";', self.policy)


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
        for name in ("TestStandPullAssistClearHoldsAndFiresOnce",
                     "TestStandPullAssistClearPullUnitGuardExcludesHopsAndWalkBack",
                     "TestStandPullAssistClearPausesAtCapAcrossTargetSwaps",
                     "TestStandPullAssistClearVetoesPlainPullRelease",
                     "TestStandPullAssistClearFacts",
                     "TestStandPullAssistClearHoldWalksFollowerBack",
                     "TestStandPullAssistClearIsolatedSurvivorNoPause",
                     "TestStandPullAssistClearAwayBodyNoPause",
                     "TestStandPullAssistClearPackNearestLeftNoPause",
                     "TestStandPullAssistClearUsesCoreRadius",
                     "TestStandPullAssistClearSurvivorRetryWalksFollowerBack",
                     "TestStandPullAssistClearScanSizesSurvivor",
                     "TestStandPullAssistClearScanSizesAwayBody",
                     "TestStandPullAssistClearScanSizesPackNearestLeft",
                     "TestStandPullAssistClearBudgetsBothMoves",
                     "TestStandPullAssistClearGridCoveragePerTarget"):
            self.assertIn(f"static void {name}()\n", tests, f"{name} has no definition")
            self.assertIn(f"    {name}();\n", tests, f"{name} is not called from main")


if __name__ == "__main__":
    unittest.main()
