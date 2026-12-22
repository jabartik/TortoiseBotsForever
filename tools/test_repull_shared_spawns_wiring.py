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

    def test_bound_helper_uses_matches_then_shared_when_key_on(self):
        body = function_body(self.glue, "std::vector<StepPackSpawn> BoundSpawnsOfStep(")
        self.assertIn("MatchedSpawnsOfStep(check, leg, seq)", body)
        self.assertIn("DungeonRun::Tuning().repullSharedSpawns", body)
        self.assertIn("SharedSpawnsOfStep(check, rows, spawnsOf, leg, seq)", body)

    def test_all_four_binding_sites(self):
        pack = self.glue.index("_packSpawnRows = BoundSpawnsOfStep(*held, rows, c.map, step->leg, step->seq);")
        wait = self.glue.index("_waitRows = BoundSpawnsOfStep(*held, rows, c.map, before.leg, before.seq);")
        members = self.glue.index(
            "BoundSpawnsOfStep(*held, UnitsOfPlan(rec.run.plan->name), c.map, row->leg, row->seq)")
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

    def test_gate_is_once_per_step_pass_and_adds_no_state(self):
        gate = function_body(self.run, "void TickRun(RunRec& rec, uint32 nowMs)")
        self.assertIn("(rec.pullChecked != run.step || rec.pullCheckedPass != run.stepPass)", gate)
        # No new run or record field: the pass counter ResetStep bumps (wipe, resume, revisit) is the whole state.
        header = text("forever/src/host/run/TbRun.h")
        self.assertNotIn("repull", header.lower())
        self.assertNotIn("sharedSpawn", text("runtime/DungeonRunPolicy.h"))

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
