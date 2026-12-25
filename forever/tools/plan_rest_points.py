#!/usr/bin/env python3
"""Report rest points in shipped dungeon plans. Uses straight lines and no sight checks."""
import argparse
import collections
import csv
import sys

import plan_scout as S
from plan_clearance import MAP_OPTIONS

REST_MIN_YD = 5.0   # DungeonRunPolicy.h kRestWalkMinYd
REST_MAX_YD = 45.0  # DungeonRunPolicy.h kRestWalkMaxYd
HOSTILE_MARGIN_YD = 8.0  # DungeonRunApi.h kLiveHostileMarginYd
EXACT = 64  # DungeonPlanPolicy.h kPlanFlagExact
STOREY_YD = S.DEFAULTS['storey_yd']
NEAR_YD = S.DEFAULTS['aggro_yd'] + HOSTILE_MARGIN_YD
ASSIST_YD = 10.0 + S.DEFAULTS['assist_margin_yd']  # plan scout's default assist radius and margin

BLOCKING = ('far', 'pack-at-point', 'pack-on-way')
LOCATION_FIELDS = ('yd', 'spawn', 'entry', 'kill_row')
COLUMNS = ('plan', 'leg', 'seq', 'walks_already', 'verdict', 'from_yd', 'next_yd') + tuple(
    f'{place}_{field}' for place in ('point', 'way') for field in LOCATION_FIELDS)


def row_point(row):
    point = S._spawn_xyz(row)
    if any(point) or row['kind'] in S.MOVE_KINDS:
        return point
    return None


def way_distance(hostile, start, end):
    # Only the part of a sloping line close enough in height can meet this hostile.
    dz = end[2] - start[2]
    z_gap = hostile[2] - start[2]
    if not dz:
        return S._point_seg_dist3(hostile, start, end) if abs(z_gap) <= STOREY_YD else None
    low, high = sorted(((z_gap - STOREY_YD) / dz, (z_gap + STOREY_YD) / dz))
    low, high = max(0.0, low), min(1.0, high)
    if low > high:
        return None
    ends = [tuple(a + t * (b - a) for a, b in zip(start, end)) for t in (low, high)]
    return S._point_seg_dist3(hostile, *ends)


def nearest_hostiles(hostiles, dead, start, point):
    at_point, along_way = None, None
    if point is None:
        return at_point, along_way
    for guid, entry, home in hostiles:
        if guid in dead:
            continue
        if abs(home[2] - point[2]) <= STOREY_YD:
            candidate = S._dist(home, point), guid, entry
            at_point = min(at_point, candidate) if at_point else candidate
        if start is not None:
            yd = way_distance(home, start, point)
            if yd is not None:
                candidate = yd, guid, entry
                along_way = min(along_way, candidate) if along_way else candidate
    return at_point, along_way


def verdict(distance, at_point, along_way):
    if distance is not None:
        if distance <= REST_MIN_YD:
            return 'here'
        if distance > REST_MAX_YD:
            return 'far'
    if at_point and at_point[0] < NEAR_YD:
        return 'pack-at-point'
    if along_way and along_way[0] < NEAR_YD:
        return 'pack-on-way'
    return 'good' if distance is not None else 'no-point'


def row_label(key):
    return f'{key[0]}/{key[1]}'


def hostile_columns(place, nearest, kill_step):
    values = (None,) * len(LOCATION_FIELDS)
    if nearest is not None:
        yd, guid, entry = nearest
        kill_row = row_label(kill_step[guid][0]) if guid in kill_step else None
        values = yd, guid, entry, kill_row
    return {f'{place}_{field}': value for field, value in zip(LOCATION_FIELDS, values)}


def rest_rows(plan, steps, units, spawns, formations, faction=S.DEFAULTS['faction'], *, ignore_entries=()):
    by_entry = collections.defaultdict(list)
    for spawn in spawns:
        by_entry[int(spawn['entry'])].append(spawn)
    matched, _ = S.match_plan_units(units, by_entry)
    dead_before, kill_step, _, _, order = S.simulate_plan(
        steps, spawns, formations, matched, ASSIST_YD, faction, ignore_entries=ignore_entries)
    hostiles = [(int(s['guid']), int(s['entry']), S._spawn_xyz(s)) for s in spawns if S.is_hostile(s, ignore_entries)]
    route = [key for key in order if S.row_allowed(steps[key], faction)]
    previous = None
    for key, next_key in zip(route, route[1:] + [None]):
        row = steps[key]
        kind = row['kind']
        point = row_point(row)
        if kind != 'rest':
            if point is not None and (kind in S.POINT_KINDS or kind in ('pull', 'boss')):
                previous = S._live_stand(steps, key) or point
            continue
        next_point = row_point(steps[next_key]) if next_key is not None else None
        distance = S._dist(previous, point) if previous is not None and point is not None else None
        next_distance = S._dist(point, next_point) if point is not None and next_point is not None else None
        at_point, along_way = nearest_hostiles(hostiles, dead_before[key], previous, point)
        result = verdict(distance, at_point, along_way)
        walks_already = bool(row['flags'] & EXACT)
        yield dict(plan=plan, leg=key[0], seq=key[1], walks_already=int(walks_already), verdict=result,
                   from_yd=distance, next_yd=next_distance, **hostile_columns('point', at_point, kill_step),
                   **hostile_columns('way', along_way, kill_step))
        if walks_already and result == 'good':
            previous = point


def summary(plan, rows):
    blockers = [f"{row_label((r['leg'], r['seq']))} {r['verdict']}" for r in rows if r['verdict'] in BLOCKING]
    status = ', '.join(blockers) if blockers else 'ready to switch on'
    return f'{plan}\t{len(rows)} rest rows\t{status}'


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--plan', help='check one shipped plan by name')
    parser.add_argument('--faction', choices=('horde', 'alliance'), default=S.DEFAULTS['faction'],
                        help='apply faction-specific route rows (default: %(default)s)')
    parser.add_argument('--ignore-entries', default='', help='comma-separated entries to ignore in addition to map defaults')
    args = parser.parse_args(argv)
    try:
        extra_ignores = {int(entry) for entry in args.ignore_entries.split(',') if entry.strip()}
    except ValueError:
        parser.error('--ignore-entries expects comma-separated integers')
    from test_plan_rows_forever import shipped

    plans = [args.plan] if args.plan else sorted(shipped())
    print(f'Straight lines and no sight checks. Route faction: {args.faction}.', file=sys.stderr)
    writer = csv.DictWriter(sys.stdout, COLUMNS, delimiter='\t', lineterminator='\n')
    writer.writeheader()
    for name in plans:
        plan, map_id, steps, units = S.load_plan_migrations(name)
        spawns = S.read_spawns_tsv(S.DATA, map_id)
        formations = S.read_formations_tsv(S.DATA, map_id)
        ignore_entries = extra_ignores.union(MAP_OPTIONS.get(map_id, {}).get('neutral', ()))
        rows = list(rest_rows(plan, steps, units, spawns, formations, args.faction, ignore_entries=ignore_entries))
        for row in rows:
            writer.writerow({key: f'{value:.1f}' if isinstance(value, float) else value for key, value in row.items()})
        print(summary(plan, rows), file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.exit(main())
