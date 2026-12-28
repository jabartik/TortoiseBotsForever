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
        self.assertIn('tuning.standPullShotLosAhead = sConfigMgr->GetBoolDefault("TortoiseBots.Run.StandPullShotLosAhead", defaults.standPullShotLosAhead, true);', loader)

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

    def test_ahead_point_calls_walker_ahead_points(self):
        at = self.glue.index("void AheadPointOf(")
        body = self.glue[at:self.glue.index("bool WalksWaypointPath(Creature* creature)", at)]
        self.assertIn("fx::WalkerAheadPoints(in, std::span<std::int32_t const>(fx::kWalkerAheadOffsetsMs))", body)
        self.assertIn("movespline->Initialized()", body)
        self.assertIn("spline->ComputePosition(t)", body)
        self.assertIn("movespline->Duration()", body)
        self.assertIn("movespline->timePassed()", body)
        self.assertIn("movespline->FinalDestination()", body)
        self.assertIn("GetCurrentWaypointInfo()", body)
        self.assertIn("sWaypointMgr->GetPath(pathId)", body)
        self.assertIn("WaypointPathFlags::ExactSplinePath", body)
        self.assertIn("FollowPathBackwardsFromEndToStart", body)
        self.assertIn("creature->GetSpeed(creature->IsWalking() ? MOVE_WALK : MOVE_RUN)", body)
        self.assertIn("path->Velocity", body)

    def test_spell_shot_los_matches_the_spell_check(self):
        at = self.glue.index("bool SpellShotLos(")
        body = self.glue[at:self.glue.index("void AheadPointOf(", at)]
        self.assertIn("c->GetCollisionHeight()", body)
        self.assertIn("c->GetCombatReach()", body)
        self.assertIn("LINEOFSIGHT_ALL_CHECKS", body)
        self.assertIn("VMAP::ModelIgnoreFlags::M2", body)
        self.assertIn("map->isInLineOfSight(phase,", body)

    def test_fill_stand_pull_units_asks_the_ahead_sight(self):
        at = self.glue.index("fx::FillStandPullUnits(f, [&c, sightStand, bodyRow, row]")
        body = self.glue[at:self.glue.index("}, shotStand);", at)]
        self.assertIn("DungeonRun::Tuning().standPullShotLosAhead", body)
        self.assertIn("AheadPointOf(creature, ahead.points)", body)
        self.assertIn("c.lead->GetPhaseShift()", body)
        self.assertIn("SpellShotLos(map, phase, sightStand->x, sightStand->y, sightStand->z,", body)
        self.assertIn("SpellShotLos(map, phase, leadX, leadY, leadZ, creature, p.x, p.y, p.z)", body)
        self.assertIn("DungeonRun::kHoldReturnYd", body)
        self.assertIn("++c.R().losQueries;", body)
        self.assertIn("o.aheadSamples = static_cast<std::uint32_t>(ahead.points.size());", body)
        self.assertIn("o.aheadBlockMs = offsetMs;", body)
        self.assertIn("o.aheadBlockLead = true;", body)
        self.assertIn("o.aheadLastX = lastSample.x;", body)

    def test_pure_helper_ahead_sight_holds(self):
        self.assertIn("inline bool AheadSightHolds(AheadSightSamples const& samples, LosAt const& los)", self.pure)
        self.assertIn("if (samples.points.empty())", self.pure)
        self.assertIn("return samples.losStand;", self.pure)

    def test_pure_walker_ahead_points_follows_the_walked_leg(self):
        self.assertIn("inline std::vector<AheadSightSample> WalkerAheadPoints(WalkerAheadInput const& in, std::span<std::int32_t const> offsetsMs)", self.pure)
        self.assertIn("kWalkerAheadOffsetsMs[] = {500, 1000, 1250, 1500, 1750, 2000, 2250}", self.pure)
        self.assertIn("duration > 3000.0 && delay == 0 && nodeCount > 2", self.pure)
        self.assertIn("duration - 1500.0", self.pure)
        self.assertIn("if (!haveNodes || (haveCallback && (in.exactSpline || (in.durationMs > 0 && !haveEnd))))", self.pure)
        self.assertIn("stepIndex(in.arrivedNode, fallbackDir)", self.pure)

    def test_facts_carry_los_stand_ahead(self):
        self.assertIn("bool losStandAhead = false;", text("runtime/DungeonRunPolicy.h"))
        self.assertIn("std::uint32_t losStandAheadSamples = 0;", text("runtime/DungeonRunPolicy.h"))
        self.assertIn("bool losStandAhead = false;", self.pure)
        self.assertIn("std::uint32_t aheadSamples = 0;", self.pure)
        self.assertIn("u.losStandAhead = u.losStandKnown && o.losStandAhead;", self.pure)
        self.assertIn("u.losStandAheadSamples = u.losStandKnown ? o.aheadSamples : 0;", self.pure)
        self.assertIn("std::uint32_t losStandAheadBlockMs = 0;", text("runtime/DungeonRunPolicy.h"))
        self.assertIn("float losStandAheadLastX = 0.0f", text("runtime/DungeonRunPolicy.h"))
        self.assertIn("u.losStandAheadBlockMs = aheadBlocked ? o.aheadBlockMs : 0;", self.pure)
        self.assertIn("u.losStandAheadLastX = u.losStandKnown ? o.aheadLastX : 0.0f;", self.pure)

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
        # The hold is about units that walk: a standing unit the stand cannot see is judged as with the key off (#1265).
        self.assertIn("return !Tuning().standPullShotLosAhead || !u.losStandKnown || u.losStandAhead ||\n"
                      "        (!u.losStand && !u.walks && !u.patrols && !u.randomMoves);", self.policy)
        self.assertIn("u.walks = o.ownWaypoint || o.followsWaypointLeader || o.wanders;",
                      text("forever/src/host/run/TbRunFactsPure.h"))
        self.assertIn("o.wanders = creature->GetDefaultMovementType() == RANDOM_MOTION_TYPE;",
                      text("forever/src/host/run/TbRunFacts.cpp"))
        self.assertIn("u.losLead && shotYdOf(u) <= inShot && StandPullLosAheadOk(u)", self.policy)
        self.assertIn("StandPullLosAheadOk(u) && (Tuning().patrollerShotGate", self.policy)
        self.assertIn("StandPullShotYd(*st, *u, Tuning().patrollerShotGate) <= f.leadShotYd - kStandPullMarginYd &&\n            StandPullLosAheadOk(*u)", self.policy)
        self.assertIn("StandPullLosAheadOk(*pick)", self.policy)
        self.assertIn("StandPullPatrollerWaits(r, &s, u) || !StandPullLosAheadOk(u)", self.policy)

    def test_await_pull_ends_on_lost_sight(self):
        at = self.policy.index("inline void AwaitPull(")
        body = self.policy[at:self.policy.index("\n}\n", at)]
        guard = ("if (Tuning().standPullShotLosAhead && f.pullCastLosFailed && "
                 "!f.anyInCombat && !f.leadInCombat && r.pullGuid != 0)")
        branch = body[body.index(guard):body.index("if (r.phaseMs < kPullNoFightMs)")]
        self.assertIn("--tried->second;", branch)
        self.assertIn("--r.pulls;", branch)
        self.assertIn("r.pullGuid = 0;", branch)
        self.assertRegex(branch, r"EnterPhase\(r, Phase::Begin\);\s*return;")

    def test_lost_sight_is_latched_and_ends_before_stand_pull_away(self):
        self.assertIn("std::uint64_t pullLosFailedGuid = 0;", self.policy)
        self.assertIn("inline bool StandPullShotLosFailedTick(Run& r, const Facts& f, const PlanStep& s)", self.policy)
        at = self.policy.index("inline bool StandPullShotLosFailedTick(")
        body = self.policy[at:self.policy.index("// A no-walk stand-pull row whose pull went out from the stand", at)]
        self.assertIn("if (!Tuning().standPullShotLosAhead)", body)
        self.assertIn("r.pullLosFailedGuid = r.pullGuid;", body)
        self.assertIn("if (f.anyInCombat || f.leadInCombat)", body)
        self.assertIn("event.name = \"stand-pull-shot-los-failed\";", body)
        self.assertIn("StandPullShotUnitText(r, f, s, failedGuid)", body)
        self.assertIn("yd from the stand", body)
        fight = self.policy.index("inline void FightStep(")
        ticks = self.policy[fight:self.policy.index("if (StandPullAwayPullTick(r, f, dt, order, still))", fight)]
        self.assertIn("StandPullShotLosFailedTick(r, f, s)", ticks)
        self.assertIn("r.pullLosFailedGuid = 0;", self.policy[self.policy.index("TB_RUN_FN void ResetStep(Run& r)"):self.policy.index("TB_RUN_FN void ResetStep(Run& r)") + 40000])

    def test_event_name_and_order_sight_line_are_in_table_and_docs(self):
        event_table = self.policy[self.policy.index("struct EventNote"):self.policy.index("struct EventNote") + 900]
        for name in ("stand-pull-shot-los-failed", "stand-pull-ahead-blocked"):
            self.assertIn(name, event_table)
            self.assertIn(name, text("docs/server/settings/dungeons-raids.md"))
            self.assertIn(name, text("docs/server/configuration.md"))
            self.assertIn(name, text("docs/play/dungeon-run-leader.md"))
        self.assertIn('std::string(aheadYes ? "yes" : "no") + " (" + std::to_string(samples) + " samples)"', self.policy)
        self.assertIn('event.name = "stand-pull-ahead-blocked";', self.policy)
        self.assertIn('", walker " + StandHoldPoint(pulled->x, pulled->y, pulled->z)', self.policy)
        self.assertIn('", last sample " +', self.policy)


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
        for name in ("TestStandPullShotLosAheadHoldsTheGateShot",
                     "TestStandPullShotLosAheadDoesNotTakeANoSightStepOff",
                     "TestStandPullShotLosAheadKeepsWaitingForThePatroller",
                     "TestStandPullShotLosAheadEndsAPullWhoseCastFailed",
                     "TestStandPullShotLosAheadFillsTheUnitFact",
                     "TestAheadSightHoldsUsesTheWalkedPath",
                     "TestStandPullShotLosAheadWalkedPath",
                     "TestStandPullShotLosAheadCornerCut",
                     "TestStandPullShotLosAheadDelayAndExactSpline",
                     "TestStandPullShotLosAheadBackwardsAndFallback",
                     "TestStandPullShotLosAheadOrderLineNamesSamples",
                     "TestStandPullShotLosAheadBlockedEvent",
                     "TestStandPullShotLosAheadKeyOffNoEvent",
                     "TestStandPullShotLosFailedLatchEndsPullBeforeFightBackWalk",
                     "TestStandPullShotLosFailedLatchFightWinsAndSurvivesConsumedTick"):
            self.assertIn(f"static void {name}()\n", tests, f"{name} has no definition")
            self.assertIn(f"\n    RUN_CASE({name})\n", case_table(tests), f"{name} is not run by main")


if __name__ == "__main__":
    unittest.main()
