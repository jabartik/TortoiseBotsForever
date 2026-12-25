#!/usr/bin/env python3
"""Sample a Linux game server from the same user and PID namespace.

    python3 forever/tools/slow_turn_sampler.py PID world.log server.log \
        --threshold-ms 200 --duration 1200 --output slow-turns.jsonl

Use the world thread's ID with --world-tid if it differs from PID. Log paths
are optional. Follow an active log from its end. Use a new output file for
each run. Ctrl-C and SIGTERM print the final table. JSONL holds the samples from 2 s
before each detected span through 1 s after it, plus minute summaries.
Windows retain the world thread, threads with evidence, and threads that
changed or were runnable or in uninterruptible sleep.
The default 200 MB file limit can be changed with --max-output-mb.
Turn counting continues when windows no longer fit. Older or interrupted
windows can be incomplete.

The log receipt time approximates when a span ended (or was still running
for BOTHANG). Buffered logs can shift this window. A pause in world-thread
CPU progress can also be normal sleep. A slow turn that keeps the world
thread on the CPU needs a log line. Times come from pairs of samples inside
the span. The largest per-thread time must explain at least half the span,
with contenders within 20% of it shown alongside it. Otherwise the verdict is
unknown; threads that waited on a futex for at least half the span and then
computed at once are listed below it, because a finished worker looks the same
as one that is held up by a lock. Disk evidence cannot identify a device. Pressure is system-wide. An
unavailable field is null.
"""

from __future__ import annotations

import argparse
from collections import Counter, deque
from dataclasses import dataclass, field
from datetime import datetime, timezone
import json
import math
import os
from pathlib import Path
import re
import resource
import signal
import stat
import sys
import time
from typing import NamedTuple


INTERVAL = 1 / 20
CPU_TARGET = 2
RATE_CHECK_SECONDS = 5
DEFAULT_OUTPUT_MB = 200
BEFORE, AFTER = 2, 1
WATCHDOG_REPEAT = 5  # forever/src/host/TbPerfGuardPure.h:462
HISTORY = BEFORE + AFTER + 2 * WATCHDOG_REPEAT
TICK = 1 / os.sysconf("SC_CLK_TCK")
MEASURED_KINDS = ("computing", "disk", "waiting for CPU")
WAIT = "futex wait"  # evidence only: a finished worker waits like one that is held up, so it is never the verdict
KINDS = (*MEASURED_KINDS, "unknown")
IO_WAIT = {"io_schedule", "io_schedule_timeout"}

# forever/src/host/TbPerfGuardPure.h:442,491,572 and forever/src/host/TbPerfGuard.cpp:128,160,210,321,364,489.
SPAN = re.compile(rb"TortoiseBots: (BOTSLOW|BOTSTRETCH|BOTPASS|BOTHANG) (?:ms=(\d{1,10})|bot=\S+ step=\S+ "
                  rb"map=\d+ instance=\d+ created=[01] ms=(\d{1,10}))(?=\s|$)")
# BOTPERF reports a window maximum (forever/src/host/TbBotPerfPure.h:52). The [world_tick] emitter is
# outside this checkout. The measurement notes describe its map timing as a minute maximum.
PERIODIC = re.compile(rb"(?:\[world_tick\]|TortoiseBots: BOTPERF passUs=\d+ maxUs=\d+)")


class Thread(NamedTuple):
    name: str
    state: str
    start_ticks: int
    user_ticks: int
    system_ticks: int
    major_faults: int
    runtime_ns: int | None
    queue_ns: int | None
    slices: int | None
    wchan: str | None
    syscall: int | str | None
    futex_wait: bool
    blkio_ticks: int | None = None


class Sample(NamedTuple):
    at: float
    epoch: float
    threads: dict
    pressure: dict
    interval: float = INTERVAL
    unread: frozenset = frozenset()


def parse_stat(data):
    # The name can contain spaces and closing parentheses. Field 42 is block I/O delay in clock ticks.
    first, last = data.index(b"("), data.rindex(b")")
    fields = data[last + 2:].split()
    identity = (data[first + 1:last].decode(errors="replace"), fields[0].decode(),
                int(fields[19]), int(fields[11]), int(fields[12]), int(fields[9]))
    return identity, int(fields[39]) if len(fields) > 39 else None


