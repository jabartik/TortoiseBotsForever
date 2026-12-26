#!/usr/bin/env python3
"""Check the saved evidence for one full dungeon run."""

import argparse
from bisect import bisect_right
from collections import defaultdict, deque
from dataclasses import dataclass
import gzip
import json
import math
from pathlib import Path
import re
import sys
from urllib.parse import unquote

if __name__ == "__main__":
    sys.dont_write_bytecode = True

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "forever" / "tools"))
from plan_scout import load_plan_migrations


EVENT = re.compile(r"\bevent\s+(?=seq=)")
OLD_EVENT = re.compile(r"(?:^|\s)#(\d+)\s+t=(\d+)\s+([\w-]+)\b")
STATUS = re.compile(r"\brun\s+(?=lead=)")
END = re.compile(r"\brun-end\s+")
HELP = {"bring", "member-floor-rescue", "door-walked-through", "self-recover", "help", "wipe-return", "move-skip"}
END_KINDS = {"stop", "until", "done"}
RIDE_KINDS = {"ride", "lift", "move_hop_exact"}
OPTIONAL_BOSS = 4096  # kPlanFlagSkipUnreachable
OPTIONAL_SUMMON = re.compile(r"\bcannot be summoned here\b.*\bthe run\b.*\bgoes on\.?$")
WINDOW_MS = 1500
LIMIT = 3


@dataclass(frozen=True)
class Event:
    seq: int
    t: int
    kind: str
    step: int | None
    why: str

    def place(self, reason=None):
        return place(self.t, self.step, reason or (f"{self.kind}: {self.why}" if self.why else self.kind))


def fields(line):
    return dict(re.findall(r"(?:^|\s)(\w+)=([^\s]*)", line))


def number(record, key, default=None):
    value = record.get(key, "")
    return int(value) if re.fullmatch(r"[0-9]+", value) else default


def parse_event(line):
    match = EVENT.search(line)
    if match:
        row = fields(line[match.end():])
        seq, t, kind = number(row, "seq"), number(row, "t"), row.get("kind")
        why = row.get("why", "")
    else:
        match = OLD_EVENT.search(line)
        if not match:
            return None
        seq, t, kind = int(match[1]), int(match[2]), match[3]
        tail = line[match.end():]
        head, _, why = tail.partition(" why=")
        row = fields(head)
        why = re.sub(r"\s+#\S+$", "", why.rstrip())
    if seq and t is not None and kind:
        return Event(seq, t, kind, number(row, "step"), unquote(why))
    return None


def read_status(lines):
    status = {}
    for line in lines:
        match = STATUS.search(line)
        if match:
            status = fields(line[match.end():])
    return status


def place(t, step, reason):
    return {"t": t, "step": step, "reason": " ".join(reason.split())}


def read_events(lines):
    by_seq, problems = {}, []
    last = 0
    for line in lines:
        event = parse_event(line)
        if event:
            previous = by_seq.setdefault(event.seq, event)
            same_place = (previous.t, previous.kind, previous.step) == (event.t, event.kind, event.step)
            if not same_place or not (previous.why.startswith(event.why) or event.why.startswith(previous.why)):
                problems.append(event.place(f"conflicting readings of seq {event.seq}"))
            elif len(event.why) > len(previous.why):
                by_seq[event.seq] = event
        match = END.search(line)
        if match:
            last = max(last, number(fields(line[match.end():]), "last", 0))
    return [by_seq[seq] for seq in sorted(by_seq)], last, problems


def sequence_gaps(events, last):
    expected = 1
    for event in events:
        if event.seq > expected:
            yield event.place(f"missing seq {expected} through {event.seq - 1}")
        expected = event.seq + 1
    if expected <= last:
        yield place(None, None, f"missing seq {expected} through {last}")


def rule(number, name, failures=(), missing=(), notes=()):
    verdict = "FAIL" if failures else "NOT SEEN" if missing else "PASS"
    places = sorted(failures or missing, key=lambda entry: entry["t"] if entry["t"] is not None else math.inf)
    return {"number": number, "name": name, "verdict": verdict, "places": (places + list(notes))[:LIMIT]}


def until_stop(why):
    return why.lower().startswith(("stopped before step ", "until "))


def completion(start, end, status, gaps):
    failures, missing = [], list(gaps)
    if start is None or start.step is None:
        missing.append(place(None, None, "start step missing"))
    elif start.step != 0:
        failures.append(start.place("started after step 0"))
    ended_early = end is not None and (end.kind != "done" or until_stop(end.why))
    if end is None:
        missing.append(place(None, None, "end event missing"))
    elif ended_early:
        failures.append(end.place())
    state, step, steps = status.get("state"), number(status, "step"), number(status, "steps")
    note = unquote(status.get("note", ""))
    short = state == "done" and step is not None and steps is not None and step < steps
    if not ended_early and (state == "stopped" or short or until_stop(note)):
        failures.append(place(number(status, "elapsed"), step, note if until_stop(note) else "ended before plan end"))
    return rule(1, "start and finish", failures, missing)


