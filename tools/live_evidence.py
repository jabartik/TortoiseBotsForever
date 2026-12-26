"""Validate live judge evidence before evaluating gameplay."""

from dataclasses import dataclass
from hashlib import sha256
import json
from pathlib import Path
import re
from urllib.parse import unquote

from run_verdict import END_KINDS, EVENT, STATUS, fields, parse_event, read_events, sequence_gaps
from trace_score import Trace, trace_from_records, trace_records

TERMINAL = END_KINDS | {"abort"}


class EvidenceError(ValueError):
    pass


@dataclass
class CheckedTry:
    lines: list[str]
    events: list
    trace: Trace
    run: str
    hashes: tuple[bytes, bytes]
    arm: str | None
    proof: str | None


def event_batches(path):
    """Split a combined event file at capture records or run starts."""
    batch = []
    captured = started = ended = False
    data = Path(path).read_bytes()
    for line in data.splitlines(keepends=True):
        text = line.decode("utf-8")
        capture = text.startswith("capture ")
        event = parse_event(text)
        start = event and event.seq == 1 and event.kind == "start"
        if (capture and (captured or started or ended)) or (start and ended and not captured):
            yield b"".join(batch)
            batch = []
            captured = started = ended = False
        batch.append(line)
        captured |= capture
        started |= bool(start)
        ended |= bool(event and event.kind in TERMINAL)
    if batch or not data:
        yield b"".join(batch)


def capture_id(instance, start, party):
    if (type(instance) is int and instance > 0 and type(start) is int and start > 0
            and party and all(isinstance(guid, str) and guid for guid in party)):
        return f"{instance}:{start}:{','.join(sorted(party))}"
    return ""


def event_capture(lines, events, map_id, plan):
    captures = [fields(line) for line in lines if line.startswith("capture ")]
    if len(captures) > 1:
        raise EvidenceError("more than one event capture record")
    capture = captures[0] if captures else {}
    starts = [event for event in events if event.kind == "start"]
    entrance = map_id == 34 and events[0].kind == "player-entered"
    if len(starts) != int(not entrance) or not (entrance or events[0] == starts[0]):
        raise EvidenceError("event start missing or repeated")
    statuses = [fields(line[match.end():]) for line in lines if (match := STATUS.search(line))]
    plans = [unquote(row["plan"]) for row in [capture, *statuses] if "plan" in row]
    if starts:
        plans.append(starts[0].why.partition(" (")[0])
    if not plans or any(name != plan for name in plans):
        raise EvidenceError("event plan missing or wrong")
    if "map" in capture and capture["map"] != str(map_id):
        raise EvidenceError("event map differs from test")
    native_ids = {row["run"] for row in statuses if row.get("run")}
    explicit_ids = {run for line in lines if (match := EVENT.search(line))
                    if (run := fields(line[match.end():]).get("run"))}
    if capture.get("run"):
        explicit_ids.add(capture["run"])
    if len(explicit_ids) > 1 or len(native_ids) > 1:
        raise EvidenceError("event recording names more than one run")
    identity = capture_id(int(capture.get("instance", 0)), int(capture.get("start_unix", 0)),
                          capture.get("party", "").split(","))
    ids = explicit_ids or (native_ids if not identity else ())
    recorded_run = next(iter(ids), "")
    return recorded_run, identity


def checked_trace(data, map_id, plan):
    records = list(trace_records(data.decode("utf-8").splitlines()))
    if not records or not data.endswith(b"\n") or None in records:
        raise EvidenceError("trace empty or cut")
    kinds = [record.get("k") for record in records]
    if kinds[0] != "header" or kinds.count("header") != 1 or kinds[-1] != "end" or kinds.count("end") != 1:
        raise EvidenceError("trace header or end record missing or misplaced")
    header, end = records[0], records[-1]
    if header.get("schema") != "bt-trace" or header.get("scope") != "party":
        raise EvidenceError("party trace required")
    if type(header.get("map")) is not int or header["map"] != map_id:
        raise EvidenceError("trace map missing or wrong")
    if "plan" in header and header["plan"] != plan:
        raise EvidenceError("trace plan differs from test")
    trace = trace_from_records(records)
    interval = header.get("interval_ms")
    counters = end.get("counters", {})
    if (end.get("reason") in ("size_cap", "write_failed") or counters.get("dropped") or counters.get("truncated")
            or counters.get("frames", len(trace.frames)) != len(trace.frames)):
        raise EvidenceError("trace incomplete")
    frames = [record for record in records if record.get("k") == "frame"]
    if any(not isinstance(frame.get(key), list) for frame in frames for key in ("bots", "mobs")):
        raise EvidenceError("trace frame samples missing")
    stamps = [frame.get("t") for frame in frames]
    if not stamps or type(interval) is not int or interval <= 0 or any(type(t) is not int for t in stamps + [end.get("t")]):
        raise EvidenceError("trace frame times or cadence missing")
    if not 0 <= stamps[0] <= 1.5 * interval or not 0 <= end["t"] - stamps[-1] <= 1.5 * interval:
        raise EvidenceError("trace starts or ends with a frame gap")
    if any(not 0 < b - a <= 1.5 * interval for a, b in zip(stamps, stamps[1:])):
        raise EvidenceError("trace has a gap or disorder in the frames")
    ids = {record["run"] for record in records if record.get("run")}
    if ids and (not isinstance(header.get("run"), str) or ids != {header["run"]}):
        raise EvidenceError("trace recording names more than one run or lacks a header run id")
    return trace


