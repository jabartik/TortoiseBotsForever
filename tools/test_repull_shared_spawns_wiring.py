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
            'tuning.repullSharedSpawns = sConfigMgr->GetBoolDefault("TortoiseBots.Run.RepullSharedSpawns", defaults.repullSharedSpawns, true);',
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

    def test_bound_helper_reads_the_runs_binding_only(self):
        body = function_body(self.glue, "std::vector<StepPackSpawn> BoundSpawnsOfStep(")
        self.assertIn("RepullBinding const* binding = nullptr", self.glue)
        self.assertIn("return BoundSpawnsFrom(check, binding, leg, seq);", body)
        # The binding is the run's, taken at its start: the key is never read by the facts or the binding.
        self.assertNotIn("repullSharedSpawns", self.glue)

    def test_every_reader_of_matched_spawns_goes_through_the_binding(self):
        pack = self.glue.index("_packSpawnRows = BoundSpawnsOfStep(*held, rows, c.map, step->leg, step->seq, &c.rec->repullShared);")
        wait = self.glue.index("_waitRows = BoundSpawnsOfStep(*held, rows, c.map, before.leg, before.seq, &c.rec->repullShared);")
        members = self.glue.index(
            "BoundSpawnsOfStep(*held, UnitsOfPlan(rec.run.plan->name), c.map, row->leg, row->seq, &rec.repullShared)")
        authored = self.glue.index("for (StepPackSpawn const& sp : _packSpawnRows)\n            _authored[sp.entry].insert(sp.spawnId);")
        self.assertTrue(all(i > 0 for i in (pack, wait, members, authored)))
        self.assertNotIn("_packSpawnRows = MatchedSpawnsOfStep", self.glue)
        self.assertNotIn("_waitRows = MatchedSpawnsOfStep", self.glue)
        # The gate's count is the same binding: a zero-match row with spawns it owns is an ordinary row.
        count = function_body(self.glue, "int StepMatchedMembers(RunRec const& rec, size_t stepIndex)")
        self.assertIn("BoundSpawnsFrom(check, &rec.repullShared, step.leg, step.seq).size()", count)


class OrdinaryPath(unittest.TestCase):
    def setUp(self):
        self.run = text("forever/src/host/run/TbRun.cpp")

    def test_no_special_path_is_left(self):
        for rel in ("forever/src/host/run/TbRun.cpp", "forever/src/host/run/TbRunFacts.cpp",
                    "forever/src/host/run/TbRunFactsPure.h", "forever/src/host/run/TbPlanMatch.h", "forever/src/host/run/TbRun.h",
                    "runtime/DungeonRunPolicy.h"):
            source = text(rel)
            for gone in ("SharedRowRecord", "RepullSharedVerdict", "RepullVerdict", "ClassifySharedSpawn",
                         "SharedRowUnreadExpired", "SharedRowRecoveryOwed", "aliveSeen", "unreadSinceMs"):
                self.assertNotIn(gone, source, f"{gone} in {rel}")

    def test_gate_keeps_its_skip_and_adds_one_event(self):
        gate = function_body(self.run, "void TickRun(RunRec& rec, uint32 nowMs)")
        self.assertIn("(rec.pullChecked != run.step || rec.pullCheckedPass != run.stepPass)", gate)
        self.assertIn('"not-cleared: no member of the step matched a spawn of this map"', gate)
        self.assertIn("else if (matched == 0)", gate)
        self.assertIn('Note(rec, nowMs, "repull", int32(run.step), RepullRowText(owns->second));', gate)
        self.assertNotIn("repullSharedSpawns", gate)

    def test_binding_is_taken_once_at_the_start_with_the_key(self):
        body = function_body(self.run, "void NoteZeroMatchPulls(RunRec& rec, uint32 nowMs, Map* map)")
        self.assertIn("if (rec.repullOn)\n        TakeRepullBinding(rec, map);", body)
        take = function_body(self.run, "void TakeRepullBinding(RunRec& rec, Map* map)")
        self.assertIn("rec.repullShared = RepullBindingOfPlan(*plan, UnitsOfPlan(plan->name), *held, spawnsOf);", take)
        self.assertEqual(self.run.count("repullSharedSpawns"), 1)
        self.assertEqual(self.run.count("rec.repullShared = "), 1)
        self.assertIn("rec.repullOn = DungeonRun::Tuning().repullSharedSpawns;", body)
        self.assertIn("RepullBinding repullShared;", text("forever/src/host/run/TbRun.h"))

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


