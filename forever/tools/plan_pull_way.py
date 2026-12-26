#!/usr/bin/env python3
"""Check walking approaches to dungeon pulls for living groups in the way."""
import argparse
from collections import defaultdict
from contextlib import nullcontext
import csv
import math
from pathlib import Path
import subprocess
import sys

from plan_mesh_holes import read_point
import plan_scout as S
from test_plan_rows_forever import shipped

AGGRO_YD = S.DEFAULTS['aggro_yd'] + 2
FLOOR_YD = 6
COLUMNS = ('plan', 'leg', 'seq', 'step', 'kind', 'severity', 'status', 'members', 'distance_yd', 'near',
           'point', 'later_row', 'way_yd', 'straight_yd')


def row_id(key):
    return f'{key[0]}:{key[1]}'


def pull_hops(steps, faction):
    allowed = {key: row for key, row in steps.items() if S.row_allowed(row, faction)}
    previous, start = None, None
    for key, row in sorted(allowed.items()):
        end = S.stand_point_for(allowed, key) or read_point(row[axis] for axis in 'xyz')
        if row['kind'] in ('pull', 'boss'):
            yield key, previous if previous and previous[0] == key[0] else None, start, end
        previous, start = key, end


def read_ways(checker, mmaps, map_id, plan, hops):
    requests = {}
    for key, previous, start, end in hops:
        if previous is not None:
            identity = (str(map_id), plan, row_id(previous), row_id(key))
            requests[identity] = (key, ' '.join(map(str, (*identity, *start, *end))))
    payload = ''.join(line + '\n' for _, line in requests.values())
    run = subprocess.run([checker, '--ways', mmaps], input=payload, text=True, stdout=subprocess.PIPE, check=True)
    ways = {}
    for line in run.stdout.splitlines():
        status, mp, name, start, end, length, *coords = line.split('\t')
        identity = (mp, name, start, end)
        if identity not in requests:
            raise ValueError(f'unexpected or duplicate way for {name} {start} to {end}')
        key, _ = requests.pop(identity)
        length = float(length)
        corners = [read_point(point.split(',')) for point in coords]
        if (status not in ('full', 'partial', 'none') or not math.isfinite(length) or length < 0
                or (status == 'none' and (corners or length != 0)) or (status != 'none' and not corners)):
            raise ValueError(f'invalid way for {name} {start} to {end}')
        ways[key] = status, length, corners
    return ways


def nearest_pass(point, segments):
    best = None
    for a, b in segments:
        delta = tuple(y - x for x, y in zip(a, b))
        height = point[2] - a[2]
        lo, hi = 0.0, 1.0
        if delta[2]:
            floor = sorted(((height - FLOOR_YD) / delta[2], (height + FLOOR_YD) / delta[2]))
            lo, hi = max(lo, floor[0]), min(hi, floor[1])
        if lo > hi or (delta[2] == 0 and abs(height) > FLOOR_YD):
            continue
        length_sq = sum(d * d for d in delta)
        fraction = sum((p - x) * d for p, x, d in zip(point, a, delta)) / length_sq
        fraction = min(hi, max(lo, fraction))
        near = tuple(x + fraction * d for x, d in zip(a, delta))
        distance = math.dist(near, point)
        if distance <= AGGRO_YD and (best is None or distance < best[0]):
            best = distance, near
    return best