def futex_numbers(proc):
    # The target may use a different ABI from the sampler. With no ELF header, use wchan only.
    try:
        with open(proc / "exe", "rb", buffering=0) as binary:
            elf = binary.read(20)
    except OSError:
        return (), ()
    if len(elf) < 20 or elf[:4] != b"\x7fELF" or elf[5] not in (1, 2):
        return (), ()
    machine = int.from_bytes(elf[18:20], "little" if elf[5] == 1 else "big")
    if (elf[4], machine) == (2, 62):  # x86-64
        return (202,), (449, 455)
    if machine in (3, 40) and elf[4] == 1:  # i386 and ARM
        return (240, 422), (449, 455)
    if machine in (183, 243) and elf[4] == 2:  # AArch64 and RISC-V 64
        return (98,), (449, 455)
    return (), ()


def parse_syscall(data, futex, futex2):
    fields = data.split()
    if fields == [b"running"]:
        return "running", False
    try:
        number = int(fields[0])
    except (ValueError, IndexError):
        return None, False
    if number in futex and len(fields) > 2:
        try:
            op = int(fields[2], 0) & ~(128 | 256)  # FUTEX_PRIVATE_FLAG and FUTEX_CLOCK_REALTIME
        except ValueError:
            return number, False
        return number, op in (0, 6, 9, 11, 13)  # wait, lock PI, wait bitset, wait requeue PI, lock PI2
    return number, number in futex2


class ProcReader:
    def __init__(self, root, pid, world_tid=None):
        self.task = root / str(pid) / "task"
        self.task_path = os.fspath(self.task)
        self.world_tid = pid if world_tid is None else world_tid
        self.pressure = root / "pressure"
        self.futex, self.futex2 = futex_numbers(self.task.parent)
        self.fds = {}
        self.missing = set()
        self.threads = {}
        self.schedules = {}
        self.last_cpu = {}
        self.next_refresh = 0
        limit = resource.getrlimit(resource.RLIMIT_NOFILE)[0]
        self.fd_budget = math.inf if limit == resource.RLIM_INFINITY else limit // 2

    def read(self, group, key, path):
        fds = self.fds.get(group)
        if fds is None:
            fds = self.fds[group] = {}
        fd = fds.get(key)
        if fd == -1:
            return b""
        length = 128 if key == "schedstat" else 4096
        try:
            if fd is None:
                fd = os.open(path, os.O_RDONLY)
                if len(self.fds) * 4 <= self.fd_budget:
                    fds[key] = fd
                else:
                    try:
                        return os.read(fd, length)
                    finally:
                        os.close(fd)
            return os.pread(fd, length, 0)
        except PermissionError:
            # A denied syscall read can be more expensive than the successful proc reads combined.
            cached = fds.get(key)
            if cached is not None:
                os.close(cached)
            fds[key] = -1
            return b""
        except OSError:
            return b""

    def forget(self, group):
        for fd in self.fds.pop(group, {}).values():
            if fd >= 0:
                os.close(fd)

    def retry_denied(self):
        for fds in self.fds.values():
            for key in [key for key, fd in fds.items() if fd == -1]:
                del fds[key]
        self.schedules.clear()

    def thread(self, tid, path, before, now, refresh, detailed):
        schedule = self.read(tid, "schedstat", path + "/schedstat")
        changed = before is None or schedule != self.schedules.get(tid)
        if schedule and not changed and not detailed and not refresh and tid != self.world_tid:
            return before
        try:
            fields, blkio_ticks = parse_stat(self.read(tid, "stat", path + "/stat"))
        except (ValueError, IndexError):
            self.forget(tid)
            self.schedules.pop(tid, None)
            return None
        if not changed and before.start_ticks == fields[2]:
            runtime, wait, slices = before[6:9]
        else:
            self.schedules[tid] = schedule
            try:
                runtime, wait, slices = map(int, schedule.split())
            except ValueError:
                self.missing.add("schedstat")
                runtime = wait = slices = None
        if before is not None and before.start_ticks != fields[2]:
            before = None
            self.last_cpu.pop(tid, None)
        if before is not None and (runtime is not None and runtime > (before.runtime_ns or 0)
                                   or fields[3:5] != before[3:5]):
            self.last_cpu[tid] = now
        if (before is not None and not changed and fields == before[:6]
                and blkio_ticks == before.blkio_ticks and not detailed):
            return before
        wchan = self.read(tid, "wchan", path + "/wchan").strip()
        if not wchan or wchan == b"0" and fields[1] in ("S", "D"):
            self.missing.add("wchan")
        syscall, futex_wait = parse_syscall(self.read(tid, "syscall", path + "/syscall"), self.futex, self.futex2)
        if syscall is None:
            self.missing.add("syscall")
        return Thread(*fields, runtime, wait, slices, wchan.decode(errors="replace") if wchan not in (b"", b"0") else None,
                      syscall, futex_wait, blkio_ticks)

    def sample(self, detailed=False, interval=INTERVAL):
        now = time.monotonic()
        refresh = now >= self.next_refresh
        if refresh:
            self.next_refresh = now + 1
        threads = {}
        unread = set()
        for entry in os.listdir(self.task_path):
            if not entry.isdecimal():
                continue
            tid = int(entry)
            before = self.threads.get(tid)
            if (not refresh and tid != self.world_tid and before is not None
                    and before.state not in ("D", "R")
                    and not (before.runtime_ns or before.user_ticks or before.system_ticks)):
                threads[tid] = before
                unread.add(tid)
                continue
            focus = detailed and (tid == self.world_tid or before is not None and (
                before.state in ("D", "R") or now - self.last_cpu.get(tid, -math.inf) <= BEFORE))
            thread = self.thread(tid, self.task_path + "/" + entry, before, now, refresh, focus)
            if thread is not None:
                threads[tid] = thread
        for tid in self.threads.keys() - threads.keys():
            self.forget(tid)
            self.schedules.pop(tid, None)
            self.last_cpu.pop(tid, None)
        self.threads = threads
        pressure = {}
        for key in ("io", "memory", "cpu"):
            data = self.read("pressure", key, self.pressure / key).strip()
            pressure[key] = data.decode(errors="replace") if data else None
            if not data:
                self.missing.add(f"{key} pressure")
        return Sample(time.monotonic(), time.time(), threads, pressure, interval, frozenset(unread))

    def close(self):
        for group in tuple(self.fds):
            self.forget(group)