def incidents(events, status, gaps, final_status):
    wipes_pauses = [event.place() for event in events if event.kind in {"wipe", "pause"}]
    helps = [event.place() for event in events if event.kind in HELP]
    observed = {event.kind for event in events}
    for key, kind, places in (("wipes", "wipe", wipes_pauses), ("pauses", "pause", wipes_pauses),
                              ("skips", "move-skip", helps), ("door_walked_through", "door-walked-through", helps)):
        count = number(status, key, 0)
        if count and kind not in observed:
            places.append(place(number(status, "elapsed"), number(status, "step"), f"{key}={count}"))
    missing_help = list(gaps)
    if not final_status or ("skips" in status and number(status, "skips") is None):
        missing_help.append(place(None, None, "final status needed for skips"))
    return (rule(2, "wipes and pauses", wipes_pauses, gaps), rule(3, "help and skips", helps, missing_help))


def bosses(rows, status, final_status):
    if not final_status or "boss" not in status:
        return rule(4, "bosses", missing=[place(None, None, "final boss status missing")])
    if rows is None:
        return rule(4, "bosses", missing=[place(None, None, "shipped plan unavailable")])
    states = dict(re.findall(r"(?:^|;)(\d+):(alive|dead)(?=;|$)", status["boss"]))
    required, optional = {}, {}
    for step, row in enumerate(rows):
        if row["kind"] == "boss" and row["entry"]:
            # The unavailable summon is waived by the route's comment, without a step flag.
            waived = (row.get("flags") or 0) & OPTIONAL_BOSS or OPTIONAL_SUMMON.search(row.get("comment") or "")
            entries = optional if waived else required
            entries.setdefault(str(row["entry"]), step)
    t = number(status, "elapsed")
    failures = [place(t, step, f"boss {entry} {states.get(entry, 'unread')}")
                for entry, step in required.items() if states.get(entry) != "dead"]
    notes = [place(t, step, f"optional boss {entry} {states.get(entry, 'unread')}")
             for entry, step in optional.items() if entry not in required]
    return rule(4, "bosses", failures, notes=notes)


def trace_frames(paths):
    frames, names, problems, run_ids = defaultdict(dict), {}, [], set()
    for path in paths:
        opener = gzip.open if path.suffix == ".gz" else open
        try:
            with opener(path, "rt", encoding="utf-8") as handle:
                for line in handle:
                    if not line.strip():
                        continue
                    record = json.loads(line)
                    kind = record.get("k")
                    if record.get("run"):
                        run_ids.add(record["run"])
                    if kind == "party" and record.get("name"):
                        names[record["g"]] = record["name"]
                    elif kind == "frame":
                        t = record["t"]
                        if type(t) is not int or t < 0 or not isinstance(record["bots"], list):
                            raise ValueError("bad frame")
                        samples = frames[t]
                        for bot in record["bots"]:
                            position = None
                            if bot["al"] in (True, 1):
                                position = tuple(float(bot[axis]) for axis in ("x", "y", "z"))
                                if not all(map(math.isfinite, position)):
                                    raise ValueError("bad position")
                            guid = bot["g"]
                            if samples.setdefault(guid, position) != position:
                                problems.append(place(t / 1000, None, "conflicting bot samples"))
                    elif kind == "end":
                        counters = record.get("counters", {})
                        if counters.get("dropped") or counters.get("truncated"):
                            problems.append(place(record["t"] / 1000, None, "trace dropped records or was cut short"))
                    elif kind == "header" and record.get("scope") == "bot":
                        problems.append(place(None, None, "trace covers only one bot"))
        except (OSError, EOFError, ValueError, AttributeError, TypeError, KeyError, OverflowError):
            problems.append(place(None, None, "trace file missing or unreadable"))
    if len(run_ids) > 1:
        problems.append(place(None, None, "trace files have different run IDs"))
        frames.clear()
    return frames, names, problems


