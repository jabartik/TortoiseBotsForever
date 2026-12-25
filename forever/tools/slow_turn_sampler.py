#!/usr/bin/env python3
"""Sample a Linux game server from the same user and PID namespace.

    python3 forever/tools/slow_turn_sampler.py PID world.log server.log \
        --threshold-ms 200 --duration 1200 --output slow-turns.jsonl

Use the world thread's ID with --world-tid if it differs from PID. Log paths
are optional. Follow an active log from its end. Use a new output file for
each run. Ctrl-C prints the final table. JSONL holds the samples from 2 s
before each detected span through 1 s after it, plus minute summaries.
The recent sample history is bounded. Older or interrupted windows can
be incomplete.

The log receipt time approximates when a span ended (or was still running
for BOTHANG). Buffered logs can shift this window. A pause in world-thread
CPU progress can also be normal sleep. A slow turn that keeps the world
thread on the CPU needs a log line. Live samples describe thread activity,
including idle workers, and cannot name the code or thread a waiter depends
on. Disk evidence cannot identify a device. Lock evidence includes futex
condition waits. Pressure is system-wide. An unavailable field is null.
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
import stat
import sys
import time
from typing import NamedTuple


INTERVAL = 1 / 20
BEFORE, AFTER = 2, 1
WATCHDOG_REPEAT = 5  # forever/src/host/TbPerfGuardPure.h:462
HISTORY = BEFORE + AFTER + 2 * WATCHDOG_REPEAT
TICK = 1 / os.sysconf("SC_CLK_TCK")
KINDS = ("computing", "disk", "lock", "waiting for CPU", "unknown")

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


class Sample(NamedTuple):
    at: float
    epoch: float
    threads: dict
    pressure: dict


def parse_stat(data):
    # The name can contain spaces and closing parentheses.
    first, last = data.index(b"("), data.rindex(b")")
    fields = data[last + 2:].split()
    return (data[first + 1:last].decode(errors="replace"), fields[0].decode(),
            int(fields[19]), int(fields[11]), int(fields[12]), int(fields[9]))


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
    def __init__(self, root, pid):
        self.task = root / str(pid) / "task"
        self.pressure = root / "pressure"
        self.futex, self.futex2 = futex_numbers(self.task.parent)
        self.fds = {}
        self.missing = set()
        limit = resource.getrlimit(resource.RLIMIT_NOFILE)[0]
        self.fd_budget = math.inf if limit == resource.RLIM_INFINITY else limit // 2

    def read(self, group, key, path):
        fds = self.fds.setdefault(group, {})
        fd = fds.get(key)
        if fd == -1:
            return b""
        try:
            if fd is None:
                fd = os.open(path, os.O_RDONLY)
                if len(self.fds) * 4 <= self.fd_budget:
                    fds[key] = fd
                else:
                    try:
                        return os.read(fd, 4096)
                    finally:
                        os.close(fd)
            return os.pread(fd, 4096, 0)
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

    def thread(self, tid, path):
        try:
            fields = parse_stat(self.read(tid, "stat", path + "/stat"))
        except (ValueError, IndexError):
            self.forget(tid)
            return None
        try:
            runtime, wait, slices = map(int, self.read(tid, "schedstat", path + "/schedstat").split())
        except ValueError:
            self.missing.add("schedstat")
            runtime = wait = slices = None
        wchan = self.read(tid, "wchan", path + "/wchan").strip()
        if not wchan or wchan == b"0" and fields[1] in ("S", "D"):
            self.missing.add("wchan")
        syscall, futex_wait = parse_syscall(self.read(tid, "syscall", path + "/syscall"), self.futex, self.futex2)
        if syscall is None:
            self.missing.add("syscall")
        return Thread(*fields, runtime, wait, slices, wchan.decode(errors="replace") if wchan not in (b"", b"0") else None,
                      syscall, futex_wait)

    def sample(self):
        threads = {}
        with os.scandir(self.task) as entries:
            for entry in entries:
                if entry.name.isdecimal():
                    tid = int(entry.name)
                    thread = self.thread(tid, entry.path)
                    if thread is not None:
                        threads[tid] = thread
        for tid in self.fds.keys() - threads.keys() - {"pressure"}:
            self.forget(tid)
        pressure = {}
        for key in ("io", "memory", "cpu"):
            data = self.read("pressure", key, self.pressure / key).strip()
            pressure[key] = data.decode(errors="replace") if data else None
            if not data:
                self.missing.add(f"{key} pressure")
        return Sample(time.monotonic(), time.time(), threads, pressure)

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
        if key is not None and key == self.key and sample.at - self.last <= 2 * INTERVAL:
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


def interval_evidence(before, after, elapsed):
    cpu = delta(before.runtime_ns, after.runtime_ns) / 1e9
    if not cpu:
        cpu = (delta(before.user_ticks, after.user_ticks) + delta(before.system_ticks, after.system_ticks)) * TICK
    cpu = min(cpu, elapsed)
    queued = min(delta(before.queue_ns, after.queue_ns) / 1e9, elapsed - cpu)
    blocked = elapsed - cpu - queued
    evidence = Counter()
    if cpu and elapsed - cpu <= TICK:
        evidence["computing"] = cpu
    if queued:
        evidence["waiting for CPU"] = queued
    if blocked and before.state == after.state == "D":
        io_wait = {"io_schedule", "io_schedule_timeout"}
        if (before.wchan in io_wait and after.wchan in io_wait) or after.major_faults > before.major_faults:
            evidence["disk"] = blocked
    if blocked and before.state == after.state == "S":
        if all(thread.futex_wait or "futex" in (thread.wchan or "") for thread in (before, after)):
            evidence["lock"] = blocked
    unknown = elapsed - sum(evidence.values())
    if unknown > 0:
        evidence["unknown"] = unknown
    return evidence


def attribute(event, window, world_tid):
    threads = {}
    previous = None
    world_coverage = 0.0
    for sample in window:
        if not event.start <= sample.at <= event.end:
            continue
        for tid, thread in sample.threads.items():
            key = (tid, thread.start_ticks)
            row = threads.setdefault(key, (thread.name, Counter()))
            if previous is None:
                continue
            before = previous.threads.get(tid)
            if before is None or before.start_ticks != thread.start_ticks:
                continue
            elapsed = sample.at - previous.at
            row[1].update(interval_evidence(before, thread, elapsed) if elapsed <= 2 * INTERVAL
                          else {"unknown": elapsed})
            if tid == world_tid:
                world_coverage += elapsed
        previous = sample
    return threads, max(0, event.end - event.start - world_coverage)


def iso(epoch):
    return datetime.fromtimestamp(epoch, timezone.utc).isoformat(timespec="milliseconds")


class Report:
    def __init__(self, output, world_tid):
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

    def write(self, record):
        self.output.write(json.dumps(record, separators=(",", ":")) + "\n")

    def turn(self, event, history, latest):
        self.events += 1
        start, end = event.start - BEFORE, event.end + AFTER
        window = [sample for sample in history if start <= sample.at <= end]
        rows, missing = attribute(event, window, self.world_tid)
        clock = min(window, key=lambda sample: abs(sample.at - event.end), default=latest)
        anchor = clock.epoch - clock.at
        when = iso(anchor + event.start)
        length = (event.end - event.start) * 1000
        tags = sorted(event.tags)
        spans = sorted(event.spans)
        sources = ", ".join(f"{tag} {ms} ms" for tag, ms in spans) if spans else ", ".join(tags)
        print(f"{when}  {length:.0f} ms span  {sources}", flush=True)
        totals = Counter()
        for (tid, _), (name, evidence) in sorted(rows.items()):
            found = ", ".join(f"{kind} {evidence[kind] * 1000:.1f} ms" for kind in KINDS if evidence[kind] > 0)
            print(f"  thread {tid} {name!r}: {found or 'unknown'}")
            totals.update(evidence)
            if not evidence:
                totals.setdefault("unknown", 0)
        if missing:
            totals["unknown"] += missing
            print(f"  world thread without paired samples: unknown {missing * 1000:.1f} ms")
        if (not window or window[0].at - start > INTERVAL or end - window[-1].at > INTERVAL
                or any(right.at - left.at > 2 * INTERVAL for left, right in zip(window, window[1:]))):
            print("  sample window is incomplete")
        self.counts.update(totals.keys())
        self.totals.update(totals)
        self.write({"type": "turn", "id": self.events, "utc": when, "start": event.start, "end": event.end,
                    "signals": tags, "spans_ms": spans, "thread_fields": Thread._fields, "tick_seconds": TICK})
        for sample in window:
            self.write({"type": "sample", "turn": self.events, "monotonic": sample.at, "epoch": sample.epoch,
                        "threads": sample.threads, "pressure": sample.pressure})
        self.output.flush()

    def metrics(self):
        elapsed = time.monotonic() - self.start
        cpu = 100 * (time.process_time() - self.cpu_start) / elapsed
        rate = self.samples / elapsed
        mean_threads = self.thread_count / self.samples if self.samples else 0
        status = " (above 2% target)" if cpu >= 2 else ""
        return (f"sampler CPU {cpu:.2f}% of one core{status}, {rate:.1f} samples/s, "
                f"mean {mean_threads:.1f} threads, peak {self.peak_threads}")

    def minute(self, periodic):
        line = (f"{iso(time.time())}  {self.metrics()}, {self.events} turns so far, "
                f"{periodic['world_tick']} world_tick and {periodic['BOTPERF']} BOTPERF lines this minute")
        print(line, flush=True)
        self.write({"type": "minute", "summary": line})
        self.output.flush()

    def finish(self):
        print(self.metrics())
        print("Kind                 Turns     Thread ms")
        for kind in KINDS:
            print(f"{kind:20} {self.counts[kind]:5} {self.totals[kind] * 1000:13.1f}")
        print("A turn can count in several rows. Wait times from sampled states are estimates.")


def record(args, output):
    reader = ProcReader(Path("/proc"), args.pid)
    logs = []
    report = Report(output, args.world_tid)
    pause = NoProgress(args.threshold_ms / 1000, args.world_tid)
    history, pending, periodic = deque(), [], Counter()
    latest = leader_birth = None
    warned = set()
    next_sample = report.start
    next_summary = report.start + 60
    deadline = report.start + args.duration if args.duration else math.inf
    try:
        logs = [LogTail(path) for path in args.logs]
        try:
            schedstats = Path("/proc/sys/kernel/sched_schedstats").read_text().strip()
        except OSError:
            schedstats = None
        if schedstats == "0":
            print("Kernel scheduler statistics are disabled. Run-queue wait may be unavailable.", file=sys.stderr)
        while time.monotonic() < deadline:
            try:
                sample = reader.sample()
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
            next_sample += INTERVAL
            now = time.monotonic()
            if next_sample <= now:
                next_sample = now + INTERVAL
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
    return 0 if latest else 1


def positive(value):
    result = float(value)
    if result <= 0 or not math.isfinite(result):
        raise argparse.ArgumentTypeError("expected a finite positive number")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("pid", type=int, help="server process ID")
    parser.add_argument("logs", nargs="*", type=Path, help="active server log paths")
    parser.add_argument("--world-tid", type=int, help="world thread ID (default: PID)")
    parser.add_argument("--threshold-ms", type=positive, default=200, help="world thread CPU pause threshold (default: 200)")
    parser.add_argument("--duration", type=positive, help="sample for this many seconds (default: until stopped)")
    parser.add_argument("--output", type=Path, default=Path("slow-turns.jsonl"), help="new JSONL file")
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
