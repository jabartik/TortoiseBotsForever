#!/usr/bin/env python3
"""Check short dungeon tries for patrols that a pull row left alive.

Use --plan PLAN --row ROW:SPAWN[,SPAWN] (repeat for each zero-based row),
--events TAG.ev --traces TAG-1.jsonl ... TAG-5.jsonl. Supply event batches
in try order, each beginning at its start event. --trial REF:PATH overlays
the local Git trial SQL for new rows. --tries defaults to five.

Trace GUIDs are runtime keys. When console events lack an explicit link,
pass --guid TRY:SPAWN:TRACE_GUID for each independently verified link.
Try numbers start at 1. --offset TRY:MS is the trace timestamp at run start
(default 0). A console second covers 1000 ms. Samples in the same second
as a row change cannot establish the encounter row. Wait is wall time from
row entry to combat or, if there was no combat there, to clear. Distances
are horizontal, from the clear note or a live sample in the clear second.
A later encounter is evidence of a survivor in a fresh try with no respawn.
A sample in the clear second gives an estimate. An absent sample is unknown. PASS needs proof of combat and death at the
row in every try. Exit 1 for FAIL, 3 for missing evidence, otherwise 0.

Use --check-points REF:PATH [REF:PATH ...] to compare trial walk, stand and
rest points with the same map's mesh probes and recorded routes. Local SQL
paths work too. The plan name comes from reach-PLAN.sql or --plan. Exit 1
if any point is unconfirmed. This check does not test the way to the point.
"""

import argparse
from bisect import bisect_right
from collections import defaultdict
from difflib import SequenceMatcher
import math
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from run_verdict import parse_event, read_events, sequence_gaps
from trace_score import load_trace
from plan_scout import MOVE_KINDS, STAND_POINT_KINDS, load_plan_migrations
from test_plan_rows_forever import apply_migration

POINT_KINDS = {*MOVE_KINDS, *STAND_POINT_KINDS, "stand", "walk"}
GUID = r"0x[0-9a-f]+"
SPAWN_GUID = re.compile(rf"\bspawn (\d+) ({GUID})\b|\b({GUID}) spawn (\d+)\b|\bspawn=(\d+) entry=\d+ guid=({GUID})\b")
DEAD = re.compile(rf"\b\d+ ({GUID}) dead\b")
DISTANCE = re.compile(r"(\d+(?:\.\d+)?) yd from the row")
ALIVE = re.compile(r"\d+ own spawns? its fight never engaged|\d+ alive \(")
DROPPED = re.compile(r"did not hold: (?:unreachable|left by the re-pulls|not attackable)\b")


def xyz(row):
    return tuple(float(row[axis]) for axis in "xyz")


def trial_rows(plan, source, steps, units):
    path = Path(source)
    if path.is_file():
        sql = path.read_text(encoding="utf-8")
    else:
        ref, sep, file = source.partition(":")
        if not sep:
            raise ValueError("trial SQL is missing")
        sql = subprocess.check_output(["git", "show", f"{ref}:{file}"], cwd=ROOT, text=True)
    return apply_migration(steps, units, sql, plan, source)[0]


def known_point(point, points):
    return any(math.dist(point[:2], other[:2]) + (other[3] if len(other) == 4 else 0) <= 1.5
               and abs(point[2] - other[2]) <= 3 for other in points)


def recorded_points(map_id):
    data = ROOT / "forever" / "data"
    for path in sorted(data.glob("*.tsv")):
        mesh = path.name.endswith("-mesh-points.tsv")
        if not (mesh or path.name.endswith("-hops.tsv") or path.name == "wc-route-forevercore.tsv"):
            continue
        with path.open(encoding="utf-8") as handle:
            if not re.search(rf"\bmap {map_id}\b", next(handle, ""), re.I):
                continue
            for line in handle:
                if line.startswith("#") or not line.strip():
                    continue
                cols = line.rstrip("\n").split("\t")
                if mesh:
                    x, y, z, distance, mesh_z = map(float, cols[3:8])
                    # The probe stores its height but only the length of the horizontal offset.
                    planar_offset = math.sqrt(max(0, (distance + 0.005) ** 2 - (mesh_z - z) ** 2))
                    yield x, y, mesh_z, planar_offset
                elif path.name == "wc-route-forevercore.tsv":
                    yield tuple(map(float, cols[5:8]))
                elif not mesh and cols[2] == "complete":
                    yield from (tuple(map(float, corner.split(","))) for corner in cols[5].split())