class LogTail:
    READ_SIZE = 64 * 1024
    ANCHOR_SIZE = 64

    def __init__(self, path):
        self.path = path
        self.fd = None
        self.identity = None
        self.offset = 0
        self.anchor = self.partial = b""
        self.skip_line = False
        self.error = None
        self.open(at_end=True)

    def open(self, at_end=False):
        self.error = None
        fd = None
        try:
            fd = os.open(self.path, os.O_RDONLY | os.O_NONBLOCK)
            info = os.fstat(fd)
            if not stat.S_ISREG(info.st_mode):
                os.close(fd)
                self.error = "expected a regular log file"
                return
        except OSError as error:
            if fd is not None:
                os.close(fd)
            self.error = error.strerror
            return
        self.fd = fd
        self.identity = (info.st_dev, info.st_ino)
        self.offset = info.st_size if at_end else 0
        self.anchor = self.partial = b""
        self.skip_line = False
        if self.offset:
            self.anchor = self.read_anchor()
            self.skip_line = bool(self.anchor and not self.anchor.endswith(b"\n"))

    def close(self):
        if self.fd is not None:
            os.close(self.fd)
            self.fd = None

    def read_anchor(self):
        length = min(self.offset, self.ANCHOR_SIZE)
        return os.pread(self.fd, length, self.offset - length)

    def read(self):
        # Compare bytes as well as the size, in case a copy-truncated file has already grown back.
        if self.offset and self.read_anchor() != self.anchor:
            self.offset = 0
            self.anchor = self.partial = b""
            self.skip_line = False
        data = os.pread(self.fd, self.READ_SIZE, self.offset)
        self.offset += len(data)
        self.anchor = (self.anchor + data)[-self.ANCHOR_SIZE:]
        return data

    def lines(self):
        if self.fd is None:
            self.open()
        if self.fd is None:
            return []
        try:
            data = self.read()
            if len(data) < self.READ_SIZE:
                try:
                    info = os.stat(self.path)
                except OSError as error:
                    self.error = error.strerror
                else:
                    self.error = None
                    if (info.st_dev, info.st_ino) != self.identity:
                        old_lines = self.complete_lines(data)
                        self.close()
                        self.open()
                        return old_lines + (self.complete_lines(self.read()) if self.fd is not None else [])
            return self.complete_lines(data)
        except OSError as error:
            self.error = error.strerror
            self.close()
            return []

    def complete_lines(self, data):
        if not data:
            return []
        *lines, self.partial = (self.partial + data).split(b"\n")
        if self.skip_line and lines:
            lines = lines[1:]
            self.skip_line = False
        if len(self.partial) >= self.READ_SIZE:
            self.partial = b""
            self.skip_line = True
        return lines


