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
               wchan="0", syscall="running", birth=21, name="worker ) name", slices=3):
        path = self.task / str(tid)
        path.mkdir(exist_ok=True)
        fields = ["0"] * 20
        fields[0] = state
        for field, value in ((9, faults), (11, user), (12, system), (19, birth)):
            fields[field] = str(value)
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

    def turn(self, kind):
        futex = {"wchan": "futex_wait_queue", "syscall": "202 0x123 0x89 0x0"}
        self.thread(100, name="world", **futex)
        for tid in range(200, 230):
            self.thread(tid, name=f"idle {tid}", **futex)
        self.thread(101, "R", runtime=10_000_000, name="map")
        if kind in ("computing", "disk"):
            self.thread(102, "D", runtime=1, wchan="io_schedule", name="storage")
        if kind in ("computing", "disk", "waiting for CPU"):
            self.thread(103, "R", runtime=1, wait=0, name="queued")
        if kind == "computing":
            self.thread(104, "R", runtime=1, name="helper")
        history = [self.sample(0)]
        self.thread(101, "R", runtime=20_000_000, name="map")
        history.append(self.sample(0.05))
        if kind == "unknown":
            self.thread(101, runtime=20_000_000, name="map", slices=4, **futex)
        history.append(self.sample(0.1))
        for step in range(1, 11):
            if kind == "computing":
                self.thread(101, "R", runtime=(20 + 30 * step) * 1_000_000, name="map")
                self.thread(104, "R", runtime=1 + 10_000_000 * step, name="helper")
            elif kind in ("lock", "waiting for CPU"):
                self.thread(101, runtime=20_000_000, name="map", **futex)
            if kind in ("computing", "disk", "waiting for CPU"):
                self.thread(103, "R", runtime=1, wait=40_000_000 * step, name="queued")
            history.append(self.sample((100 + 50 * step) / 1000, detailed=True))
        history.append(self.sample(0.65))
        output, stdout = io.StringIO(), io.StringIO()
        report = sampler.Report(output, 100)
        with contextlib.redirect_stdout(stdout):
            report.turn(sampler.Event(0.1 if kind != "unknown" else 0.11, 0.6, {"BOTSLOW"}), history, history[-1])
        self.assertEqual(report.counts, {kind: 1})
        self.assertNotIn("idle ", stdout.getvalue())
        self.assertNotIn("idle ", output.getvalue())
        return json.loads(output.getvalue().splitlines()[0]), stdout.getvalue()

    def test_counts_partial_cpu_and_ranks_all_computing_threads(self):
        record, printed = self.turn("computing")
        self.assertEqual(record["kind"], "computing")
        computing = record["evidence"]["computing"]
        self.assertEqual([row["tid"] for row in computing], [101, 104])
        self.assertAlmostEqual(computing[0]["ms"], 300)
        self.assertAlmostEqual(computing[1]["ms"], 100)
        self.assertIn("computing: thread 101 'map', 300.0 ms", printed)
        self.assertIn("disk", record["evidence"])
        self.assertIn("waiting for CPU", record["evidence"])

    def test_disk_takes_precedence_over_the_run_queue(self):
        record, printed = self.turn("disk")
        self.assertEqual(record["kind"], "disk")
        self.assertIn("disk: thread 102 'storage', 500.0 ms (io_schedule)", printed)

    def test_scheduler_wait(self):
        record, printed = self.turn("waiting for CPU")
        self.assertIn("waiting for CPU: thread 103 'queued', 400.0 ms", printed)
        self.assertNotIn("lock", record["evidence"])

    def test_recently_active_thread_stops_on_futex(self):
        record, printed = self.turn("lock")
        self.assertEqual(record["kind"], "lock")
        self.assertIn("lock: thread 101 'map', 450.0 ms (futex_wait_queue), world thread 100 'world'", printed)

    def test_only_unchanged_futex_sleepers_are_unknown(self):
        record, printed = self.turn("unknown")
        self.assertEqual(record["evidence"], {})
        self.assertIn("unknown: no qualifying thread evidence", printed)

    def test_steady_samples_read_schedstat_and_skip_never_run_threads(self):
        self.thread(100)
        self.thread(101, runtime=1)
        self.thread(102)
        self.sample(0)
        with patch.object(self.reader, "read", wraps=self.reader.read) as read:
            self.sample(0.05)
            self.assertEqual([call.args[:2] for call in read.call_args_list if isinstance(call.args[0], int)],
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
