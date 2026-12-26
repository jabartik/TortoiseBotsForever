"""Offline dungeon verdicts from short runs with made-up events and frames."""

import contextlib
import gzip
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_verdict


START = "event seq=1 t=0 kind=start step=0 leg=0 why=example"
STEP = "event seq=2 t=1 kind=step step=1 leg=0 why=arrived"
DEATH = "event seq=3 t=2 kind=death step=1 leg=0 why="
DONE = "event seq=4 t=3 kind=done why=plan%20done"
STATUS = ("run lead=unused plan=example state=done step=3 steps=3 boss=123:dead "
          "deaths=1 member_deaths=1 wipes=0 pauses=0 elapsed=3 ev=4")
ROWS = {(0, 0): {"kind": "move"}, (0, 1): {"kind": "move"}, (0, 2): {"kind": "boss", "entry": 123}}


def frames(change=None, times=range(0, 3001, 500)):
    records = [{"k": "header", "scope": "party", "interval_ms": 500, "t": 0}]
    for t in times:
        bot = {"g": "0x1", "al": True, "x": 0, "y": 0, "z": 0}
        if change:
            bot.update(change(t))
        records.append({"k": "frame", "t": t, "bots": [bot]})
    records.append({"k": "end", "t": 3000, "counters": {}})
    return records