def log_signal(line):
    if b"TortoiseBots: " not in line and b"[world_tick]" not in line:
        return None, None
    match = SPAN.search(line)
    if match:
        tag, first, last = match.groups()
        if first is not None or tag == b"BOTSLOW":
            return tag.decode(), int(first or last) / 1000
    match = PERIODIC.search(line)
    if match:
        return ("world_tick" if match[0].startswith(b"[") else "BOTPERF"), None
    return None, None


def progress(thread):
    return thread.start_ticks, thread.user_ticks, thread.system_ticks, thread.runtime_ns, thread.slices


class NoProgress:
    def __init__(self, threshold, world_tid):
        self.threshold = threshold
        self.tid = world_tid
        self.start = self.last = self.key = None

    def update(self, sample):
        thread = sample.threads.get(self.tid)
        key = progress(thread) if thread and thread.state not in ("Z", "X") else None
        if key is not None and key == self.key and sample.at - self.last <= 2 * sample.interval:
            self.last = sample.at
            return None
        completed = self.span()
        self.start = self.last = sample.at
        self.key = key
        return completed

    def span(self):
        if self.key is not None and self.last - self.start >= self.threshold:
            return self.start, self.last
        return None


@dataclass
class Event:
    start: float
    end: float
    tags: set = field(default_factory=set)
    spans: set = field(default_factory=set)

    def ready_at(self):
        grace = WATCHDOG_REPEAT + 2 * INTERVAL if "BOTHANG" in self.tags and "BOTPASS" not in self.tags else AFTER
        return self.end + grace


def add_event(pending, start, end, tag):
    event = Event(start, end, {tag}, {(tag, round((end - start) * 1000))})
    for other in pending[:]:
        overlap = min(event.end, other.end) - max(event.start, other.start)
        # Step and watchdog lines can describe the same pass as BOTPASS. A small edge overlap
        # can also come from polling adjacent turns, so merge only when it covers most of a span.
        if overlap > 0 and 2 * overlap >= min(event.end - event.start, other.end - other.start):
            event.start = min(event.start, other.start)
            event.end = max(event.end, other.end)
            event.tags.update(other.tags)
            event.spans.update(other.spans)
            pending.remove(other)
    pending.append(event)


def follow_logs(logs, pending, periodic, warned):
    for log in logs:
        for line in log.lines():
            tag, duration = log_signal(line)
            if duration:
                received = time.monotonic()
                add_event(pending, received - duration, received, tag)
            elif tag:
                periodic[tag] += 1
        if log.error and (log.path, log.error) not in warned:
            print(f"Cannot follow {log.path}: {log.error}. Will retry.", file=sys.stderr)
            warned.add((log.path, log.error))


def delta(before, after):
    return after - before if before is not None and after is not None and after >= before else 0


def cpu_time(before, after):
    if before.runtime_ns is not None and after.runtime_ns is not None:
        return delta(before.runtime_ns, after.runtime_ns) / 1e9
    return (delta(before.user_ticks, after.user_ticks) + delta(before.system_ticks, after.system_ticks)) * TICK


def futex_evidence(thread):
    if thread.state == "S":
        if "futex" in (thread.wchan or ""):
            return thread.wchan
        if thread.futex_wait:
            return "futex wait syscall"
    return None


def disk_time(before, after, blocked):
    if before.state == after.state == "D":
        return blocked, after.wchan if after.wchan in IO_WAIT else "uninterruptible sleep"
    # A delay can be posted at wakeup for a wait that started in an earlier sample.
    return min(blocked, delta(before.blkio_ticks, after.blkio_ticks) * TICK), "block I/O delay"


def at_least(value, minimum):
    return value >= minimum or math.isclose(value, minimum, abs_tol=1e-8, rel_tol=0)


