"""Check whether saved run events agree with the enemies in a trace."""

from bisect import bisect_left
from collections import defaultdict
from dataclasses import dataclass, replace
from urllib.parse import unquote

from run_verdict import EVENT, OLD_EVENT, WINDOW_MS, fields, load_plan_migrations, number, read_events, read_status


TOLERANCE_MS = 3000
SEARCH_SECONDS = 600
MIN_PULLS = 5


def covered(times, time):
    i = bisect_left(times, time)
    return i < len(times) and (times[i] == time or i > 0 and times[i] - times[i - 1] <= WINDOW_MS)


def alignment_score(pulls, sightings):
    max_misses = len(pulls) // 10
    states = {(0, frozenset()): (0, 0)}
    for time, entry in pulls:
        samples = sightings.get(entry, ())
        # Keep both choices because an early match can block later pulls.
        following = {state: (misses + 1, error) for state, (misses, error) in states.items()
                     if misses < max_misses}
        for (previous, used_here), (misses, error) in states.items():
            i = bisect_left(samples, max(previous + (entry in used_here), time - TOLERANCE_MS))
            if i == len(samples) or samples[i] > time + TOLERANCE_MS:
                continue
            seen = samples[i]
            state = (seen, (used_here if seen == previous else frozenset()) | {entry})
            score = (misses, error + abs(seen - time))
            following[state] = min(score, following.get(state, score))
        if not following:
            return None
        states = following
    misses, error = min(states.values())
    return len(pulls) - misses, error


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

        def comparable(shift):
            shift_ms = shift * 1000
            return [(time + shift_ms, entry) for time, entry in pulls if covered(times, time + shift_ms)]

        shift_note = f"Event pairing shift used: {self.offset} s" if self.offset else None
        aligned = comparable(0)
        if len(aligned) >= MIN_PULLS and alignment_score(aligned, sightings) is not None:
            return shift_note

        candidates = []
        if len(pulls) >= MIN_PULLS:
            for shift in range(-SEARCH_SECONDS, SEARCH_SECONDS + 1):
                if shift == 0:
                    continue
                compared = comparable(shift)
                if len(compared) >= MIN_PULLS and (score := alignment_score(compared, sightings)) is not None:
                    matches, error = score
                    candidates.append((-matches, error, abs(shift), shift))
        if candidates:
            first, last = candidates[0][-1], candidates[-1][-1]
            # A single set of sightings supports offsets across both sides of the tolerance.
            if last - first + 1 != len(candidates) or (last - first) * 1000 > 2 * TOLERANCE_MS:
                raise ValueError("other run: the recorded pulls do not identify one time shift")
            offset = self.offset + min(candidates)[-1]
            raise ValueError(f"events shifted by {offset} s (use --events-offset {offset})")
        if len(aligned) < MIN_PULLS:
            note = ("Event pairing cannot tell whether this is the same run "
                    f"(only {len(aligned)} of {len(pulls)} pulls compared).")
            return f"{note} {shift_note}." if shift_note else note
        raise ValueError("other run: no single time shift matches at least 90% of comparable pulls in order within 3 s")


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