class RunVerdict(unittest.TestCase):
    def run_case(self, events=(START, STEP, DEATH, DONE), status=STATUS, trace=True, rows=ROWS, json_output=False):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            event_path = root / "events.txt"
            event_path.write_text("\n".join(events) + "\n", encoding="utf-8")
            args = [str(event_path)]
            if status is not None:
                status_path = root / "status.txt"
                status_path.write_text(status + "\n", encoding="utf-8")
                args += ["--status", str(status_path)]
            if trace:
                parts = [frames()] if trace is True else trace
                for i, records in enumerate(parts):
                    trace_path = root / ("move.jsonl" if i == 0 else f"move{i}.jsonl.gz")
                    opener = gzip.open if i else open
                    with opener(trace_path, "wt", encoding="utf-8") as handle:
                        for record in records:
                            print(json.dumps(record), file=handle)
                    args += ["--trace", str(trace_path)]
            if json_output:
                args += ["--json"]
            output = io.StringIO()
            with patch.object(run_verdict, "load_plan_migrations", return_value=("example", 1, rows, [])):
                with contextlib.redirect_stdout(output):
                    code = run_verdict.main(args)
            return code, output.getvalue()

    def assert_verdict(self, result, code, verdict):
        actual, output = result
        self.assertEqual(actual, code, output)
        self.assertTrue(output.splitlines()[-1].startswith(f"RUN-VERDICT {verdict} "), output)
        return output

    def test_clean_run_counts_deaths_once(self):
        output = self.assert_verdict(self.run_case(), 0, "PASS")
        self.assertEqual(output.splitlines()[-1], "RUN-VERDICT PASS plan=example steps=3 deaths=1 secs=3")
        self.assertEqual(len(output.splitlines()), 6)

    def test_placed_start_and_until_stop_fail_rule_one(self):
        output = self.assert_verdict(self.run_case(events=(START.replace("step=0", "step=1"), STEP, DEATH, DONE)),
                                     1, "FAIL")
        self.assertIn("1 FAIL", output)
        early = DONE.replace("why=plan%20done", "step=2 why=stopped%20before%20step%203%20%28until%20step%203%29")
        output = self.assert_verdict(self.run_case(events=(START, STEP, DEATH, early)), 1, "FAIL")
        self.assertIn("t=3 step=2", output)
        self.assertIn("stopped before step 3 (until step 3)", output)

    def test_wipe_or_pause_fails_rule_two(self):
        for kind in ("wipe", "pause"):
            with self.subTest(kind=kind):
                event = DEATH.replace("kind=death", f"kind={kind}")
                output = self.assert_verdict(self.run_case(events=(START, STEP, event, DONE)), 1, "FAIL")
                self.assertIn("2 FAIL", output)
                self.assertIn(f"t=2 step=1 reason={kind}", output)

    def test_help_or_skip_fails_rule_three(self):
        for kind in ("bring", "member-floor-rescue", "door-walked-through", "self-recover", "help", "wipe-return"):
            with self.subTest(kind=kind):
                event = DEATH.replace("kind=death", f"kind={kind}")
                output = self.assert_verdict(self.run_case(events=(START, STEP, event, DONE)), 1, "FAIL")
                self.assertIn("3 FAIL", output)
                self.assertIn(f"t=2 step=1 reason={kind}", output)
        output = self.assert_verdict(self.run_case(status=STATUS + " skips=1"), 1, "FAIL")
        self.assertIn("t=3 step=3 reason=skips=1", output)

    def test_living_or_unread_boss_fails_rule_four(self):
        for boss in ("123:alive", ""):
            with self.subTest(boss=boss):
                output = self.assert_verdict(self.run_case(status=STATUS.replace("123:dead", boss)), 1, "FAIL")
                self.assertIn("4 FAIL", output)
                self.assertIn("t=3 step=2 reason=boss 123", output)

    def test_only_a_boss_waived_by_its_plan_row_is_optional(self):
        rows = {**ROWS, (0, 0): {"kind": "boss", "entry": 456, "flags": 4096}}
        output = self.assert_verdict(self.run_case(rows=rows), 0, "PASS")
        self.assertIn("optional boss 456", output)

    def test_plan_can_explicitly_leave_an_unavailable_summon(self):
        rows = {**ROWS, (0, 0): {"kind": "boss", "entry": 456,
                                "comment": "boss cannot be summoned here, so the run waits and goes on"}}
        output = self.assert_verdict(self.run_case(rows=rows), 0, "PASS")
        self.assertIn("optional boss 456", output)

    def test_jump_fails_rule_five_unless_the_step_explains_it(self):
        for kind in ("move", "move_direct", "move_hop_exact", "ride", "lift"):
            with self.subTest(kind=kind):
                rows = {**ROWS, (0, 1): {"kind": kind}}
                trace = [frames(lambda t: {"z": 7 if t >= 2000 else 0})]
                explained = kind in ("move_hop_exact", "ride", "lift")
                output = self.assert_verdict(self.run_case(trace=trace, rows=rows),
                                              0 if explained else 1, "PASS" if explained else "FAIL")
                if explained:
                    self.assertIn("explained", output)
                else:
                    self.assertIn("5 FAIL", output)
                self.assertIn("t=2 step=1", output)

    def test_jump_can_finish_the_marked_hop_step(self):
        rows = {**ROWS, (0, 0): {"kind": "move_hop_exact"}}
        trace = [frames(lambda t: {"x": 13 if t >= 1000 else 0})]
        output = self.assert_verdict(self.run_case(trace=trace, rows=rows), 0, "PASS")
        self.assertIn("t=1 step=0", output)

    def test_ride_event_explains_the_sample_of_the_bot_that_rode(self):
        trace = frames(lambda t: {"z": 7 if t >= 2000 else 0})
        trace.insert(1, {"k": "party", "g": "0x1", "name": "sample"})
        ride = "event seq=3 t=2 kind=ride-place step=1 leg=0 why=sample%20from%200%200%200%20to%200%200%207"
        output = self.assert_verdict(self.run_case(events=(START, STEP, ride, DONE), trace=[trace]), 0, "PASS")
        self.assertIn("explained by ride", output)
        ride = ride.replace("sample", "other")
        output = self.assert_verdict(self.run_case(events=(START, STEP, ride, DONE), trace=[trace]), 1, "FAIL")
        self.assertIn("5 FAIL", output)

    def test_window_compares_living_samples_up_to_one_and_a_half_seconds_apart(self):
        trace = [frames(lambda t: {"x": 5 * max(0, t - 1000) / 500})]
        output = self.assert_verdict(self.run_case(trace=trace), 1, "FAIL")
        self.assertIn("t=2.5 step=1", output)
        trace = [frames(lambda t: {"x": 40 if t >= 2000 else 0, "al": t != 1500})]
        self.assert_verdict(self.run_case(trace=trace), 0, "PASS")

    def test_missing_status_and_short_trace_leave_only_the_affected_rules_unseen(self):
        output = self.assert_verdict(self.run_case(status=None, trace=[frames(times=(0, 500))]), 3, "INCOMPLETE")
        self.assertIn("1 PASS", output)
        self.assertIn("2 PASS", output)
        for rule in (3, 4, 5):
            self.assertIn(f"{rule} NOT SEEN", output)

    def test_ring_that_lost_its_start_and_missing_status_or_trace(self):
        output = self.assert_verdict(self.run_case(events=(STEP, DEATH, DONE), status=None, trace=False),
                                      3, "INCOMPLETE")
        for rule in range(1, 6):
            self.assertIn(f"{rule} NOT SEEN", output)

    def test_internal_sequence_gap_and_missing_tail(self):
        output = self.assert_verdict(self.run_case(events=(START, DEATH, DONE)), 3, "INCOMPLETE")
        self.assertIn("2 NOT SEEN", output)
        self.assertIn("3 NOT SEEN", output)
        output = self.assert_verdict(self.run_case(status=STATUS.replace("ev=4", "ev=5")), 3, "INCOMPLETE")
        self.assertIn("3 NOT SEEN", output)

    def test_overlapping_reads_with_clock_and_old_print_form(self):
        events = ("run-begin", "12:00:03 " + DONE, DEATH, "run-end last=4",
                  "12:00:00 " + START, "#2 t=1 step step=1 leg=0 why=arrived at point", STEP, DEATH, DONE)
        output = self.assert_verdict(self.run_case(events=events), 0, "PASS")
        self.assertIn("deaths=1", output.splitlines()[-1])
        old_help = "12:00:02 #3 t=2 help step=1 leg=0 why=manual help at point"
        output = self.assert_verdict(self.run_case(events=(START, STEP, old_help, DONE)), 1, "FAIL")
        self.assertIn("manual help at point", output)

    def test_json_and_gzip(self):
        records = frames()
        result, output = self.run_case(trace=[records[:4], records[3:]], json_output=True)
        self.assertEqual(result, 0)
        report = json.loads(output)
        self.assertEqual(report["verdict"], "PASS")
        self.assertEqual(report["deaths"], 1)
        self.assertEqual([rule["number"] for rule in report["rules"]], list(range(1, 6)))


if __name__ == "__main__":
    unittest.main()