def attribute(event, window, world_tid):
    times = Counter()
    details = {}
    names = {}
    resumed = set()
    world_coverage = 0
    for previous, sample in zip(window, window[1:]):
        if previous.at > event.end:
            break
        if previous.at < event.start:
            continue
        elapsed = sample.at - previous.at
        if not 0 < elapsed <= 2 * sample.interval:
            continue
        after_turn = sample.at > event.end
        for tid, thread in sample.threads.items():
            # A counter read once a second cannot locate a CPU burst in the last sample interval.
            if tid in previous.unread or tid in sample.unread:
                continue
            before = previous.threads.get(tid)
            if before is None or before.start_ticks != thread.start_ticks:
                continue
            key = (tid, thread.start_ticks)
            if after_turn:
                if times[WAIT, key] and cpu_time(before, thread):
                    resumed.add(key)
                continue
            if tid == world_tid:
                world_coverage += elapsed
            if before is thread and thread.state not in ("D", "S"):
                continue
            cpu = min(cpu_time(before, thread), elapsed)
            queued = min(delta(before.queue_ns, thread.queue_ns) / 1e9, elapsed - cpu)
            blocked = elapsed - cpu - queued
            disk, disk_detail = disk_time(before, thread, blocked)
            lock = futex_evidence(thread) if blocked - disk > 1e-9 and futex_evidence(before) else None
            if not (cpu or queued or disk or lock):
                continue
            names[key] = thread.name
            if cpu:
                times["computing", key] += cpu
            if queued:
                times["waiting for CPU", key] += queued
                details["waiting for CPU", key] = "scheduler run queue"
            if disk:
                times["disk", key] += disk
                details["disk", key] = disk_detail
            if lock:
                times[WAIT, key] += blocked - disk
                details[WAIT, key] = lock
    length = event.end - event.start
    rows = {kind: [] for kind in (*KINDS, WAIT)}
    for (kind, key), seconds in sorted(times.items(), key=lambda item: (-item[1], item[0])):
        if kind == WAIT and (key not in resumed or not at_least(seconds, length / 2)):
            continue
        tid, _ = key
        rows[kind].append({"tid": tid, "name": names[key], "ms": seconds * 1000, "share_pct": 100 * seconds / length,
                           "detail": details.get((kind, key))})
    return rows, max(0, (length - world_coverage) * 1000)


def iso(epoch):
    return datetime.fromtimestamp(epoch, timezone.utc).isoformat(timespec="milliseconds")


def format_evidence(row):
    detail = f" ({row['detail']})" if row["detail"] else ""
    return (f"{row['kind']}: thread {row['tid']} {row['name']!r}, "
            f"{row['ms']:.1f} ms ({row['share_pct']:.1f}% of span){detail}")


