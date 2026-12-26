#!/usr/bin/env python3
"""Run-heap-corrupt (1215): builds and runs forever/tools/test_run_heap_1215.cpp (the pure helpers: the lifted hold's guarded write,
the order drain, run::Update's registered-pointer loop and the death containers' bounded walk) with the address and undefined-behaviour
sanitizers where the compiler has them, and pins the glue that uses them. The host glue needs a live server, so it is pinned in the source.

Run: python3 -m unittest forever/tools/test_run_heap_1215_wiring.py
"""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SRC = ROOT / "forever" / "src"


def text(rel):
    return (SRC / rel).read_text()


def function_body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, f"function not found: {signature_regex}"
    start = source.index("{", m.end() - 1 if source[m.end() - 1] == "{" else m.end())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class TheHelpersBehave(unittest.TestCase):
    def test_the_heap_test_builds_and_passes(self):
        if shutil.which("g++") is None:
            self.skipTest("no g++")
        build = Path(tempfile.mkdtemp(prefix="run-heap-1215-"))
        binary = build / "test_run_heap_1215"
        source = ROOT / "forever" / "tools" / "test_run_heap_1215.cpp"
        base = ["g++", "-std=c++17", "-O1", "-g", "-Wall", "-Wextra", "-I", str(ROOT), str(source), "-o", str(binary)]
        built = subprocess.run(base + ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"],
                               capture_output=True, text=True, timeout=240)
        if built.returncode != 0:       # no sanitizer runtime on this compiler: the plain build still proves the rows
            built = subprocess.run(base, capture_output=True, text=True, timeout=240)
        self.assertEqual(built.returncode, 0, "did not compile:\n%s%s" % (built.stdout, built.stderr))
        ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=120)
        self.assertEqual(ran.returncode, 0, "failed:\n%s%s" % (ran.stdout, ran.stderr))
        self.assertIn("RESULT: PASS", ran.stdout)


