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

Use --check-config CONFIG [CONFIG ...] --row ROW:SPAWN[,SPAWN] before
setting up a patrol try. Repeat --row as needed and use --trial for a batch
that shares a trial overlay. The check uses local files and exits 1 for a fault.
"""

import argparse
from bisect import bisect_right
from collections import defaultdict
from difflib import SequenceMatcher
import json
import math
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "forever" / "tools")]
from live_evidence import checked_tries, event_batches
from plan_scout import MOVE_KINDS, STAND_POINT_KINDS, load_plan_migrations, match_plan_units, read_spawns_tsv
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


def trial_plan(plan, source, steps, units):
    path = Path(source)
    if path.is_file():
        sql = path.read_text(encoding="utf-8")
    else:
        ref, sep, file = source.partition(":")
        if not sep:
            raise ValueError("trial SQL is missing")
        sql = subprocess.check_output(["git", "show", f"{ref}:{file}"], cwd=ROOT, text=True)
    return apply_migration(steps, units, sql, plan, source)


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
        trial, _ = trial_plan(plan, source, steps, units)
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


def judged_rows(specs):
    rows = defaultdict(set)
    for spec in specs:
        row, spawns = spec.split(":")
        rows[int(row)].update(map(int, spawns.split(",")))
    return rows


def earlier_spawns(steps, order, units, map_id, first, judged):
    indices = {key: index for index, key in enumerate(order[:first]) if steps[key]["kind"] in ("pull", "boss")}
    earlier = [unit for unit in units if (unit["leg"], unit["seq"]) in indices]
    if not earlier:
        return {}
    by_entry = defaultdict(list)
    for spawn in read_spawns_tsv(ROOT / "forever" / "data" / "plans", map_id):
        by_entry[spawn["entry"]].append(spawn)
    whole, _ = match_plan_units(units, by_entry)
    prefix, _ = match_plan_units(earlier, by_entry)
    # Prekill uses the earlier rows' own match when the full plan has no exact match for a unit.
    bindings = {(unit["leg"], unit["seq"], unit["idx"]): unit["spawn_id"]
                for unit in whole if unit["result"] == "matched"}
    found = {}
    for unit in prefix:
        key = unit["leg"], unit["seq"]
        spawn = bindings.get((*key, unit["idx"]), unit["spawn_id"] if unit["result"] == "matched" else None)
        if spawn in judged:
            found.setdefault(spawn, indices[key])
    return found


def config_faults(config, rows, trial):
    plan = config["plan"]
    _, map_id, steps, units = load_plan_migrations(plan)
    if config["map"] != map_id:
        yield f"map {config['map']} does not match plan map {map_id}"
        return
    if trial:
        steps, units = trial_plan(plan, trial, steps, units)
    order = sorted(steps)
    first, stop = config["from"], config["until"] - 1
    if not 0 <= first < stop < len(order):
        yield "from and until do not define a run window in the plan"
        return
    if first:
        distance = math.dist(config["start"], xyz(steps[order[first - 1]]))
        if not math.isfinite(distance) or distance > 25:
            yield f"start is {distance:.1f} yd from row {first - 1} (limit 25 yd)"
    judged = set().union(*rows.values())
    for spawn in sorted(judged):
        if spawn in config.get("must_be_dead", []):
            yield f"spawn {spawn} is in must_be_dead"
        if spawn not in config.get("allow_alive", []):
            yield f"spawn {spawn} is missing from allow_alive"
    for row in rows:
        if not first <= row < stop:
            yield f"judged row {row} is outside the run window (from {first}, until {stop + 1})"
        elif steps[order[row]]["kind"] != "pull":
            yield f"row {row} is not a pull row"
    for spawn, row in sorted(earlier_spawns(steps, order, units, map_id, first, judged).items()):
        yield f"spawn {spawn} is listed at earlier row {row} before from {first}"


def check_configs(paths, rows, trial):
    failed = False
    for path in paths:
        faults = []
        try:
            config = json.loads(path.read_text(encoding="utf-8"))
            faults.extend(config_faults(config, rows, trial))
        except (ValueError, OSError, TypeError, KeyError, IndexError, SystemExit, subprocess.CalledProcessError) as error:
            faults.append(str(error))
        print(f"{path}: " + (" | ".join(faults) if faults else "OK"))
        failed |= bool(faults)
    return int(failed)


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
    try:
        batches = [batch for path in args.events for batch in event_batches(path)]
        if len(batches) == len(args.traces):
            attempts = checked_tries(list(zip(batches, args.traces)), map_id, args.plan, minimum=args.tries, offsets=offsets)
        else:
            attempts = "each event batch needs a matching trace"
    except (OSError, ValueError):
        attempts = "event file missing or unreadable"
    if isinstance(attempts, str):
        for step in rows:
            print(f"BOX row-{step} NOT SEEN {attempts}")
        return 3
    results = defaultdict(list)
    for index, attempt in enumerate(attempts):
        events, trace = attempt.events, attempt.trace
        entries, exits = step_windows(events)
        links = guid_links(events, mappings[index + 1])
        for step, spawns in rows.items():
            for spawn in sorted(spawns):
                verdict, detail = spawn_result(step, spawn, xyz(steps[step]), entries, exits, events,
                                               trace, links.get(spawn), offsets.get(index + 1, 0))
                results[step].append(verdict)
                print(f"try {index + 1} row {step} spawn {spawn}: {detail} ({verdict})")
    boxes = []
    for step, results_for_row in rows.items():
        statuses = results[step]
        met = statuses.count("PASS")
        need = len(attempts) * len(results_for_row)
        verdict = "FAIL" if "FAIL" in statuses else "PASS" if met == need == len(statuses) else "NOT SEEN"
        boxes.append(verdict)
        print(f"BOX row-{step} {verdict} {met}/{len(statuses)} spawn-tries met {need}/{need} required")
    return 1 if "FAIL" in boxes else 3 if "NOT SEEN" in boxes else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--plan")
    parser.add_argument("--trial")
    parser.add_argument("--row", action="append", default=[])
    parser.add_argument("--events", type=Path, nargs="+", default=[])
    parser.add_argument("--traces", type=Path, nargs="+", default=[])
    parser.add_argument("--tries", type=int, default=5)
    parser.add_argument("--guid", action="append", default=[])
    parser.add_argument("--offset", action="append", default=[])
    checks = parser.add_mutually_exclusive_group()
    checks.add_argument("--check-points", nargs="+")
    checks.add_argument("--check-config", type=Path, nargs="+")
    args = parser.parse_args(argv)
    try:
        if args.check_points:
            return check_points(args.check_points, args.plan)
        if args.check_config:
            if not args.row:
                parser.error("--check-config needs --row ROW:SPAWN")
            return check_configs(args.check_config, judged_rows(args.row), args.trial)
        if not (args.plan and args.row and args.tries > 0):
            parser.error("use --check-points, --check-config with --row, or give --plan, --row and a positive try count")
        _, map_id, steps, units = load_plan_migrations(args.plan)
        if args.trial:
            steps, _ = trial_plan(args.plan, args.trial, steps, units)
        ordered = [steps[key] for key in sorted(steps)]
        rows, mappings, offsets = judged_rows(args.row), defaultdict(dict), {}
        for step in rows:
            if not 0 <= step < len(ordered) or ordered[step]["kind"] != "pull":
                raise ValueError(f"row {step} is not a pull row")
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
