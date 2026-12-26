"""Check that run facts and guard outcomes feed runner events."""
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text()


def body(source, signature):
    return source.split(signature, 1)[1].split("\n}", 1)[0]


class RunnerWatchWiringTest(unittest.TestCase):
    def test_policy_header_exists(self):
        self.assertTrue((ROOT / "runtime/RunnerWatchPolicy.h").is_file())

    def test_guard_actions_distinguish_success_and_refusal(self):
        actions = read("ai/playerbot/strategy/actions/GenericActions.cpp")
        slow = body(actions, "bool SlowRunnerAction::Execute(")
        self.assertLess(slow.index("ai->CastSpell(spell, target)"),
                        slow.index("NoteRunnerGuard(bot, guid, castNote"))
        self.assertIn("if (slowed)\n            TortoiseBots::run::NoteRunnerGuard(bot, guid, castNote", slow)
        targets = read("ai/playerbot/strategy/values/DpsTargetValue.cpp")
        walk = body(targets, "bool ai::RunnerGuardStopsWalk(")
        self.assertIn("if (stopped)\n        TortoiseBots::run::NoteRunnerGuard(bot, target->GetGUID(),", walk)
        self.assertIn("RunnerNote::HeldBack", walk)

    def test_run_owns_the_queue_and_reports_both_guard_settings(self):
        run = read("forever/src/host/run/TbRun.cpp")
        note = body(run, "void NoteRunnerGuard(")
        self.assertLess(note.index("RunOfBot(member)"), note.index("lock(LedgeHoldNoteMutex())"))
        self.assertIn("if (!rec ||", note)
        self.assertIn("PendingRunnerGuardNotes()[rec->runId]", note)
        tick = body(run, "void TickRun(RunRec& rec, uint32 nowMs)")
        self.assertIn("runnerWatch.Read(facts);", tick)
        watch = body(run, "void TickRunnerWatch(")
        for fact in ("engagedUnits", "unit.fleeing", "ownFightUnits", "stepFightUnits"):
            self.assertIn(fact, watch)
        self.assertIn('NoteWithUnit(rec, nowMs, "runner"', watch)
        self.assertNotIn("if (!DungeonRun::Tuning().runnerGuard)", watch)
        finish = body(run, "uint32 Finish(RunRec& rec, uint32 nowMs, bool stopped,")
        self.assertIn("rec.runnerWatch = {};", finish)
        self.assertIn("TakeRunnerGuardNotes(rec.runId);", finish)

    def test_pre_flight_slow_reads_the_casts_and_the_active_auras(self):
        watch = body(read("forever/src/host/run/TbRun.cpp"), "void TickRunnerWatch(")
        self.assertIn("resolve(enemy.id)", watch)
        self.assertNotIn("if (enemy.fleeing && !rec.runnerWatch", watch)
        self.assertIn("GetAuraEffectsByType", watch)
        policy = read("runtime/RunnerWatchPolicy.h")
        self.assertIn("activeSlows", policy)
        self.assertIn("watch.earlySlows", policy)

    def test_refusals_are_noted_at_the_cast_pick_and_engine_gates(self):
        slow = body(read("ai/playerbot/strategy/actions/GenericActions.cpp"), "bool SlowRunnerAction::Execute(")
        self.assertIn("RunnerNote::SlowRefused", slow)
        self.assertIn("event.getObject()", slow)
        trigger = body(read("ai/playerbot/strategy/triggers/GenericTriggers.cpp"), "Event RunnerToSlowTrigger::Check(")
        self.assertIn("Event(getName(), slowTarget)", trigger)
        finish = body(read("ai/playerbot/strategy/values/DpsTargetValue.cpp"), "Unit* FinishRunnerTarget(")
        self.assertIn("RunnerNote::FinishRefused", finish)
        engine = read("ai/playerbot/strategy/Engine.cpp")
        self.assertIn("NoteSlowRunnerVeto(ai, action, multiplier->getName(), event)", engine)
        self.assertIn('NoteSlowRunnerVeto(ai, action, "failure backoff", event)', engine)

    def test_frostbolt_refusal_takes_priority_over_nova(self):
        slow = body(read("ai/playerbot/strategy/actions/GenericActions.cpp"), "bool SlowRunnerAction::Execute(")
        self.assertLess(slow.index("bot->GetDistance(target) > ai::kRunnerNovaRadiusYd"),
                        slow.index('AI_VALUE2(uint32, "spell id", spell)'))
        self.assertIn('refusal.empty() || std::strcmp(spell, "frostbolt") == 0', slow)
        self.assertIn('std::to_string(static_cast<unsigned>(failed))', slow)

    def test_early_slow_refusals_wait_for_a_fight_read(self):
        watch = body(read("forever/src/host/run/TbRun.cpp"), "void TickRunnerWatch(")
        self.assertRegex(watch, r"else if \(!facts && \(note.kind == RunnerWatch::RunnerNote::EarlySlow \|\|\s*"
                                r"note.kind == RunnerWatch::RunnerNote::SlowRefused\)\)")

    def test_pull_wait_allows_slow_only_with_run_guard(self):
        strategy = read("ai/playerbot/strategy/generic/CombatStrategy.cpp")
        wait = body(strategy, "float WaitForAttackMultiplier::GetValue(")
        self.assertIn('if (actionName == "slow runner" && TortoiseBots::run::RunnerGuardOfMember(ai->GetBot()))', wait)
        run = read("forever/src/host/run/TbRun.cpp")
        self.assertIn("!DungeonRun::Tuning().runnerGuard", body(run, "bool RunnerGuardOfMember("))

    def test_runner_is_documented_and_does_not_count_as_run_help(self):
        self.assertIn("| `runner` |", read("docs/server/run-events.md"))
        verdict = read("tools/run_verdict.py").split("NO_HELP = ", 1)[1].split("}", 1)[0]
        self.assertIn('"runner"', verdict)


if __name__ == "__main__":
    unittest.main()
