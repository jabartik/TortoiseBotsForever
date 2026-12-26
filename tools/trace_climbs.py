#!/usr/bin/env python3
"""List steep climbs and drops in saved bot traces."""

import argparse
from bisect import bisect_right
from collections import defaultdict
from dataclasses import dataclass, field
from hashlib import sha256
import json
import math
from pathlib import Path
import re
import sys

if __name__ == "__main__":
    sys.dont_write_bytecode = True

from run_verdict import WINDOW_MS, read_events
from trace_score import load_trace


CROSSING = re.compile(r"\b(?:ride|lift|portal|move-skip)\b", re.IGNORECASE)
NO_EVENTS = "Ride, lift, portal and move-skip steps were not removed. Supply --events to filter them."


def event_steps(events):
    transitions = sorted((event for event in events if event.kind in {"start", "step"} and event.step is not None
                          and not event.why.startswith("not-cleared:")), key=lambda event: event.t)
    times = [event.t * 1000 for event in transitions]

    def step_at(time):
        index = bisect_right(times, time) - 1
        return transitions[index].step if index >= 0 else None

    excluded = set()
    previous = None
    for event in transitions:
        if CROSSING.search(event.why):
            # A step transition normally carries the reason the previous step ended.
            excluded.add(previous if event.kind == "step" and previous is not None else event.step)
        previous = event.step
    for event in events:
        if event.kind not in {"start", "step"} and (CROSSING.search(event.kind) or CROSSING.search(event.why)):
            step = event.step if event.step is not None else step_at(event.t * 1000)
            if step is not None:
                excluded.add(step)
    return step_at, excluded


@dataclass
class Slope:
    start: tuple
    end: tuple
    flat: float = 0.0
    steps: set = field(default_factory=set)

    @property
    def rise(self):
        return self.end[2] - self.start[2]


def slopes(frames, step_at, excluded):
    previous, active = {}, {}
    previous_time, previous_step = 0, None
    for frame in frames:
        time = frame["t"]
        if type(time) is not int or time < 0:
            raise ValueError("invalid frame time")
        step = step_at(time)
        current = {}
        for bot in frame["bots"]:
            if bot["al"] and not bot.get("ghost"):
                position = tuple(float(bot[axis]) for axis in ("x", "y", "z"))
                if not all(map(math.isfinite, position)):
                    raise ValueError("invalid position")
                current[bot["g"]] = position

        continued = {}
        gap = time - previous_time
        steps = {previous_step, step} - {None}
        if 0 < gap <= WINDOW_MS and not (steps & excluded):
            for guid, end in current.items():
                start = previous.get(guid)
                if start is None or end[2] == start[2]:
                    continue
                flat = math.hypot(end[0] - start[0], end[1] - start[1])
                if flat * 1000 > 14 * gap:
                    continue
                run = active.get(guid)
                if run is not None and (run.rise > 0) == (end[2] > start[2]):
                    del active[guid]
                else:
                    run = Slope(start, end)
                run.end = end
                run.flat += flat
                run.steps.update(steps)
                continued[guid] = run
        yield from active.items()
        previous, active = current, continued
        previous_time, previous_step = time, step
    yield from active.items()


def load_run(path, seen):
    digest = sha256()
    has_content = False
    with path.open("rb") as handle:
        while chunk := handle.read(65536):
            digest.update(chunk)
            has_content = has_content or bool(chunk.strip())
    if not has_content:
        raise ValueError("empty trace")
    key = digest.digest()
    if key in seen:
        raise ValueError("duplicate trace content")
    seen.add(key)

    trace = load_trace(path)
    if trace.bad_lines:
        raise ValueError("cut or malformed trace record")
    if not trace.frames:
        raise ValueError("trace has no frames")
    if not trace.complete:
        raise ValueError("cut trace (missing end record)")
    counters = trace.end.get("counters", {})
    if counters.get("truncated") or counters.get("dropped") or trace.end.get("reason") == "size_cap":
        raise ValueError("cut trace (end record reports missing data)")
    if type(trace.header.get("map")) is not int:
        raise ValueError("trace map missing or invalid")
    return trace


def collect_places(trace, step_at, excluded, groups):
    map_id = trace.header["map"]
    for guid, run in slopes(trace.frames, step_at, excluded):
        height = abs(run.rise)
        climb = run.rise > 0
        if height < (2.5 if climb else 4) or height <= 1.5 * run.flat:
            continue
        kind = "CLIMB" if climb else "DROP"
        places = groups[map_id, kind]
        for place in places:
            if math.dist(place["start"], run.start) <= 5 and math.dist(place["end"], run.end) <= 5:
                break
        else:
            place = {"kind": kind, "map": map_id, "start": run.start, "end": run.end, "height": height,
                     "slope": height / run.flat if run.flat else None, "count": 0, "roles": set(), "steps": set()}
            places.append(place)
        place["count"] += 1
        role = trace.party.get(guid, {}).get("role")
        place["roles"].add(role if role in ("tank", "heal", "dps") else "unknown")
        place["steps"].update(run.steps)


def point_text(point):
    return "(" + ", ".join(f"{axis:.1f}" for axis in point) + ")"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("traces", nargs="+", metavar="TRACE", type=Path)
    parser.add_argument("--events", metavar="FILE", type=Path, help="saved run events aligned to trace time zero")
    parser.add_argument("--json", action="store_true", help="write a JSON report")
    args = parser.parse_args(argv)

    events = []
    if args.events is not None:
        try:
            events, _, _ = read_events(args.events.read_text(encoding="utf-8").splitlines())
        except (OSError, UnicodeError) as error:
            print(f"{args.events}: cannot read events ({error})", file=sys.stderr)
            return 2
    step_at, excluded = event_steps(events)
    seen, groups = set(), defaultdict(list)
    for path in args.traces:
        try:
            trace = load_run(path, seen)
            collect_places(trace, step_at, excluded, groups)
        except (OSError, ValueError, KeyError, TypeError, AttributeError, OverflowError) as error:
            print(f"{path}: {error}", file=sys.stderr)
            return 2

    places = [place for key in sorted(groups) for place in groups[key]]
    for place in places:
        place["roles"] = sorted(place["roles"])
        place["steps"] = sorted(place["steps"])
    notes = [NO_EVENTS] if args.events is None else []
    if args.json:
        print(json.dumps({"places": places, "notes": notes}))
    else:
        for note in notes:
            print(note, file=sys.stderr)
        for place in places:
            slope = place["slope"]
            slope_text = "vertical" if slope is None else f"{slope:.2f}"
            roles = ",".join(place["roles"])
            steps = ",".join(map(str, place["steps"])) or "-"
            print(f"{place['kind']} map={place['map']} {point_text(place['start'])} -> {point_text(place['end'])} "
                  f"height={place['height']:.1f} yd slope={slope_text} count={place['count']} roles={roles} steps={steps}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