def arm_proof(trace, path, run, arm):
    note = path.with_suffix(".arm.json")
    proofs = []
    if "arm" in trace.header or "conf" in trace.header:
        proofs.append({**trace.header, "run": trace.header.get("run") or run})
    try:
        proofs.append(json.loads(note.read_text(encoding="utf-8")))
    except FileNotFoundError:
        pass
    if not proofs:
        raise EvidenceError("arm proof missing")
    for proof in proofs:
        conf = proof.get("conf")
        if proof.get("run") != run or proof.get("arm") != arm or not isinstance(conf, str):
            raise EvidenceError("arm proof differs from the run or arm")
        if arm in ("off", "on"):
            match = re.fullmatch(r"TortoiseBots\.Run\.RestWalksToPoint\s*=\s*(0|1|true|false)", conf.strip(), re.I)
            if not match or (match[1].lower() in ("1", "true")) != (arm == "on"):
                raise EvidenceError("rest walk setting does not prove this arm")
        else:
            match = re.fullmatch(r"item 7146 count\s*=\s*(\d+)", conf.strip(), re.I)
            if not match or bool(int(match[1])) != (arm == "key-yes"):
                raise EvidenceError("key count does not prove this arm")
    return conf.strip().casefold()


def checked_tries(pairs, map_id, plan, arm=None, *, minimum=1, previous=(), offsets=None):
    """Return loaded tries, or a reason. Each event source is a path or one batch's bytes."""
    if len(pairs) < minimum:
        count = len(pairs)
        return f"{count} {'try' if count == 1 else 'tries'} supplied, {minimum} required"
    seen_runs = {attempt.run for attempt in previous}
    seen_hashes = {digest for attempt in previous for digest in attempt.hashes}
    checked = []
    offsets = offsets or {}
    for index, (source, trace_path) in enumerate(pairs, 1):
        try:
            event_data = source if isinstance(source, bytes) else Path(source).read_bytes()
            path = Path(trace_path)
            trace_data = path.read_bytes()
            hashes = (sha256(event_data).digest(), sha256(trace_data).digest())
            if seen_hashes.intersection(hashes):
                raise EvidenceError("recording content used twice")
            lines = event_data.decode("utf-8").splitlines()
            events, last, problems = read_events(lines)
            if not event_data.endswith(b"\n") or not events or events[-1].kind not in TERMINAL:
                raise EvidenceError("event recording empty or missing its end")
            if (problems or any(sequence_gaps(events, last)) or any(e.kind in TERMINAL for e in events[:-1])
                    or any(a.t > b.t for a, b in zip(events, events[1:])) or any(e.kind == "replan" for e in events)):
                raise EvidenceError("event sequence incomplete or contains a different run")
            event_run, event_id = event_capture(lines, events, map_id, plan)
            trace = checked_trace(trace_data, map_id, plan)
            trace_id = capture_id(trace.header.get("instance"), trace.header.get("start_unix"), trace.party)
            if not (event_run or event_id) or not (trace.run or trace_id):
                raise EvidenceError("run id or fallback identity missing")
            if event_run and trace.run:
                matches = event_run == trace.run and (not event_id or event_id == trace_id)
            else:
                matches = bool(event_id and event_id == trace_id)
            if not matches:
                raise EvidenceError("events and trace are from different runs")
            run = trace.run or trace_id
            if run in seen_runs:
                raise EvidenceError("recording run used twice")
            offset = offsets.get(index, 0)
            if offset < 0:
                raise EvidenceError("trace offset cannot be negative")
            if events[-1].t * 1000 + offset > trace.end["t"] + 1000:
                raise EvidenceError("trace ends before the event recording")
            proof = arm_proof(trace, path, run, arm) if arm else None
            if proof and any(attempt.arm != arm and attempt.proof == proof for attempt in previous):
                raise EvidenceError("same proof used for two arms")
        except EvidenceError as error:
            return f"try {index}: {error}"
        except (OSError, ValueError, TypeError, KeyError, AttributeError, OverflowError):
            return f"try {index}: event or trace file missing or unreadable"
        seen_runs.add(run)
        seen_hashes.update(hashes)
        checked.append(CheckedTry(lines, events, trace, run, hashes, arm, proof))
    return checked