def changed_points(shipped, trial):
    def points(rows):
        return [(key, (row["kind"], xyz(row))) for key, row in sorted(rows.items()) if row["kind"] in POINT_KINDS]

    before, after = points(shipped), points(trial)
    old_points = [(leg, value) for (leg, _), value in before]
    new_points = [(leg, value) for (leg, _), value in after]
    matcher = SequenceMatcher(None, old_points, new_points, autojunk=False)
    for operation, _, _, first, end in matcher.get_opcodes():
        if operation != "equal":
            yield from after[first:end]


def check_points(sources, plan_name):
    failed = False
    for source in sources:
        plan = plan_name or Path(source.rsplit(":", 1)[-1]).stem.removeprefix("reach-")
        _, map_id, steps, units = load_plan_migrations(plan)
        trial = trial_rows(plan, source, steps, units)
        points = list(recorded_points(map_id))
        print(source)
        changes = list(changed_points(steps, trial))
        if not changes:
            print("  no new stand, rest or walk points")
        for (leg, seq), (kind, point) in changes:
            known = known_point(point, points)
            failed |= not known
            print(f"  {leg}/{seq} {kind} {point}: {'recorded point nearby' if known else 'not known to be walkable'}")
    return int(failed)


def event_batches(paths):
    batches = []
    for path in paths:
        try:
            lines = path.read_text(encoding="utf-8").splitlines()
        except OSError:
            batches.append([])
            continue
        batch, advanced = [], False
        for line in lines:
            event = parse_event(line)
            if event and event.kind == "start" and advanced:
                batches.append(batch)
                batch, advanced = [], False
            batch.append(line)
            advanced |= bool(event and event.seq > 1)
        batches.append(batch)
    return batches


def step_windows(events):
    entries, exits = {}, {}
    current = None
    for event in events:
        if event.kind == "start":
            current = event.step
            entries[current] = event
        elif event.kind == "step" and current is not None and event.step is not None and event.step > current:
            if event.step == current + 1:
                exits[current] = event
            current = event.step
            entries[current] = event
        elif event.kind in ("done", "stop") and current is not None:
            if event.step is None and event.kind == "done":
                exits[current] = event
            break
    return entries, exits


def guid_links(events, explicit):
    links = defaultdict(set)
    for spawn, guid in explicit.items():
        links[spawn].add(guid)
    for event in events:
        for spawn, first, second, following, keyed, key_guid in SPAWN_GUID.findall(event.why.lower()):
            links[int(spawn or following or keyed)].add(first or second or key_guid)
    return {spawn: next(iter(keys)) for spawn, keys in links.items() if len(keys) == 1}


def clear_state(note, spawn, guid):
    alive, yards = False, None
    for fragment in note.split(";"):
        match = re.search(rf"\bspawn {spawn}\b(.*)", fragment)
        if match and (ALIVE.search(fragment) or DROPPED.match(match[1].strip())):
            alive = True
            if distance := DISTANCE.match(match[1].strip()):
                yards = float(distance[1])
        if not guid:
            continue
        if match := re.search(rf"\b{guid} (?:alive )?(\d+(?:\.\d+)?) yd from the (?:centre|pull)", fragment):
            alive, yards = True, float(match[1])
        elif re.search(rf"\b{guid} did not come within", fragment):
            alive = True
        elif "its fight record left alive:" in fragment and re.search(rf"\b{guid} \d+%", fragment):
            alive = True
    return alive, yards


def spawn_result(step, spawn, point, entries, exits, events, trace, guid, offset):
    entered, left = entries.get(step), exits.get(step)
    if entered is None:
        return "NOT SEEN", "row not reached"
    cleared = bool(left and (left.why.startswith("pack cleared") or
                             left.why.startswith("pack not cleared: left patroller") or
                             left.why.startswith("pack skipped, not cleared")))
    current_before = left.t if left else math.inf
    note = left.why.lower() if cleared else ""
    alive_at_clear, yards = clear_state(note, spawn, guid)

    encounter = None
    if trace and guid:
        transitions = sorted((event.t, index) for index, event in entries.items() if index is not None)
        for frame in trace.frames:
            elapsed = (frame.get("t", 0) - offset) / 1000
            if elapsed >= events[-1].t + 1:
                break
            index = bisect_right(transitions, (elapsed, math.inf)) - 1
            for mob in frame.get("mobs", ()):
                if mob.get("g", "").lower() != guid:
                    continue
                if cleared and current_before <= elapsed < current_before + 1 and yards is None:
                    yards = math.dist(point[:2], xyz(mob)[:2])
                if not mob.get("cb") or mob.get("hp", 0) <= 0 or index < 0:
                    continue
                at, row = transitions[index]
                if elapsed < at + (entries[row].kind != "start"):
                    continue
                if encounter is None:
                    encounter = row, elapsed

    dead_here = any(event.kind == "fight-end" and event.seq >= entered.seq
                    and (event.step == step and (left is None or event.seq < left.seq)
                         or left and event.step == left.step and event.t == left.t)
                    and guid in DEAD.findall(event.why.lower()) for event in events)
    how = "never"
    waited = current_before - entered.t if left else None
    if encounter and encounter[0] == step:
        how = "met here"
        waited = encounter[1] - entered.t
    elif encounter:
        how = f"came later at row {encounter[0]}" if encounter[0] > step else f"met earlier at row {encounter[0]}"
    if encounter and encounter[0] > step and not dead_here:
        alive_at_clear = True
    verdict = ("FAIL" if cleared and alive_at_clear else
               "PASS" if cleared and how == "met here" and dead_here else "NOT SEEN")
    wait_text = "?" if waited is None else f"{waited:g}s"
    yards_text = "?" if yards is None else f"{yards:.1f}yd"
    return verdict, f"{how} wait={wait_text} clear={yards_text}"


