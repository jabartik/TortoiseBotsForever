#!/usr/bin/env python3
"""Offline fixtures and a dry run against a Python child. No server or root needed."""

import contextlib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parent))
import slow_turn_sampler as sampler  # noqa: E402


FUTEX = {"wchan": "futex_wait_queue", "syscall": "202 0x123 0x89 0x0"}


class ProcFixture(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory(dir=ROOT)
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.task = self.root / "100/task"
        self.task.mkdir(parents=True)
        elf = b"\x7fELF\x02\x01" + bytes(12) + b"\x3e\x00"
        (self.task.parent / "exe").write_bytes(elf)
        (self.root / "pressure").mkdir()
        self.reader = sampler.ProcReader(self.root, 100)
        self.addCleanup(self.reader.close)

    def thread(self, tid, state="S", user=0, system=0, faults=0, runtime=0, wait=0,
               wchan="0", syscall="running", birth=21, name="worker ) name", slices=3, delay_ticks=None):
        path = self.task / str(tid)
        path.mkdir(exist_ok=True)
        fields = ["0"] * 20
        fields[0] = state
        for field, value in ((9, faults), (11, user), (12, system), (19, birth)):
            fields[field] = str(value)
        if delay_ticks is not None:
            fields.extend(["0"] * 19 + [str(delay_ticks)])
        data = {"stat": f"{tid} ({name}) " + " ".join(fields),
                "schedstat": f"{runtime} {wait} {slices}", "wchan": wchan, "syscall": syscall}
        for filename, value in data.items():
            if value is not None:
                (path / filename).write_text(value + "\n")
        return path

    def sample(self, at, detailed=False):
        with patch.object(sampler.time, "monotonic", return_value=at):
            return self.reader.sample(detailed=detailed)

    def test_captures_all_threads_and_pressure_without_optional_files(self):
        self.thread(100, "R", user=81, system=7, faults=3, runtime=908, wait=11)
        self.thread(101, wchan=None, syscall=None)
        for key in ("io", "memory", "cpu"):
            (self.root / "pressure" / key).write_text(f"some avg10=0.12 avg60=0.00 avg300=0.00 total=42\n")
        sample = self.reader.sample()
        self.assertEqual(set(sample.threads), {100, 101})
        self.assertEqual(sample.threads[100][:9], ("worker ) name", "R", 21, 81, 7, 3, 908, 11, 3))
        self.assertEqual(sample.threads[100].syscall, "running")
        self.assertIsNone(sample.threads[101].wchan)
        self.assertIsNone(sample.threads[101].syscall)
        self.assertEqual(set(sample.pressure), {"io", "memory", "cpu"})
        self.assertTrue(all("total=42" in data for data in sample.pressure.values()))
        self.assertEqual(self.reader.missing, {"syscall", "wchan"})

    def turn(self, update, kind, steps=range(-1, 12)):
        self.thread(100, name="world", wchan="hrtimer_nanosleep")
        for tid in range(200, 230):
            self.thread(tid, runtime=1, name=f"idle {tid}", **FUTEX)
        history = []
        for step in steps:
            update(step)
            history.append(self.sample(step / 20, detailed=True))
        output, stdout = io.StringIO(), io.StringIO()
        report = sampler.Report(output, 100)
        with contextlib.redirect_stdout(stdout):
            report.turn(sampler.Event(0, 0.5, {"BOTSLOW"}), history, history[-1])
        self.assertEqual(report.counts, {kind: 1})
        self.assertNotIn("idle ", stdout.getvalue())
        self.assertNotIn("idle ", output.getvalue())
        return json.loads(output.getvalue().splitlines()[0]), stdout.getvalue()

    def test_partial_cpu_can_explain_a_turn(self):
        def update(step):
            self.thread(101, "R", runtime=1 + 30_000_000 * max(0, step), name="map")

        record, printed = self.turn(update, "computing")
        self.assertEqual([row["tid"] for row in record["leaders"]], [101])
        self.assertIn("computing: thread 101 'map', 300.0 ms (60.0% of span)", printed)

    def test_disk_wait_beats_small_cpu_progress(self):
        def update(step):
            self.thread(101, "R", runtime=1 + 200_000 * max(0, step), name="network")
            self.thread(102, "D", name="storage")

        record, printed = self.turn(update, "disk")
        self.assertEqual([row["tid"] for row in record["leaders"]], [102])
        self.assertAlmostEqual(record["evidence"]["computing"][0]["ms"], 2)
        self.assertIn("disk: thread 102 'storage', 500.0 ms (100.0% of span)", printed)

    def test_disk_delay_counter_needs_no_sampled_d_state(self):
        def update(step):
            ticks = 4 * max(0, step)
            self.thread(102, runtime=1, delay_ticks=ticks, slices=step + 2, name="storage")

        with patch.object(sampler, "TICK", 0.01):
            record, printed = self.turn(update, "disk")
        self.assertAlmostEqual(record["leaders"][0]["ms"], 400)
        self.assertIn("(block I/O delay)", printed)

    def test_nearby_computing_threads_share_the_verdict(self):
        def update(step):
            for tid, ms in ((101, 28), (102, 26)):
                self.thread(tid, "R", runtime=1 + ms * 1_000_000 * max(0, step), name=f"map {tid}")

        record, printed = self.turn(update, "computing")
        self.assertEqual([row["tid"] for row in record["leaders"]], [101, 102])
        self.assertIn("280.0 ms (56.0% of span)", printed.splitlines()[0])
        self.assertIn("260.0 ms (52.0% of span)", printed.splitlines()[0])

    def test_nearby_kinds_share_the_verdict_at_the_twenty_percent_boundary(self):
        def update(step):
            self.thread(101, "R", runtime=1 + 20_000_000 * max(0, step), wait=25_000_000 * max(0, step),
                        name="queued map")

        record, printed = self.turn(update, "waiting for CPU")
        self.assertEqual([row["kind"] for row in record["leaders"]], ["waiting for CPU", "computing"])
        self.assertIn("250.0 ms (50.0% of span)", printed.splitlines()[0])
        self.assertIn("200.0 ms (40.0% of span)", printed.splitlines()[0])

    def finished_workers(self, step):
        for tid in (102, 103):
            runtime = 20_000_000 + 20_000_000 * min(max(0, step), 2)
            state = {"state": "R"} if step < 2 else FUTEX
            self.thread(tid, runtime=runtime, name=f"pool {tid}", **state)

    def test_finished_pool_workers_leave_the_computing_worker_as_the_verdict(self):
        def update(step):
            self.finished_workers(step)
            self.thread(101, "R", runtime=1 + 30_000_000 * max(0, step), name="map")

        record, printed = self.turn(update, "computing")
        self.assertEqual([row["tid"] for row in record["leaders"]], [101])
        self.assertNotIn("futex wait", record["evidence"])
        self.assertIn("300.0 ms (60.0% of span)", printed.splitlines()[0])

    def test_only_finished_pool_workers_leave_an_unknown_verdict_with_evidence(self):
        record, printed = self.turn(self.finished_workers, "unknown")
        self.assertEqual(record["leaders"], [])
        self.assertEqual(set(record["evidence"]), {"computing"})
        self.assertIn("unknown: no thread explained half the span", printed.splitlines()[0])
        self.assertIn("40.0 ms (8.0% of span)", printed)

    def lock_worker(self, step, resume):
        if 2 <= step < resume:
            self.thread(101, runtime=1, name="map", **FUTEX)
        else:
            self.thread(101, "R", runtime=1 if step < 2 else 20_000_001, name="map")

    def test_futex_wait_is_evidence_but_never_the_verdict(self):
        record, printed = self.turn(lambda step: self.lock_worker(step, resume=11), "unknown")
        self.assertEqual(record["leaders"], [])
        self.assertEqual([row["tid"] for row in record["evidence"]["futex wait"]], [101])
        self.assertIn("futex wait: thread 101 'map', 400.0 ms (80.0% of span)", printed)
        self.assertNotIn("computing", record["evidence"])

    def test_futex_wait_is_a_fallback_when_computing_explains_half_the_turn(self):
        def update(step):
            self.lock_worker(step, resume=11)
            self.thread(102, "R", runtime=1 + 25_000_000 * max(0, step), name="other map")

        record, printed = self.turn(update, "computing")
        self.assertEqual([row["tid"] for row in record["leaders"]], [102])
        self.assertIn("250.0 ms (50.0% of span)", printed.splitlines()[0])

    def test_futex_wait_with_delayed_cpu_progress_is_unknown(self):
        record, printed = self.turn(lambda step: self.lock_worker(step, resume=12), "unknown", range(-1, 13))
        self.assertEqual(record["evidence"], {})
        self.assertIn("unknown: no qualifying thread evidence", printed)

    def test_steady_samples_read_schedstat_and_skip_never_run_threads(self):
        self.thread(100)
        self.thread(101, runtime=1)
        self.thread(102)
        self.sample(0)
        with patch.object(self.reader, "read", wraps=self.reader.read) as read:
            self.sample(0.05)
            self.assertEqual(sorted(call.args[:2] for call in read.call_args_list if isinstance(call.args[0], int)),
                             [(100, "schedstat"), (100, "stat"), (101, "schedstat")])
            read.reset_mock()
            self.thread(101, "D", faults=1, runtime=1, wchan="io_schedule")
            self.sample(0.1, detailed=True)
            self.assertEqual(self.reader.threads[101].major_faults, 0)
            self.sample(1)
            self.assertIn((102, "schedstat"), [call.args[:2] for call in read.call_args_list])
            self.assertEqual(self.reader.threads[101].major_faults, 1)

    def test_a_newly_awake_threads_cpu_is_counted_from_fresh_pairs(self):
        self.thread(100)
        self.thread(101)
        self.sample(0)
        cached = self.sample(0.95)
        self.thread(101, "R", runtime=300_000_000)
        awake = self.sample(1)
        self.thread(101, "R", runtime=330_000_000)
        active = self.sample(1.05)
        rows, _ = sampler.attribute(sampler.Event(0.95, 1.05), [cached, awake, active], 100)
        self.assertAlmostEqual(rows["computing"][0]["ms"], 30)

    def test_permission_failure_is_cached_and_retried(self):
        self.thread(100)
        actual_pread = os.pread
        denied = []

        def pread(fd, length, offset):
            if fd == self.reader.fds[100].get("syscall"):
                denied.append(fd)
                raise PermissionError("syscall hidden")
            return actual_pread(fd, length, offset)

        with patch.object(sampler.os, "pread", side_effect=pread):
            self.assertIsNone(self.reader.sample(detailed=True).threads[100].syscall)
            self.assertIsNone(self.reader.sample().threads[100].syscall)
            self.reader.retry_denied()
            self.assertIsNone(self.reader.sample().threads[100].syscall)
        self.assertEqual(len(denied), 2)
        self.assertIn("syscall", self.reader.missing)

    def test_thread_exit_and_tid_reuse_do_not_join_cpu_counters(self):
        self.thread(100)
        exiting = self.thread(101, "R", runtime=4)
        self.thread(102, "R", runtime=5)
        first = self.reader.sample()._replace(at=0)
        exiting.rename(self.root / "ended")
        self.thread(102, "R", runtime=50_000_005, birth=22)
        second = self.reader.sample()._replace(at=0.05)
        self.assertNotIn(101, second.threads)
        self.assertNotIn(101, self.reader.fds)
        rows, _ = sampler.attribute(sampler.Event(0, 0.05), [first, second], 100)
        self.assertEqual(rows["computing"], [])

    def test_only_contiguous_world_samples_detect_a_pause(self):
        self.reader.world_tid = 101
        self.thread(100)
        self.thread(101)
        detector = sampler.NoProgress(0.1, 101)
        initial = self.reader.sample()
        for at in (0, 0.05, 0.1, 0.15):
            self.assertIsNone(detector.update(initial._replace(at=at)))
        self.thread(101, runtime=1)
        resumed = self.reader.sample()
        self.assertEqual(detector.update(resumed._replace(at=0.2)), (0, 0.15))
        self.assertIsNone(detector.update(resumed._replace(at=10)))
        self.assertIsNone(detector.span())
        self.assertIsNone(detector.update(resumed._replace(at=10.05, threads={100: resumed.threads[100]})))
        self.assertIsNone(detector.span())


class LogAndReport(unittest.TestCase):
    def test_source_shapes_and_periodic_lines(self):
        mark = b" bot=- guid=- map=- phase=engine step=action detail=- queue=- checks=-"
        rows = [
            (b"INFO TortoiseBots: BOTSLOW ms=505" + mark, ("BOTSLOW", 0.505)),
            (b"TortoiseBots: BOTSLOW ms=1447" + mark + b" from=1,1,1 to=4,4,4 dist=5.2 result=incomplete",
             ("BOTSLOW", 1.447)),
            (b"TortoiseBots: BOTSLOW bot=- step=worldport map=0 instance=0 created=1 ms=400", ("BOTSLOW", 0.4)),
            (b"TortoiseBots: BOTSTRETCH ms=450" + mark, ("BOTSTRETCH", 0.45)),
            (b"TortoiseBots: BOTPASS ms=2621 top=engine/action 500ms x16", ("BOTPASS", 2.621)),
            (b"TortoiseBots: BOTHANG ms=5310" + mark, ("BOTHANG", 5.31)),
            (b"TortoiseBots: BOTPERF passUs=500 maxUs=2621000 ticks=1504", ("BOTPERF", None)),
            (b"[world_tick]", ("world_tick", None)),
            (b"BOTPASS ms=4000", (None, None)),
            (b"TortoiseBots: BOTPASS ms=200ms", (None, None)),
        ]
        for line, expected in rows:
            with self.subTest(line=line):
                self.assertEqual(sampler.log_signal(line), expected)

    def test_log_tail_handles_partial_lines_rename_and_copy_truncate(self):
        with tempfile.TemporaryDirectory(dir=ROOT) as directory:
            path = Path(directory) / "active.log"
            path.write_bytes(b"old\nold partial")
            tail = sampler.LogTail(path)
            self.addCleanup(tail.close)
            self.assertEqual(tail.lines(), [])
            with path.open("ab") as handle:
                handle.write(b" end\nTortoiseBots: BOT")
            self.assertEqual(tail.lines(), [])
            rotated = path.rename(path.with_suffix(".old"))
            with rotated.open("ab") as handle:
                handle.write(b"PASS ms=250 top=\n")
            self.assertEqual(tail.lines(), [b"TortoiseBots: BOTPASS ms=250 top="])
            path.write_bytes(b"TortoiseBots: BOTPASS ms=750 top=\n")
            self.assertEqual(tail.lines(), [b"TortoiseBots: BOTPASS ms=750 top="])
            long = b"TortoiseBots: BOTPASS ms=820 top=" + b" " * 100
            path.write_bytes(long + b"\n")
            self.assertEqual(tail.lines(), [long])
            path.write_bytes(b"short\n")
            self.assertEqual(tail.lines(), [b"short"])

    def test_new_path_is_read_from_its_start(self):
        with tempfile.TemporaryDirectory(dir=ROOT) as directory:
            path = Path(directory) / "future.log"
            tail = sampler.LogTail(path)
            self.addCleanup(tail.close)
            self.assertIsNotNone(tail.error)
            path.write_bytes(b"first\n")
            self.assertEqual(tail.lines(), [b"first"])
            self.assertIsNone(tail.error)

    def test_correlates_overlapping_spans_and_writes_only_the_requested_window(self):
        pending = []
        sampler.add_event(pending, 3.6, 4, "BOTSLOW")
        sampler.add_event(pending, 3, 4.05, "BOTPASS")
        sampler.add_event(pending, 4.1, 4.5, "BOTSTRETCH")
        self.assertEqual(len(pending), 2)
        event = pending[0]
        self.assertEqual((event.start, event.end, event.tags), (3, 4.05, {"BOTSLOW", "BOTPASS"}))
        history = [sampler.Sample(at, at + 100, {}, {}) for at in (0.9, 1, 2, 3, 4, 5, 5.1)]
        output, stdout = io.StringIO(), io.StringIO()
        report = sampler.Report(output, 100)
        with contextlib.redirect_stdout(stdout):
            report.turn(event, history, history[-1])
            report.minute({"world_tick": 1, "BOTPERF": 2})
            report.finish()
        turn, *samples, minute = map(json.loads, output.getvalue().splitlines())
        self.assertEqual(turn["signals"], ["BOTPASS", "BOTSLOW"])
        self.assertEqual(turn["spans_ms"], [["BOTPASS", 1050], ["BOTSLOW", 400]])
        self.assertEqual([sample["monotonic"] for sample in samples], [1, 2, 3, 4, 5])
        self.assertEqual(minute["type"], "minute")
        self.assertIn("1 world_tick and 2 BOTPERF", minute["summary"])
        self.assertIn("unknown 1050.0 ms", stdout.getvalue())
        self.assertEqual(report.counts, {"unknown": 1})
        self.assertAlmostEqual(report.totals["unknown"], 1.05)

    def test_repeated_worker_evidence_is_summarized_only_on_the_console(self):
        event = sampler.Event(0, 0.5, {"BOTSLOW"})
        sample = sampler.Sample(0.1, 100, {}, {})
        output, stdout = io.StringIO(), io.StringIO()
        workers = [{"tid": tid, "name": "worker", "ms": 300 - tid, "share_pct": 55, "detail": "futex"}
                   for tid in (10, 20, 30)]
        rows = {kind: [] for kind in sampler.MEASURED_KINDS}
        rows[sampler.WAIT] = workers
        with patch.object(sampler, "attribute", return_value=(rows, 0)), contextlib.redirect_stdout(stdout):
            sampler.Report(output, 100).turn(event, [sample], sample)
        self.assertIn("futex wait: thread 10", stdout.getvalue())
        self.assertNotIn("futex wait: thread 20", stdout.getvalue())
        self.assertIn("2 more evidence rows omitted from the console", stdout.getvalue())
        turn = json.loads(output.getvalue().splitlines()[0])
        self.assertEqual(turn["evidence"][sampler.WAIT], workers)

    def test_output_limit_skips_whole_windows_and_keeps_counting(self):
        event = sampler.Event(0, 0.5, {"BOTSLOW"})
        small = sampler.Sample(0.1, 100, {}, {})
        large = small._replace(pressure={"io": "x" * 2000})
        with tempfile.TemporaryDirectory(dir=ROOT) as directory:
            path = Path(directory) / "capture.jsonl"
            with path.open("x", encoding="utf-8") as output, contextlib.redirect_stdout(io.StringIO()) as stdout:
                report = sampler.Report(output, 100, max_bytes=1000)
                report.turn(event, [small], small)
                report.turn(event, [large], large)
                report.turn(event, [small], small)
                report.finish()
            self.assertLessEqual(path.stat().st_size, 1000)
            records = [json.loads(line) for line in path.read_text().splitlines()]
        self.assertEqual([row["type"] for row in records], ["turn", "sample"])
        self.assertEqual(report.counts, {"unknown": 3})
        self.assertIn("Windows skipped 2", stdout.getvalue())

    def test_cli_preserves_an_existing_capture(self):
        with tempfile.TemporaryDirectory(dir=ROOT) as directory:
            path = Path(directory) / "capture.jsonl"
            path.write_text("old capture\n")
            run = subprocess.run([sys.executable, "-B", sampler.__file__, str(os.getpid()),
                                  "--max-output-mb", "1", "--output", str(path)],
                                 text=True, capture_output=True, timeout=5)
            self.assertEqual(run.returncode, 1)
            self.assertEqual(path.read_text(), "old capture\n")


@unittest.skipUnless(sys.platform == "linux" and Path("/proc/self/task").is_dir(), "Linux procfs required")
class DryRun(unittest.TestCase):
    def test_termination_prints_the_final_table(self):
        driver = """
import os
import signal
import sys
from unittest.mock import patch
import slow_turn_sampler as sampler

sys.argv[1:1] = [str(os.getpid())]
with patch.object(sampler.time, "sleep", side_effect=lambda _: signal.raise_signal(signal.SIGTERM)):
    sys.exit(sampler.main())
"""
        with tempfile.TemporaryDirectory(dir=ROOT) as directory:
            capture = Path(directory) / "capture.jsonl"
            run = subprocess.run([sys.executable, "-B", "-c", driver, "--output", str(capture)],
                                 cwd=Path(sampler.__file__).parent, text=True, capture_output=True, timeout=5)
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertIn("Kind                 Turns       Turn ms", run.stdout)

    def test_samples_cpu_sleep_and_file_reads_of_a_child(self):
        worker = r"""
import sys
import threading
import time

path = sys.argv[1]
log = sys.argv[2]
done = threading.Event()

def compute():
    while not done.is_set():
        sum(range(10000))

def read_file():
    log_at = time.monotonic() + 0.6
    while not done.is_set():
        with open(path, "rb") as handle:
            assert handle.read() == b"sample input\n"
        if time.monotonic() >= log_at:
            with open(log, "a") as handle:
                handle.write("TortoiseBots: BOTPASS ms=250 top=\n")
            log_at = float("inf")
        time.sleep(0.01)

workers = [threading.Thread(target=work) for work in (compute, read_file)]
for worker in workers:
    worker.start()
print("ready", flush=True)
time.sleep(3)
done.set()
for worker in workers:
    worker.join()
"""
        with tempfile.TemporaryDirectory(dir=ROOT) as directory:
            data = Path(directory) / "data"
            data.write_bytes(b"sample input\n")
            log = Path(directory) / "active.log"
            log.touch()
            capture = Path(directory) / "capture.jsonl"
            command = [sys.executable, "-c", worker, str(data), str(log)]
            with subprocess.Popen(command, stdout=subprocess.PIPE, text=True) as child:
                self.assertEqual(child.stdout.readline().strip(), "ready")
                run = subprocess.run([sys.executable, "-B", sampler.__file__, str(child.pid), str(log),
                                      "--duration", "2.3", "--threshold-ms", "150", "--output", str(capture)],
                                     text=True, capture_output=True, timeout=8, check=True)
            records = [json.loads(line) for line in capture.read_text().splitlines()]
        self.assertEqual(child.returncode, 0)
        turns = [record for record in records if record["type"] == "turn"]
        samples = [record["threads"] for record in records if len(record.get("threads", {})) == 3]
        self.assertTrue(any("no CPU progress" in turn["signals"] for turn in turns))
        self.assertTrue(any("BOTPASS" in turn["signals"] for turn in turns))
        self.assertGreater(len(samples), 1)
        self.assertTrue(any(samples[-1][tid][3] > samples[0][tid][3] for tid in samples[0] if tid != str(child.pid)))
        self.assertRegex(run.stdout, r"sampler CPU \d+\.\d+% of one core")


if __name__ == "__main__":
    unittest.main()
