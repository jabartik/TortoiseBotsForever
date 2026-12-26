"""Check that run facts and successful guard actions feed runner events."""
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

    def test_guard_actions_report_only_success(self):
        actions = read("ai/playerbot/strategy/actions/GenericActions.cpp")
        slow = body(actions, "bool SlowRunnerAction::Execute(")
        self.assertLess(slow.index("ai->CastSpell(spell, target)"),
                        slow.index("if (slowed)"))
        self.assertIn("if (slowed)\n        TortoiseBots::run::NoteRunnerGuard(bot, guid, true);", slow)
        targets = read("ai/playerbot/strategy/values/DpsTargetValue.cpp")
        walk = body(targets, "bool ai::RunnerGuardStopsWalk(")
        self.assertIn("if (stopped)\n        TortoiseBots::run::NoteRunnerGuard(bot, target->GetGUID(), false);", walk)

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

    def test_runner_is_documented_and_does_not_count_as_run_help(self):
        self.assertIn("| `runner` |", read("docs/server/run-events.md"))
        verdict = read("tools/run_verdict.py").split("NO_HELP = ", 1)[1].split("}", 1)[0]
        self.assertIn('"runner"', verdict)


if __name__ == "__main__":
    unittest.main()
