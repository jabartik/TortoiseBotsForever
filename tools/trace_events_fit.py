"""Check whether saved run events agree with the enemies in a trace."""

from bisect import bisect_left
from collections import defaultdict
from dataclasses import dataclass, replace
from urllib.parse import unquote

from run_verdict import EVENT, OLD_EVENT, WINDOW_MS, fields, load_plan_migrations, number, read_events, read_status


TOLERANCE_MS = 3000
SEARCH_SECONDS = 600


def covered(times, time):
    i = bisect_left(times, time)
    return i < len(times) and (times[i] == time or i > 0 and times[i] - times[i - 1] <= WINDOW_MS)


def alignment_error(pulls, sightings):
    previous = 0
    used = {}
    error = 0
    for time, entry in pulls:
        samples = sightings.get(entry, ())
        i = bisect_left(samples, max(previous, time - TOLERANCE_MS), lo=used.get(entry, 0))
        if i == len(samples) or samples[i] > time + TOLERANCE_MS:
            return None
        previous = samples[i]
        used[entry] = i + 1
        error += abs(previous - time)
    return error


@dataclass
class RunEvents:
    events: list
    units: dict
    map_id: int | None
    offset: int = 0

    def check(self, trace_map, frames, registry):
        if trace_map is not None and self.map_id is not None and trace_map != self.map_id:
            raise ValueError(f"other run: events map {self.map_id} differs from trace map {trace_map}")

        times = []
        sightings = defaultdict(list)
        visible = set()
        for time, mobs in frames:
            times.append(time)
            current = {mob["g"] for mob in mobs}
            # A hostile that's still visible doesn't supply a new pull time.
            for entry in {registry.get(guid, {}).get("entry") for guid in current - visible} - {None}:
                sightings[entry].append(time)
            visible = current
        pulls = [(event.t * 1000, self.units[event.seq]) for event in self.events
                 if event.kind == "pull" and event.seq in self.units]

        shift_note = f"Event pairing shift used: {self.offset} s" if self.offset else None
        most_checked = 0
        best = None
        if len(pulls) >= 2:
            for shift in (0, *range(-SEARCH_SECONDS, 0), *range(1, SEARCH_SECONDS + 1)):
                shift_ms = shift * 1000
                compared = [(time + shift_ms, entry) for time, entry in pulls if covered(times, time + shift_ms)]
                count = len(compared)
                most_checked = max(most_checked, count)
                if count < 2 or (error := alignment_error(compared, sightings)) is None:
                    continue
                if shift == 0 and count == len(pulls):
                    return shift_note
                candidate = (-count, shift != 0, error, abs(shift), shift)
                if best is None or candidate < best:
                    best = candidate

        if most_checked < 2:
            note = "Event pairing cannot tell whether this is the same run (fewer than two comparable pulls)."
            return f"{note} {shift_note}." if shift_note else note
        if best is None:
            raise ValueError("other run: no single time shift lines up the recorded pulls in order within 3 s")
        shift = best[-1]
        if shift == 0:
            return shift_note
        offset = self.offset + shift
        raise ValueError(f"events shifted by {offset} s (use --events-offset {offset})")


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
                     {seq: next(iter(entries)) for seq, entries in units.items() if len(entries) == 1}, map_id, offset)
