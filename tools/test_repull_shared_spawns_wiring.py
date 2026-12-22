#!/usr/bin/env python3
"""Wiring pins for the shared-spawn re-pull gate (TortoiseBots.Run.RepullSharedSpawns, off by default).

The pure match and gate are tested in tools/test_forever_plan_match.cpp; this file pins the host helper's four binding
sites, the gate reason, the start event on both start paths and the configuration key.

Run: python3 -m unittest tools/test_repull_shared_spawns_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEY = "TortoiseBots.Run.RepullSharedSpawns"


def text(rel):
    return (ROOT / rel).read_text()


def function_body(source, signature):
    start = source.index(signature)
    open_at = source.index("{", start)
    depth = 0
    for i in range(open_at, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[open_at:i + 1]
    raise AssertionError(f"unbalanced function: {signature}")


class KeyWiring(unittest.TestCase):
    def test_tuning_struct_loader_and_policy_default(self):
        tuning = text("runtime/DungeonRunTuning.h")
        self.assertIn("bool repullSharedSpawns = false;", tuning)
        self.assertIn("a.repullSharedSpawns == b.repullSharedSpawns", tuning)
        loader = text("forever/src/host/run/TbRunTuning.cpp")
        self.assertIn(
            'tuning.repullSharedSpawns = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RepullSharedSpawns", defaults.repullSharedSpawns);',
            loader)
        policy = text("runtime/DungeonRunPolicy.h")
        self.assertIn(
            'static_assert(RunTuning{}.repullSharedSpawns == false, "TortoiseBots.Run.RepullSharedSpawns default is off");',
            policy)

    def test_template_and_docs(self):
        conf = text("forever/conf/tortoisebots.conf.dist")
        self.assertRegex(conf, r"(?m)^TortoiseBots\.Run\.RepullSharedSpawns = 0$")
        block = conf[conf.index("#    TortoiseBots.Run.RepullSharedSpawns"):conf.index("TortoiseBots.Run.RepullSharedSpawns = 0")]
        self.assertIn(".reload config", block)
        self.assertIn("next tick", block)
        docs = text("docs/server/configuration.md")
        self.assertRegex(docs, r"(?m)^\| `TortoiseBots\.Run\.RepullSharedSpawns` \| `0` \|")
        self.assertIn('"RepullSharedSpawns": "0"', text("forever/tools/test_run_tuning_wiring.py"))


class HostBindingSites(unittest.TestCase):
    def setUp(self):
        self.glue = text("forever/src/host/run/TbRunFacts.cpp")

    def test_bound_helper_uses_matches_then_the_record(self):
        body = function_body(self.glue, "std::vector<StepPackSpawn> BoundSpawnsOfStep(")
        self.assertIn("MatchedSpawnsOfStep(check, leg, seq)", body)
        # With a record the key and the scan are never read: a key switched off mid-row changes nothing (Codex 5).
        record = body.index("held->Is(leg, seq) ? held->spawns")
        key = body.index("DungeonRun::Tuning().repullSharedSpawns")
        self.assertLess(record, key)
        self.assertIn("SharedSpawnsOfStep(check, rows, spawnsOf, leg, seq)", body)
        # Key off and no record: exactly the matched spawns of before.
        self.assertIn("return matched;", body)

    def test_pull_read_binds_fresh_targets_and_patrols_hold(self):
        ctor = function_body(self.glue, "CoreStepWorld(Ctx& c, Facts const& f)")
        self.assertIn("_sharedStrict = step->kind == ai::PlanStepKind::Pull && c.rec->sharedRow.Is(step->leg, step->seq);", ctor)
        self.assertIn('sp.role = "pack";', ctor)
        self.assertIn("o.sharedStrict = _sharedStrict;", self.glue)
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("SharedRowForeign(c, read.foughtThisStep) ? PullRead::Left", pure)

    def test_all_four_binding_sites(self):
        pack = self.glue.index("_packSpawnRows = BoundSpawnsOfStep(*held, rows, c.map, step->leg, step->seq, &c.rec->sharedRow);")
        wait = self.glue.index("_waitRows = BoundSpawnsOfStep(*held, rows, c.map, before.leg, before.seq, &c.rec->sharedRow);")
        members = self.glue.index(
            "BoundSpawnsOfStep(*held, UnitsOfPlan(rec.run.plan->name), c.map, row->leg, row->seq, &rec.sharedRow)")
        authored = self.glue.index("for (StepPackSpawn const& sp : _packSpawnRows)\n            _authored[sp.entry].insert(sp.spawnId);")
        self.assertTrue(all(i > 0 for i in (pack, wait, members, authored)))
        # The old matched-only reads are gone from those sites.
        self.assertNotIn("_packSpawnRows = MatchedSpawnsOfStep", self.glue)
        self.assertNotIn("_waitRows = MatchedSpawnsOfStep", self.glue)
        self.assertNotIn("for (StepPackSpawn const& sp : MatchedSpawnsOfStep(*held, row->leg, row->seq))", self.glue)


class GateAndStartEvent(unittest.TestCase):
    def setUp(self):
        self.run = text("forever/src/host/run/TbRun.cpp")

    def test_gate_reads_shared_and_names_dead_owner(self):
        gate = function_body(self.run, "void TickRun(RunRec& rec, uint32 nowMs)")
        self.assertIn("if (DungeonRun::Tuning().repullSharedSpawns)", gate)
        self.assertIn("SharedSpawnsOfStep(*held, rows, spawnsOf, row.leg, row.seq)", gate)
        # The live read goes through the pure classifier: an unloaded grid is Unread, never folded into alive or dead.
        self.assertIn("ClassifySharedSpawn(read)", gate)
        self.assertNotIn("SpawnAliveOnMap", gate)
        self.assertIn("read.respawnPending = map->GetCreatureRespawnTime(sp.spawnId) > GameTime::GetGameTime();", gate)
        self.assertIn("IsSpawnedObject<Creature>(sp.spawnId)", gate)
        self.assertIn("RepullSharedVerdict(true, statuses) != RepullVerdict::Skip", gate)
        # The skip names the reason; a run that goes on says so in the events.
        self.assertIn("deadWhy = RepullSharedSkipText(shared, statuses);", gate)
        self.assertIn('Note(rec, nowMs, "repull", int32(run.step), RepullSharedRunText(shared, statuses));', gate)
        self.assertIn('"not-cleared: " + deadWhy', gate)

    def test_gate_verdict_is_taken_once_per_visit_and_kept(self):
        gate = function_body(self.run, "void TickRun(RunRec& rec, uint32 nowMs)")
        # An admitted row is never run through the gate again, whatever its pass (a resume, a revive or a wipe bumps it).
        self.assertIn("(rec.pullChecked != run.step || rec.pullCheckedPass != run.stepPass) && !rec.sharedRow.Is(step->leg, step->seq)", gate)
        self.assertIn("rec.sharedRow.spawns = shared;", gate)
        # The record ends with the visit: any step but the row (or its wait_clear rows).
        self.assertIn("!SharedRowRetained(rec.sharedRow, *plan, run.step)", gate)
        self.assertIn("rec.sharedRow = SharedRowRecord{};", gate)
        header = text("forever/src/host/run/TbRun.h")
        self.assertIn("SharedRowRecord sharedRow;", header)
        # No policy field: the record is the host's.
        self.assertNotIn("sharedSpawn", text("runtime/DungeonRunPolicy.h"))

    def test_no_skip_decision_while_a_recovery_is_owed(self):
        gate = function_body(self.run, "void TickRun(RunRec& rec, uint32 nowMs)")
        owed = "SharedRowRecoveryOwed(run.regroup, run.walkBackDue, run.wipeReturnOwed, run.wipeReturnDue, run.rescueArmed)"
        self.assertGreaterEqual(gate.count(owed), 2)
        defer = gate.index("rec.pullChecked = size_t(-1);")
        skip = gate.index("deadWhy = RepullSharedSkipText(shared, statuses);")
        self.assertLess(defer, skip)
        # With the key off nothing is deferred: the owed check needs the key.
        self.assertIn("StepMatchedMembers(rec, run.step) == 0 && DungeonRun::Tuning().repullSharedSpawns &&\n            " + owed, gate)

    def test_admitted_row_ending_with_a_living_spawn_is_not_cleared(self):
        gate = function_body(self.run, "void TickRun(RunRec& rec, uint32 nowMs)")
        self.assertIn("rec.sharedRow.step == stepBeforeTick && run.step != stepBeforeTick && rec.sharedRow.aliveSeen", gate)
        self.assertIn("run.notCleared.insert(stepBeforeTick);", gate)
        before = gate.index("size_t const stepBeforeTick = run.step;")
        self.assertLess(before, gate.index("DungeonRun::Tick(run, facts, dt)"))

    def test_unread_no_walk_row_is_skipped_with_the_reason(self):
        gate = function_body(self.run, "void TickRun(RunRec& rec, uint32 nowMs)")
        self.assertIn("anyUnread && noWalkRow", gate)
        self.assertIn("SharedRowUnreadExpired(rec.sharedRow, nowMs)", gate)
        self.assertIn('" spawns were not read for "', gate)
        self.assertIn("kPlanFlagStandPullNoWalk", gate)

    def test_boss_rows_are_out(self):
        gate = function_body(self.run, "void TickRun(RunRec& rec, uint32 nowMs)")
        # The gate and the record are for pull rows only; a boss row's (leg, seq) is no record's.
        self.assertIn("step->kind == ai::PlanStepKind::Pull &&", gate)
        self.assertIn("step->kind == ai::PlanStepKind::Pull && c.rec->sharedRow.Is(", self.glue_text())

    def glue_text(self):
        return text("forever/src/host/run/TbRunFacts.cpp")

    def test_zero_match_event_helper(self):
        body = function_body(self.run, "void NoteZeroMatchPulls(RunRec& rec, uint32 nowMs, Map* map)")
        self.assertIn("ZeroMatchEventTexts(*plan, rows, *held, spawnsOf)", body)
        self.assertIn('Note(rec, nowMs, "zero-match", -1, why)', body)

    def test_both_start_paths_write_the_event_after_start(self):
        for signature, map_arg in (("StartOutcome StartRun(Player* leader, ai::DungeonPlan const* plan,",
                                    "leader->GetMap()"),
                                   ("StartOutcome StartPlayerLedRun(Player* commander, Player* tank,",
                                    "tank->GetMap()")):
            body = function_body(self.run, signature)
            start_note = body.index("Note(*rec, nowMs, \"start\"")
            event = body.index(f"NoteZeroMatchPulls(*rec, nowMs, {map_arg});")
            self.assertGreater(event, start_note)


if __name__ == "__main__":
    unittest.main()