def pull_findings(plan, steps, units, spawns, formations, faction, hops, ways):
    by_entry = defaultdict(list)
    for spawn in spawns:
        if spawn.get('kind') in (None, '', 'creature'):
            by_entry[int(spawn['entry'])].append(spawn)
    matches, _ = S.match_plan_units(units, by_entry)
    assist = S.read_conf_assist_radius('') + S.DEFAULTS['assist_margin_yd']
    dead_before, kill_step, matched_by_step, step_index, _ = S.simulate_plan(
        steps, spawns, formations, matches, assist, faction)
    hostiles = {int(s['guid']): s for s in spawns if S.is_hostile(s, ())}
    positions = {guid: S._spawn_xyz(spawn) for guid, spawn in hostiles.items()}

    owners = {guid: key for key, guids in matched_by_step.items() if S.row_allowed(steps[key], faction)
              for guid in guids}
    links = S._links(formations)
    formation_by_guid, groups = {}, defaultdict(set)
    for guid in sorted(hostiles):
        if guid in formation_by_guid:
            continue
        members = S._group(guid, links)
        formation_by_guid.update(dict.fromkeys(members, members))
        owner = min((owners[g] for g in members if g in owners), default=None)
        first_kill = min((kill_step[g][0] for g in members if g in kill_step), default=None)
        groups[owner or first_kill or guid].update(members & hostiles.keys())

    for key, previous, start, end in hops:
        status, length, corners = ways.get(key, ('none', 0, ()))
        straight = math.dist(start, end) if previous is not None else None
        base = dict(plan=plan, leg=key[0], seq=key[1], step=step_index[key], kind=steps[key]['kind'],
                    status=status, way_yd=length if status != 'none' else None, straight_yd=straight)
        if status != 'full':
            yield dict(base, severity='no-way')
        segments = [(a, b) for a, b in zip(corners, corners[1:]) if a != b]
        if not segments:
            continue

        own = matched_by_step.get(key, ())
        excluded = dead_before[key].union(*(formation_by_guid.get(g, {g}) for g in own))
        limits = (AGGRO_YD, AGGRO_YD, FLOOR_YD)
        bounds = [(min(axis) - limit, max(axis) + limit) for axis, limit in zip(zip(*corners), limits)]
        passed = []
        for group in groups.values():
            living = sorted(group - excluded)
            best = None
            for guid in living:
                point = positions[guid]
                if all(lo <= coord <= hi for coord, (lo, hi) in zip(point, bounds)):
                    near = nearest_pass(point, segments)
                    if near is not None and (best is None or near[0] < best[0]):
                        best = near
            if best is not None:
                passed.append((living, best))

        severity = 'hit' if len(passed) >= 2 or length > 1.5 * straight else 'warn'
        for living, (distance, point) in passed:
            kills = {kill_step[g][0] for g in living if g in kill_step}
            later = ','.join(map(row_id, sorted(kills - {key})))
            near = 'close' if distance < 12 else 'middle' if distance < 15 else 'far'
            yield dict(base, severity=severity, distance_yd=distance, near=near, point=','.join(f'{v:.2f}' for v in point),
                       members=','.join(f'{hostiles[g]["entry"]}:{g}' for g in living),
                       later_row=later or ('this row' if key in kills else 'none'))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--plan', help='one plan from the shipped migrations')
    source.add_argument('--all', action='store_true', help='check every shipped plan')
    parser.add_argument('--mmaps', type=Path, required=True, help='directory containing the walking map files')
    parser.add_argument('--checker', default='./plan_mesh_holes', help='path to the built checker')
    parser.add_argument('--tsv-out', type=Path, help='write the findings to this file instead of stdout')
    parser.add_argument('--max-yd', type=float, help='omit groups farther than this many yards from the way')
    parser.add_argument('--faction', choices=('horde', 'alliance'), default=S.DEFAULTS['faction'])
    args = parser.parse_args(argv)

    if not args.mmaps.is_dir():
        parser.error(f'walking map directory is missing: {args.mmaps}')
    try:
        findings = []
        maps = {}
        for name in sorted(shipped()) if args.all else [args.plan]:
            plan, map_id, steps, units = S.load_plan_migrations(name)
            if map_id not in maps:
                maps[map_id] = S.read_spawns_tsv(S.DATA, map_id), S.read_formations_tsv(S.DATA, map_id)
            hops = list(pull_hops(steps, args.faction))
            ways = read_ways(args.checker, args.mmaps, map_id, plan, hops)
            findings.extend(pull_findings(plan, steps, units, *maps[map_id], args.faction, hops, ways))
        findings.sort(key=lambda row: (row['plan'], row.get('near') != 'close'))
        with (args.tsv_out.open('w', encoding='utf-8', newline='') if args.tsv_out else nullcontext(sys.stdout)) as out:
            writer = csv.DictWriter(out, COLUMNS, delimiter='\t', lineterminator='\n')
            writer.writeheader()
            for row in findings:
                if args.max_yd is not None and 'distance_yd' in row and row['distance_yd'] > args.max_yd:
                    continue
                writer.writerow({k: f'{v:.2f}' if isinstance(v, float) else v for k, v in row.items()})
    except (KeyError, OSError, ValueError, subprocess.CalledProcessError, SystemExit) as error:
        parser.error(str(error))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