class Report:
    def __init__(self, output, world_tid, max_bytes=DEFAULT_OUTPUT_MB * 1_000_000):
        self.output = output
        self.world_tid = world_tid
        self.counts = Counter()
        self.totals = Counter()
        self.events = 0
        self.start = time.monotonic()
        self.cpu_start = time.process_time()
        self.samples = 0
        self.thread_count = 0
        self.peak_threads = 0
        self.max_bytes = max_bytes
        self.bytes_written = 0
        self.windows_skipped = 0

    def write(self, records):
        lines = []
        size = self.bytes_written
        for record in records:
            line = json.dumps(record, separators=(",", ":")) + "\n"
            size += len(line)
            if size > self.max_bytes:
                return False
            lines.append(line)
        self.output.writelines(lines)
        self.output.flush()
        self.bytes_written = size
        return True

    def turn(self, event, history, latest):
        self.events += 1
        start, end = event.start - BEFORE, event.end + AFTER
        window = [sample for sample in history if start <= sample.at <= end]
        rows, missing = attribute(event, window, self.world_tid)
        clock = min(window, key=lambda sample: abs(sample.at - event.end), default=latest)
        anchor = clock.epoch - clock.at
        when = iso(anchor + event.start)
        duration = event.end - event.start
        tags = sorted(event.tags)
        spans = sorted(event.spans)
        sources = ", ".join(f"{tag} {ms} ms" for tag, ms in spans) if spans else ", ".join(tags)
        ranked = sorted((dict(row, kind=kind) for kind in MEASURED_KINDS for row in rows[kind]),
                        key=lambda row: -row["ms"])
        candidates = ranked
        if ranked and at_least(ranked[0]["ms"] / 1000, duration / 2):
            rows[WAIT] = []
        else:
            candidates = []
            ranked += [dict(row, kind=WAIT) for row in rows[WAIT]]
        leaders = []
        if candidates:
            minimum = 0.8 * candidates[0]["ms"] / 1000
            leaders = [row for row in candidates if at_least(row["ms"] / 1000, minimum)]
        kind = leaders[0]["kind"] if leaders else "unknown"
        self.counts[kind] += 1
        self.totals[kind] += duration
        if leaders:
            verdict = " | ".join(map(format_evidence, leaders))
        elif ranked:
            verdict = "unknown: no thread explained half the span"
        else:
            verdict = "unknown: no qualifying thread evidence"
        print(f"{when}  {duration * 1000:.0f} ms span  {sources}  {verdict}", flush=True)
        remaining = ranked[len(leaders):]
        shown = set()
        for row in remaining:
            if row["kind"] not in shown:
                print(f"  {format_evidence(row)}")
                shown.add(row["kind"])
        if len(remaining) > len(shown):
            print(f"  {len(remaining) - len(shown)} more evidence rows omitted from the console")
        if missing > 0.05:
            print(f"  world thread without paired samples: unknown {missing:.1f} ms")
        if (not window or window[0].at - start > window[0].interval or end - window[-1].at > window[-1].interval
                or any(right.at - left.at > 2 * right.interval for left, right in zip(window, window[1:]))):
            print("  sample window is incomplete")

        def records():
            yield {"type": "turn", "id": self.events, "utc": when, "start": event.start, "end": event.end,
                   "signals": tags, "spans_ms": spans, "thread_fields": Thread._fields, "tick_seconds": TICK,
                   "kind": kind, "leaders": leaders, "evidence": {key: value for key, value in rows.items() if value}}
            selected = {self.world_tid}
            selected.update(row["tid"] for evidence in rows.values() for row in evidence)
            first = window[0].threads if window else {}
            for sample in window:
                selected.update(tid for tid, thread in sample.threads.items()
                                if thread.state in ("D", "R") or thread != first.get(tid))
            for sample in window:
                yield {"type": "sample", "turn": self.events, "monotonic": sample.at, "epoch": sample.epoch,
                       "threads": {tid: sample.threads[tid] for tid in sorted(selected & sample.threads.keys())},
                       "pressure": sample.pressure}

        if self.windows_skipped or not self.write(records()):
            self.windows_skipped += 1

    def metrics(self):
        elapsed = time.monotonic() - self.start
        cpu = 100 * (time.process_time() - self.cpu_start) / elapsed
        rate = self.samples / elapsed
        mean_threads = self.thread_count / self.samples if self.samples else 0
        status = f" (above {CPU_TARGET}% target)" if cpu >= CPU_TARGET else ""
        return (f"sampler CPU {cpu:.2f}% of one core{status}, {rate:.1f} samples/s, "
                f"mean {mean_threads:.1f} threads, peak {self.peak_threads}")

    def minute(self, periodic):
        line = (f"{iso(time.time())}  {self.metrics()}, {self.events} turns so far, "
                f"{periodic['world_tick']} world_tick and {periodic['BOTPERF']} BOTPERF lines this minute")
        print(line, flush=True)
        self.write(({"type": "minute", "summary": line},))

    def finish(self):
        print(self.metrics())
        print("Kind                 Turns       Turn ms")
        for kind in KINDS:
            print(f"{kind:20} {self.counts[kind]:5} {self.totals[kind] * 1000:13.1f}")
        print("Wait times from sampled states are estimates.")
        if self.windows_skipped:
            print(f"Output size limit ({self.max_bytes:,} bytes). Windows skipped {self.windows_skipped}. All turns counted.")