class RoundFourPoints(unittest.TestCase):
    def setUp(self):
        self.run = text("forever/src/host/run/TbRun.cpp")
        self.glue = text("forever/src/host/run/TbRunFacts.cpp")
        self.tick = function_body(self.run, "void TickRun(RunRec& rec, uint32 nowMs)")

    def test_fresh_targets_are_bound_spawns_or_their_formation(self):
        self.assertIn("_sharedStrict = step->kind == ai::PlanStepKind::Pull && c.rec->repullShared.count({ step->leg, step->seq }) != 0;", self.glue)
        self.assertIn("o.sharedStrict = _sharedStrict;", self.glue)
        # Strict belongs to the row: an entry no bound spawn lists is strict too.
        self.assertIn("if (authored != _authored.end() || _sharedStrict)", self.glue)
        near = self.glue[self.glue.index("o.sharedStrict = _sharedStrict;"):][:1200]
        self.assertIn("fx::LeaderIsBoundSpawn(std::uint32_t(group->GetLeaderSpawnId()), _packSpawnRows)", near)
        self.assertNotIn("GetLeader()", near)
        pure = text("forever/src/host/run/TbRunFactsPure.h")
        self.assertIn("SharedRowForeign(c, read.foughtThisStep) ? PullRead::Left", pure)

    def test_row_ending_with_a_bound_spawn_alive_is_not_cleared(self):
        self.assertIn("size_t const stepBeforeTick = run.step;", self.tick)
        self.assertLess(self.tick.index("size_t const stepBeforeTick = run.step;"), self.tick.index("DungeonRun::Tick(run, facts, dt)"))
        self.assertIn("facts::SharedPackLeftText(facts.stepPackSpawns)", self.tick)
        self.assertIn("run.notCleared.insert(stepBeforeTick);", self.tick)
        # No pause and no timer: the event and the mark only.
        end = self.tick.index("run.notCleared.insert(stepBeforeTick);")
        self.assertNotIn("Pause(", self.tick[end - 400:end + 400])

    def test_dead_pack_completes_before_any_approach(self):
        self.assertIn("facts::SharedPackEarlyDone(playerLed, facts.anyInCombat, run.pulls, facts.dead,", self.tick)
        # The ordinary clear's living-unit checks run first (a dead leader with a living escort is no cleared row).
        self.assertIn("DungeonRun::SharedRowHasOpenUnits(run, facts)", self.tick)
        early = self.tick.index("facts::SharedPackEarlyDone(")
        self.assertLess(early, self.tick.index("DungeonRun::Tick(run, facts, dt)"))
        block = self.tick[early:early + 900]
        # A wipe's recovery still to run holds the early finish: NextStep would clear it.
        for owed in ("run.regroup", "run.walkBackDue", "run.walkBack", "run.wipeReturnOwed", "run.wipeReturnDue", "run.strandDue"):
            self.assertIn(owed, block)
        for condition in ("cur->kind == ai::PlanStepKind::Pull", "!cur->door", "!cur->item"):
            self.assertIn(condition, block)

    def test_no_walk_shared_row_ends_not_cleared_at_the_wait_end(self):
        self.assertIn("facts.stepSharedPack = rec.repullShared.count({ cur->leg, cur->seq }) != 0;", self.tick)
        self.assertLess(self.tick.index("facts.stepSharedPack = false;"), self.tick.index("DungeonRun::Tick(run, facts, dt)"))
        policy = text("runtime/DungeonRunPolicy.h")
        helper = function_body(policy, "inline void StandPullWaitPause(Run& r, const Facts& f, const PlanStep& s, const std::string& line, const UnitFact* unit)")
        self.assertIn("!f.stepSharedPack || !StandPullNoWalk(s) || f.anyInCombat", helper)
        self.assertIn("r.notCleared.insert(r.step);", helper)
        self.assertNotIn("Pause(r, line);\n    }\n    std::string dist", helper[helper.index("r.notCleared"):])
        # The wait-end pauses of a NoWalk row go through the helper; the shared row's host note is not doubled.
        self.assertGreaterEqual(policy.count("StandPullWaitPause(r, f,"), 12)
        self.assertIn("!run.notCleared.count(stepBeforeTick)", self.tick)

    def test_plan_reload_takes_the_binding_again(self):
        self.assertIn("rec.repullOn && rec.repullGen != UnitStoreGeneration()", self.tick)
        self.assertIn("rec.repullGen = UnitStoreGeneration();", self.run)
        units = text("forever/src/host/run/TbPlanUnits.cpp")
        install = function_body(units, "void Install(Installed&& staged)")
        self.assertIn("++StoreGeneration();", install)


if __name__ == "__main__":
    unittest.main()