class TheGlueUsesThem(unittest.TestCase):
    def test_the_lifted_lead_engagement_keeps_no_reference_across_the_action(self):
        orders = text("host/TbOrders.cpp")
        retry = function_body(orders, r"void RetryLiftedLeadEngagement\(Player\* bot, PlayerbotAI\* ai\)\s*\{")
        self.assertNotIn("LiftedRunHold&", retry)
        self.assertNotIn("hold.", retry)
        self.assertLess(retry.index("mine->second.leadEngageNextMs"), retry.index("EngagePartyAttackerForLead(bot, ai, picks)"))
        self.assertLess(retry.index("EngagePartyAttackerForLead(bot, ai, picks)"),
                        retry.index("run::NoteLeadEngageResult(RunHolds(), guid, engageRunId, engageStep, true)"))
        lift = function_body(orders, r"void LiftRunHoldInFight\(Player\* bot, PlayerbotAI\* ai\)\s*\{")
        self.assertIn("run::NoteLeadEngageResult(RunHolds(), bot->GetGUID(), liftRunId, liftStep, engaged || hadVictim)", lift)
        self.assertLess(lift.index("EngagePartyAttackerForLead(bot, ai, picks)"), lift.index("run::NoteLeadEngageResult("))

    def test_the_drain_and_update_find_their_record_again(self):
        orders = text("host/TbOrders.cpp")
        self.assertIn("run::DrainQueues(Recs(), guid, [&](BotRec& queued)", orders)
        self.assertIn("auto const afterRun = Recs().find(guid);", orders)
        run_cpp = text("host/run/TbRun.cpp")
        update = function_body(run_cpp, r"void Update\(uint32 diffMs\)\s*\{")
        for use in ("ForEachStillRegistered(drops, findRec,", "ForEachStillRegistered(releases, findRec,",
                    "ForEachStillRegistered(live, findRec,"):
            self.assertIn(use, update)
        self.assertNotIn("std::vector<RunRec*> live", update)

    def test_the_tripwire_sites_and_the_key(self):
        run_cpp = text("host/run/TbRun.cpp")
        orders = text("host/TbOrders.cpp")
        for site in ("Create", "StartRun", "StartPlayerLedRun", "TickRun.entry", "TickRun.beforePolicy", "TickRun.exit"):
            self.assertIn('"%s")' % site, run_cpp)
        for site in ("LiftRunHoldInFight.before", "LiftRunHoldInFight.after", "RetryLiftedLeadEngagement.before",
                     "RetryLiftedLeadEngagement.after", "ResumeLiftedRunHold.queued"):
            self.assertIn('"%s")' % site, orders)
        check = function_body(run_cpp, r"bool CheckRunRecord\(RunRec\* rec, char const\* site, bool stopRun\)\s*\{")
        self.assertIn("BOTCORRUPT run=%u leader=%s site=%s prev=%s container=%s size=%u", check)
        self.assertLess(check.index("BOTCORRUPT"), check.index("std::abort()"))
        # Codex follow-up (1215): the diagnostic reaches stderr and is flushed before the abort (the async log may not write it first).
        self.assertLess(check.index("std::fprintf(stderr"), check.index("std::fflush(stderr)"))
        self.assertLess(check.index("std::fflush(stderr)"), check.index("std::abort()"))
        self.assertIn("tuning::CorruptAbortOn()", check)
        self.assertIn('"run record corrupt"', check)
        self.assertIn('sConfigMgr->GetBoolDefault("TortoiseBots.Run.CorruptAbort", true, true)', text("host/run/TbRunTuning.cpp"))
        self.assertIn("TortoiseBots.Run.CorruptAbort = 1", (ROOT / "forever/conf/tortoisebots.conf.dist").read_text())
        self.assertIn("`TortoiseBots.Run.CorruptAbort`", (ROOT / "docs/server/configuration.md").read_text())

    def test_died_at_ms_has_its_own_cap_and_a_corrupt_stop_skips_the_walk(self):
        sanity = text("host/run/TbRunSanity.h")
        self.assertIn("kRunDeathMapCap = 64", sanity)
        self.assertIn("kRunDiedAtMsCap = 65536", sanity)
        run_cpp = text("host/run/TbRun.cpp")
        check = function_body(run_cpp, r"bool CheckRunRecord\(RunRec\* rec, char const\* site, bool stopRun\)\s*\{")
        self.assertIn("RunDeathMapsSane(rec->run, kRunDeathMapCap, kRunDiedAtMsCap, bad)", check)
        stop = function_body(run_cpp, r"StopOutcome StopRun\(RunRec& rec, uint32 nowMs, std::string const& reason\)\s*\{")
        self.assertIn('CheckRunRecord(&rec, "StopRun", false)', stop)
        finish = function_body(run_cpp, r"uint32 Finish\(RunRec& rec, uint32 nowMs, bool stopped, std::string const& why, bool deferRelease = false\)\s*\{")
        self.assertIn("if (!rec.corrupt)\n        Observe(rec, nowMs, nullptr);", finish)
        tick = function_body(run_cpp, r"void TickRun\(RunRec& rec, uint32 nowMs\)\s*\{")
        self.assertLess(tick.index('CheckRunRecord(&rec, "TickRun.beforePolicy")'),
                        tick.index("DecisionCaptureService::Instance().BeforeTick("))
        self.assertLess(tick.index("DungeonRun::Tick(run, facts, dt)"),
                        tick.index('CheckRunRecord(&rec, "TickRun.afterPolicy")'))
        self.assertLess(tick.index('CheckRunRecord(&rec, "TickRun.afterPolicy")'),
                        tick.index("DecisionCaptureService::Instance().AfterTick("))

    def test_a_failed_integrity_check_engages_no_one(self):
        # Codex follow-up (1215): the check stops the run with CorruptAbort off, so the lead's attack after it is not issued.
        orders = text("host/TbOrders.cpp")
        lift = function_body(orders, r"void LiftRunHoldInFight\(Player\* bot, PlayerbotAI\* ai\)\s*\{")
        self.assertIn('bool const intact = run::CheckRunRecord(runRec, "LiftRunHoldInFight.before") && (!runRec || !runRec->corrupt);', lift)
        self.assertLess(lift.index("if (intact)"), lift.index("EngagePartyAttackerForLead(bot, ai, picks)"))
        retry = function_body(orders, r"void RetryLiftedLeadEngagement\(Player\* bot, PlayerbotAI\* ai\)\s*\{")
        self.assertIn('if (!run::CheckRunRecord(runRec, "RetryLiftedLeadEngagement.before") || runRec->corrupt)\n        return;', retry)
        self.assertLess(retry.index("RetryLiftedLeadEngagement.before"), retry.index("EngagePartyAttackerForLead(bot, ai, picks)"))

    def test_an_explicit_stop_reports_its_own_release(self):
        # Codex follow-up (1215): the integrity check inside a stop only marks the record; the stop runs once and returns its own outcome.
        run_cpp = text("host/run/TbRun.cpp")
        check = function_body(run_cpp, r"bool CheckRunRecord\(RunRec\* rec, char const\* site, bool stopRun\)\s*\{")
        self.assertIn("if (stopRun && !Ended(*rec))", check)
        stop = function_body(run_cpp, r"StopOutcome StopRun\(RunRec& rec, uint32 nowMs, std::string const& reason\)\s*\{")
        self.assertIn('CheckRunRecord(&rec, "StopRun", false)', stop)
        self.assertNotIn("return out;", stop[:stop.index("stoppolicy::StopForcesRelease")])
        self.assertLess(stop.index('CheckRunRecord(&rec, "StopRun", false)'), stop.index("stoppolicy::StopForcesRelease"))

    def test_a_corrupt_record_is_never_replanned_or_copied(self):
        # Codex follow-up (1215): replan's full copy walks the record's cyclic containers, so a corrupt record stops the replan first.
        commands = text("host/run/TbRunCommands.cpp")
        # The replan now asks the whole restart before the stop, so the first guard stands before anything reads the record's containers, and the
        # recheck after the stop stands before the copy.
        stop = commands.index('StopRun(*rec, nowMs, "replan")')
        swap = commands.index("ReloadPlansNow(may.unitKeeper, refusalOn)")
        copy = commands.index("RunRec const replyRec = *rec;")
        guard = commands.index('"corrupt-run"')
        self.assertLess(guard, swap)
        self.assertLess(swap, stop)
        self.assertIn("if (rec->corrupt)", commands[:guard])
        self.assertGreater(commands.rfind("if (rec->corrupt)", 0, copy), stop)   # the recheck right before the copy

    def test_the_policy_is_untouched(self):
        # The corruption's victim stays as it was: the round adds no check or rule to the policy header.
        policy = (ROOT / "runtime" / "DungeonRunPolicy.h").read_text()
        self.assertNotIn("BOTCORRUPT", policy)
        self.assertNotIn("CorruptAbort", policy)


if __name__ == "__main__":
    unittest.main()
