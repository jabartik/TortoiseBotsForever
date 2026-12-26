"""Check whether saved run events agree with the enemies in a trace."""

from bisect import bisect_left
from collections import defaultdict
from dataclasses import dataclass, replace
from urllib.parse import unquote

from run_verdict import EVENT, OLD_EVENT, WINDOW_MS, fields, load_plan_migrations, number, read_events, read_status


@dataclass
class RunEvents:
    events: list
    units: dict
    map_id: int | None

    def check(self, trace_map, frames, registry):
        if trace_map is not None and self.map_id is not None and trace_map != self.map_id:
            raise ValueError(f"other run: events map {self.map_id} differs from trace map {trace_map}")

        times = []
        sightings = defaultdict(list)
        for time, mobs in frames:
            times.append(time)
            for entry in {registry.get(mob["g"], {}).get("entry") for mob in mobs} - {None}:
                sightings[entry].append(time)
        pulls = [(event.t, self.units[event.seq]) for event in self.events
                 if event.kind == "pull" and event.seq in self.units]

        def matches(offset):
            checked = matched = 0
            for time, entry in pulls:
                time = (time + offset) * 1000
                i = bisect_left(times, time)
                if i == len(times):
                    continue
                if times[i] != time and (i == 0 or times[i] - times[i - 1] > WINDOW_MS):
                    continue
                checked += 1
                samples = sightings.get(entry, ())
                j = bisect_left(samples, time - 5000)
                matched += j < len(samples) and samples[j] <= time + 5000
            return checked, matched

        checked, matched = matches(0)
        if checked < 5:
            return f"Event pairing not provable: only {checked} recorded pulls with unit entries (need at least 5)."
        if matched * 5 >= checked * 4:
            return None

        first = last = None
        for offset in range(-600, 601):
            count, hits = matches(offset)
            if count < 5 or hits * 10 < count * 9:
                continue
            if first is None:
                first = offset
            elif offset != last + 1 or offset - first > 2:
                break
            last = offset
        else:
            if first is not None:
                shift = (first + last) // 2
                raise ValueError(f"events shifted by {shift} s (add --events-offset {shift})")
        raise ValueError(f"other run: only {matched} of {checked} recorded pulls match the trace")


def load_events(path, offset):
    lines = path.read_text(encoding="utf-8").splitlines()
    events, _, problems = read_events(lines)
    if problems:
        raise ValueError("run event file is damaged")

    units = defaultdict(set)
    map_id = None
    # The event reader keeps the timing and description but omits the unit field.
    for line in lines:
        if match := EVENT.search(line):
            row = fields(line[match.end():])
            seq, kind = number(row, "seq"), row.get("kind")
        elif match := OLD_EVENT.search(line):
            row = fields(line[match.end():].partition(" why=")[0])
            seq, kind = int(match[1]), match[3]
        else:
            if line.startswith("capture "):
                map_id = number(fields(line), "map", map_id)
            continue
        if kind == "pull" and (entry := number(row, "unit")):
            units[seq].add(entry)
        if kind == "start":
            map_id = number(row, "map", map_id)
    if map_id is None:
        start = next((event.why.partition(" (")[0] for event in events if event.kind == "start"), "")
        plan = start or unquote(read_status(lines).get("plan", ""))
        if plan:
            try:
                _, map_id, _, _ = load_plan_migrations(plan)
            except SystemExit:
                pass

    return RunEvents([replace(event, t=event.t + offset) for event in events],
                     {seq: next(iter(entries)) for seq, entries in units.items() if len(entries) == 1}, map_id)