def record(args, output):
    reader = ProcReader(Path("/proc"), args.pid, args.world_tid)
    logs = []
    report = Report(output, args.world_tid, args.max_output_mb * 1_000_000)
    pause = NoProgress(args.threshold_ms / 1000, args.world_tid)
    history, pending, periodic = deque(), [], Counter()
    latest = leader_birth = None
    warned = set()
    interval = INTERVAL
    next_sample = report.start
    next_summary = report.start + 60
    rate_check_at, rate_cpu = report.start, report.cpu_start
    deadline = report.start + args.duration if args.duration else math.inf
    stopping = False

    def request_stop(_signum, _frame):
        nonlocal stopping
        stopping = True

    previous_term = signal.signal(signal.SIGTERM, request_stop)
    try:
        logs = [LogTail(path) for path in args.logs]
        while not stopping and time.monotonic() < deadline:
            watchdog = any("BOTHANG" in event.tags and "BOTPASS" not in event.tags for event in pending)
            try:
                sample = reader.sample(detailed=watchdog or pause.span() is not None, interval=interval)
            except FileNotFoundError:
                print("Target process is gone or missing from this PID namespace.", file=sys.stderr)
                if latest:
                    follow_logs(logs, pending, periodic, warned)
                break
            leader = sample.threads.get(args.pid)
            if not leader or leader.state in ("Z", "X") or leader_birth not in (None, leader.start_ticks):
                print("Target process exited, changed, or its task stat is unreadable.", file=sys.stderr)
                if latest:
                    follow_logs(logs, pending, periodic, warned)
                break
            latest = sample
            leader_birth = leader.start_ticks
            report.samples += 1
            report.thread_count += len(sample.threads)
            report.peak_threads = max(report.peak_threads, len(sample.threads))
            for key in reader.missing - warned:
                print(f"Some {key} readings are unavailable. Missing values are unknown.", file=sys.stderr)
            warned.update(reader.missing)
            if args.world_tid not in sample.threads and "world" not in warned:
                print("World thread is unreadable or has exited. Check --world-tid.", file=sys.stderr)
                warned.add("world")
            history.append(sample)
            while sample.at - history[0].at > HISTORY:
                history.popleft()
            completed = pause.update(sample)
            if completed:
                add_event(pending, *completed, "no CPU progress")
            follow_logs(logs, pending, periodic, warned)
            ongoing = pause.span()
            for event in pending[:]:
                if sample.at >= event.ready_at() and not (ongoing and ongoing[0] < event.end):
                    report.turn(event, history, sample)
                    pending.remove(event)
            if sample.at >= next_summary:
                report.minute(periodic)
                reader.retry_denied()
                periodic.clear()
                next_summary = sample.at + 60
            now = time.monotonic()
            if now - rate_check_at >= RATE_CHECK_SECONDS:
                cpu_now = time.process_time()
                load = 100 * (cpu_now - rate_cpu) / (now - rate_check_at)
                rate_check_at, rate_cpu = now, cpu_now
                if load >= CPU_TARGET:
                    interval *= load / (CPU_TARGET * 0.85)
                    print(f"Sampler CPU {load:.2f}% of one core, reducing target to {1 / interval:.1f} samples/s.",
                          flush=True)
                    next_sample = now
            next_sample += interval
            if next_sample <= now:
                next_sample = now + interval
            time.sleep(max(0, min(next_sample, deadline) - now))
    except KeyboardInterrupt:
        pass
    finally:
        ongoing = pause.span()
        if ongoing:
            add_event(pending, *ongoing, "no CPU progress")
        if latest:
            for event in pending:
                report.turn(event, history, latest)
        for log in logs:
            log.close()
        reader.close()
        report.finish()
        signal.signal(signal.SIGTERM, previous_term)
    return 0 if latest else 1


def positive(value):
    result = float(value)
    if result <= 0 or not math.isfinite(result):
        raise argparse.ArgumentTypeError("expected a finite positive number")
    return result


def positive_int(value):
    result = int(value)
    if result <= 0:
        raise argparse.ArgumentTypeError("expected a positive integer")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("pid", type=int, help="server process ID")
    parser.add_argument("logs", nargs="*", type=Path, help="active server log paths")
    parser.add_argument("--world-tid", type=int, help="world thread ID (default: PID)")
    parser.add_argument("--threshold-ms", type=positive, default=200, help="world thread CPU pause threshold (default: 200)")
    parser.add_argument("--duration", type=positive, help="sample for this many seconds (default: until stopped)")
    parser.add_argument("--output", type=Path, default=Path("slow-turns.jsonl"), help="new JSONL file")
    parser.add_argument("--max-output-mb", type=positive_int, default=DEFAULT_OUTPUT_MB,
                        help=f"maximum JSONL size in MB (default: {DEFAULT_OUTPUT_MB})")
    args = parser.parse_intermixed_args()
    args.world_tid = args.pid if args.world_tid is None else args.world_tid
    if args.pid <= 0 or args.world_tid <= 0:
        parser.error("PID and world thread ID must be positive")
    try:
        with args.output.open("x", encoding="utf-8") as output:
            return record(args, output)
    except OSError as error:
        print(f"Sampler stopped: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