def movement(events, rows, paths, secs, gaps):
    frames, names, missing = trace_frames(paths)
    if not frames:
        return rule(5, "jumps", missing=missing or [place(None, None, "trace frames missing")])
    times = sorted(frames)
    if secs is None or times[0] > WINDOW_MS or times[-1] + WINDOW_MS < secs * 1000:
        missing.append(place(None, None, "trace does not cover the run"))

    transitions = [(event.t * 1000, event.step) for event in events
                   if event.kind in {"start", "step"} and event.step is not None
                   and not event.why.startswith("not-cleared:")]
    transitions.sort(key=lambda transition: transition[0])
    step_times = [t for t, _ in transitions]
    rides = defaultdict(list)
    for event in events:
        if event.kind == "ride-place":
            rides[event.step].append(event)

    failures, explained, history = [], [], {}
    compared = False
    previous_time = times[0]
    for t in times:
        if secs is not None and t >= (secs + 1) * 1000:
            break
        step_index = bisect_right(step_times, t) - 1
        step = transitions[step_index][1] if step_index >= 0 else None
        if t - previous_time > WINDOW_MS:
            missing.append(place(t / 1000, step, "gap between trace frames exceeds 1.5 s"))
        previous_time = t
        living = {guid: pos for guid, pos in frames[t].items() if pos is not None}
        history = {guid: history.get(guid, deque()) for guid in living}
        for guid, (x, y, z) in living.items():
            samples = history[guid]
            while samples and t - samples[0][0] > WINDOW_MS:
                samples.popleft()
            compared |= bool(samples)
            for earlier, (old_x, old_y, old_z) in samples:
                flat, up = math.hypot(x - old_x, y - old_y), z - old_z
                if flat <= 12 and up <= 6:
                    continue
                reason = f"jump {flat:.1f} yd flat, {up:+.1f} yd up in {(t - earlier) / 1000:g} s"
                jump_step = step
                authored = rows[step]["kind"] if rows is not None and step is not None and step < len(rows) else ""
                # A landing can advance the step before the first frame at the new position.
                crossed_step = step_index > 0 and bisect_right(step_times, samples[-1][0]) == step_index
                if rows and step is not None and 0 < step <= len(rows) and crossed_step:
                    previous_step = transitions[step_index - 1][1]
                    if previous_step == step - 1 and rows[previous_step]["kind"] in RIDE_KINDS:
                        jump_step, authored = previous_step, rows[previous_step]["kind"]
                name = names.get(guid)
                on_ride = name and any(earlier // 1000 <= event.t <= t // 1000 and event.why.startswith(name + " from ")
                                       for event in rides[jump_step])
                if authored in RIDE_KINDS or on_ride:
                    explained.append(place(t / 1000, jump_step, f"{reason}, explained by {'ride' if on_ride else authored}"))
                elif not authored or gaps:
                    missing.append(place(t / 1000, step, f"{reason}, step explanation unavailable"))
                else:
                    failures.append(place(t / 1000, step, reason))
                samples.clear()
                break
            samples.append((t, (x, y, z)))
    if not compared:
        missing.append(place(None, None, "no comparable living bot samples"))
    return rule(5, "jumps", failures, missing, explained)


def evaluate(lines, status, paths, requested_plan):
    events, last, gaps = read_events(lines)
    start = next((event for event in events if event.kind == "start"), None)
    end = next((event for event in reversed(events) if event.kind in END_KINDS), None)
    start_plan = start.why.partition(" (")[0] if start else ""
    plan = requested_plan or status.get("plan") or start_plan
    plan = plan if re.fullmatch(r"[a-zA-Z0-9_-]+", plan) else None
    if plan and status.get("plan", plan) != plan:
        status = {}
    status_seq = number(status, "ev")
    gaps.extend(sequence_gaps(events, max(last, status_seq or 0)))
    if start is None or end is None:
        gaps.append(place(None, None, "run start or end missing"))
    final_status = bool(status) and status.get("state") in (None, "done", "stopped")
    if end and status_seq is not None and status_seq < end.seq:
        final_status = False
    rows = None
    if plan:
        try:
            _, _, steps, _ = load_plan_migrations(plan)
            rows = [steps[key] for key in sorted(steps)]
        except SystemExit:
            if not requested_plan and not status.get("plan"):
                plan = None
    secs = end.t if end else number(status, "elapsed")
    deaths = sum(event.kind == "death" for event in events)
    deaths = max(deaths, number(status, "member_deaths", number(status, "deaths", 0)))
    rules = [
        completion(start, end, status if final_status else {}, gaps),
        *incidents(events, status, gaps, final_status),
        bosses(rows, status, final_status),
        movement(events, rows, paths, secs, gaps),
    ]
    states = {entry["verdict"] for entry in rules}
    verdict = "FAIL" if "FAIL" in states else "INCOMPLETE" if "NOT SEEN" in states else "PASS"
    return {"verdict": verdict, "plan": plan, "steps": number(status, "steps", len(rows) if rows is not None else None),
            "deaths": deaths, "secs": secs, "rules": rules}


def display(value):
    if value is None:
        return "-"
    return f"{value:.3f}".rstrip("0").rstrip(".") if isinstance(value, float) else str(value)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("events", type=Path)
    parser.add_argument("--status", type=Path)
    parser.add_argument("--trace", type=Path, action="append", default=[])
    parser.add_argument("--plan")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)
    try:
        lines = args.events.read_text(encoding="utf-8").splitlines()
    except (OSError, UnicodeError):
        lines = []
    if args.status:
        try:
            status = read_status(args.status.read_text(encoding="utf-8").splitlines())
        except (OSError, UnicodeError):
            status = {}
    else:
        status = read_status(lines)
    report = evaluate(lines, status, args.trace, args.plan)
    if args.json:
        print(json.dumps(report))
    else:
        for result in report["rules"]:
            places = [f"t={display(p['t'])} step={display(p['step'])} reason={p['reason']}" for p in result["places"]]
            print(" | ".join([f"{result['number']} {result['verdict']} {result['name']}", *places]))
        summary = " ".join(f"{key}={display(report[key])}" for key in ("plan", "steps", "deaths", "secs"))
        print(f"RUN-VERDICT {report['verdict']} {summary}")
    return {"PASS": 0, "FAIL": 1, "INCOMPLETE": 3}[report["verdict"]]


if __name__ == "__main__":
    sys.exit(main())