def judge(args, map_id, steps, rows, mappings, offsets):
    batches = event_batches(args.events)
    results = defaultdict(list)
    for index in range(max(args.tries, len(batches), len(args.traces))):
        events, last, problems = read_events(batches[index] if index < len(batches) else [])
        entries, exits = step_windows(events)
        clean = (not problems and not any(sequence_gaps(events, last))
                 and sum(event.kind == "start" for event in events) == 1
                 and events[0].why.partition(" (")[0] == args.plan
                 and events[-1].kind in ("done", "stop"))
        trace = None
        try:
            trace = load_trace(args.traces[index])
        except (IndexError, OSError, ValueError, TypeError):
            pass
        if trace and (trace.header.get("map") != map_id or trace.header.get("scope") != "party"):
            trace = None
        trace_clean = (trace and trace.complete and trace.frames and not trace.bad_lines and
                       not any(trace.end.get("counters", {}).get(key) for key in ("dropped", "truncated")))
        links = guid_links(events, mappings[index + 1])
        for step, spawns in rows.items():
            for spawn in sorted(spawns):
                verdict, detail = spawn_result(step, spawn, xyz(steps[step]), entries, exits, events,
                                               trace, links.get(spawn), offsets.get(index + 1, 0))
                if (not trace_clean or not clean) and verdict == "PASS":
                    verdict = "NOT SEEN"
                results[step].append(verdict)
                print(f"try {index + 1} row {step} spawn {spawn}: {detail} ({verdict})")
    boxes = []
    for step, results_for_row in rows.items():
        statuses = results[step]
        met = statuses.count("PASS")
        need = args.tries * len(results_for_row)
        verdict = "FAIL" if "FAIL" in statuses else "PASS" if met == need == len(statuses) else "NOT SEEN"
        boxes.append(verdict)
        print(f"BOX row-{step} {verdict} {met}/{len(statuses)} spawn-tries met {need}/{need} required")
    return 1 if "FAIL" in boxes else 3 if "NOT SEEN" in boxes else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--plan")
    parser.add_argument("--trial")
    parser.add_argument("--row", action="append", default=[])
    parser.add_argument("--events", type=Path, nargs="+")
    parser.add_argument("--traces", type=Path, nargs="+", default=[])
    parser.add_argument("--tries", type=int, default=5)
    parser.add_argument("--guid", action="append", default=[])
    parser.add_argument("--offset", action="append", default=[])
    parser.add_argument("--check-points", nargs="+")
    args = parser.parse_args(argv)
    try:
        if args.check_points:
            return check_points(args.check_points, args.plan)
        if not (args.plan and args.row and args.events and args.tries > 0):
            parser.error("use --check-points or give --plan, --row, --events and a positive try count")
        _, map_id, steps, units = load_plan_migrations(args.plan)
        if args.trial:
            steps = trial_rows(args.plan, args.trial, steps, units)
        ordered = [steps[key] for key in sorted(steps)]
        rows, mappings, offsets = defaultdict(set), defaultdict(dict), {}
        for item in args.row:
            step, spawns = item.split(":")
            index = int(step)
            if not 0 <= index < len(ordered) or ordered[index]["kind"] != "pull":
                raise ValueError(f"row {step} is not a pull row")
            rows[index].update(map(int, spawns.split(",")))
        for item in args.guid:
            tries, spawn, guid = item.lower().split(":")
            if not re.fullmatch(GUID, guid):
                raise ValueError("expected --guid TRY:SPAWN:TRACE_GUID")
            mappings[int(tries)][int(spawn)] = guid
        for item in args.offset:
            tries, offset = item.split(":")
            offsets[int(tries)] = int(offset)
        return judge(args, map_id, ordered, rows, mappings, offsets)
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    sys.exit(main())
