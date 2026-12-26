#!/usr/bin/env python3
"""Report offline pull reach from shipped plan and creature data. TSV goes to stdout, summary to stderr."""
import argparse
import csv
import math
import sys
from collections import Counter, defaultdict

import plan_scout as S

SHOT_YD = S.DEFAULTS['range_hit_yd']
STEP_OFF_YD = 8.0  # DungeonRunPolicy.h: kStandPullStepOffYd
PLAIN_LIMIT_YD = 60.0  # DungeonRunPolicy.h: kSeeYd, the read distance used for this offline check
PACK_RADIUS_YD = 15.0  # DungeonPlanPolicy.h: kPlanDefaultPackRadius
STEALTH_BAIT = 2147483648  # DungeonPlanPolicy.h: kPlanFlagStealthBait
VERDICTS = ('far', 'check', 'sometimes', 'nobody', 'walks', 'ok')
WANDER_NOT_RECORDED = 'wander distance not recorded'


def point_text(point):
    return ','.join(f'{value:.2f}' for value in point)


def inside_interval(point, start, end, radius):
    """Closest point on a segment and the fraction of the segment inside the reach sphere."""
    delta = tuple(b - a for a, b in zip(start, end))
    length = math.dist(start, end)
    if not length:
        return start, (0, 1) if math.dist(start, point) <= radius else None
    projection = sum((p - a) * d for p, a, d in zip(point, start, delta)) / length**2
    closest = tuple(a + min(1, max(0, projection)) * d for a, d in zip(start, delta))
    if math.dist(closest, point) > radius:
        return closest, None
    line_point = tuple(a + projection * d for a, d in zip(start, delta))
    span = math.sqrt(max(0, radius**2 - math.dist(point, line_point)**2)) / length
    return closest, (max(0, projection - span), min(1, projection + span))


def patrol_round(walks, walker, origin, limit):
    path = int(walker['path'])
    nodes = walks.paths[path]
    move_type, flags, _velocity = walks.movement['paths'].get(path, (0, 0, 0))
    if flags & 1:
        nodes = nodes + nodes[-2:0:-1]
    delays = walks.movement['delays'].get(path, {})
    speed = walks.speed(walker) or (S.RUN_YPS if move_type == 1 else S.WALK_YPS)
    closest = nodes[0][1:4]
    elapsed, windows = 0.0, []
    for start, end in zip(nodes, nodes[1:] + nodes[:1]):
        a, b = start[1:4], end[1:4]
        delay = delays.get(start[0], 0) / 1000
        if delay and math.dist(origin, a) <= limit:
            windows.append((elapsed, elapsed + delay))
        elapsed += delay
        near, interval = inside_interval(origin, a, b, limit)
        if math.dist(origin, near) < math.dist(origin, closest):
            closest = near
        duration = math.dist(a, b) / speed
        if interval is not None:
            windows.append(tuple(elapsed + duration * fraction for fraction in interval))
        elapsed += duration

    merged = []
    for start, end in windows:
        if merged and start <= merged[-1][1] + 1e-9:
            start = merged.pop()[0]
        merged.append((start, end))
    gap = None
    if merged:
        gaps = [b[0] - a[1] for a, b in zip(merged, merged[1:])]
        gap = max([merged[0][0] + elapsed - merged[-1][1], *gaps])
    farthest = max(math.dist(origin, node[1:4]) for node in nodes)
    return closest, farthest, merged, elapsed, gap


def enemy_reach(spawn, walks, origin, limit):
    home = math.dist(origin, S._spawn_xyz(spawn))
    how, walker = walks.walker(spawn)
    if walker and int(walker.get('move') or 0) == 2:
        closest, farthest, windows, elapsed, gap = patrol_round(walks, walker, origin, limit)
        nearest = math.dist(origin, closest)
        ranges = ','.join(f'{a:.2f}-{b:.2f}' for a, b in windows) or 'none'
        source = f'leader path {walker["path"]}' if how == 'follow' else f'path {walker["path"]}'
        report = f'{source} nearest {nearest:.2f} yd at {point_text(closest)} in reach {ranges} s of {elapsed:.2f} s'
        return nearest, farthest, gap, report
    mover = walker or spawn
    if int(mover.get('move') or 0) == 1:
        if not mover.get('wander_recorded', True) and int(mover['guid']) not in walks.movement['wander']:
            return home, home, None, WANDER_NOT_RECORDED
        wander = walks.wander(mover)
        return max(0, home - wander), home + wander, None, 'random movement, no fixed round'
    note = 'waypoints missing, home only' if int(mover.get('move') or 0) == 2 else ''
    return home, home, None, note


def pull_reach(plan, steps, units, spawns, paths, formations, movement):
    by_entry, by_step = defaultdict(list), defaultdict(list)
    by_guid = {s['guid']: s for s in spawns}
    for spawn in spawns:
        by_entry[spawn['entry']].append(spawn)
    for unit in units:
        by_step[(unit['leg'], unit['seq'])].append(unit)
    walks = S.Walks(spawns, paths, [*formations, *movement['formations']], movement)

    rows, order = [], sorted(steps)
    for index, key in enumerate(order):
        row = steps[key]
        if row['kind'] != 'pull':
            continue
        flags = int(row.get('flags') or 0)
        previous = order[index - 1] if index else None
        stand = bool(flags & S.FLAG_STAND_PULL and previous and previous[0] == key[0] and steps[previous]['kind'] == 'move')
        centre = S._spawn_xyz(row)
        origin = S._spawn_xyz(steps[previous]) if stand else centre
        limit = SHOT_YD + STEP_OFF_YD if stand else PLAIN_LIMIT_YD
        unit_rows = by_step.get(key, [])
        entries = (S.listed_entries(row) | {int(row.get('entry') or 0)} | {u['entry'] for u in unit_rows}) - {0}
        matched, _ = S.match_plan_units(unit_rows, by_entry)
        if unit_rows:
            named = {u['spawn_id'] for u in matched if u['spawn_id'] is not None}
        else:
            radius = float(row.get('radius') or 0.0) or PACK_RADIUS_YD
            named = {s['guid'] for entry in entries for s in by_entry[entry] if math.dist(centre, S._spawn_xyz(s)) <= radius}
        enemies = sorted((by_guid[guid] for guid in named), key=lambda s: (math.dist(origin, S._spawn_xyz(s)), s['guid']))
        reach = [enemy_reach(s, walks, origin, limit) for s in enemies]
        closest = min(zip(reach, enemies), default=None, key=lambda pair: pair[0][0])
        steady = min((r[1] for r in reach), default=math.inf)
        if not enemies:
            verdict = 'nobody'
        elif steady <= SHOT_YD:
            verdict = 'ok'
        elif steady <= limit:
            verdict = 'walks'
        elif closest[0][0] <= limit:
            verdict = 'sometimes'
        elif any(note == WANDER_NOT_RECORDED for _, _, _, note in reach):
            verdict = 'check'
        else:
            verdict = 'far'
        waits = [gap for _, _, gap, _ in reach if gap is not None]
        patrols = [f'{s["entry"]}:{s["guid"]} {note}' for s, (_, _, _, note) in zip(enemies, reach) if note]
        unit_list = ','.join(f'{u["idx"]}:{u["entry"]}' for u in matched)
        missing = ','.join(f'{u["idx"]}:{u["entry"]}' for u in matched if u['spawn_id'] is None)
        rows.append(dict(plan=plan, step=index, leg=key[0], seq=key[1], verdict=verdict,
                         origin='stand' if stand else 'point', point=point_text(origin), limit_yd=limit,
                         entries=','.join(map(str, sorted(entries))), units=unit_list, unmatched_units=missing,
                         spawns=','.join(f'{s["entry"]}:{s["guid"]}' for s in enemies),
                         summoned=','.join(str(e) for e in sorted(entries) if not by_entry[e]),
                         home_spawn=enemies[0]['guid'] if enemies else None,
                         home_yd=math.dist(origin, S._spawn_xyz(enemies[0])) if enemies else None,
                         patrols='; '.join(patrols), longest_wait_s=min(waits) if verdict == 'sometimes' and waits else None,
                         bait=bool(flags & STEALTH_BAIT), patrol_wait_s=row.get('patrol_wait_s'),
                         timeout_s=row.get('timeout_s') or None,
                         proposal=proposal(stand, closest) if verdict == 'far' else ''))
    return rows


def proposal(stand, closest):
    (distance, _, _, movement), spawn = closest
    target = 'path' if ' nearest ' in movement else 'home'
    place = 'stand' if stand else 'pull point'
    return (f'Move the {place} to a clear spot within {SHOT_YD:g} yd of the {target} '
            f'of spawn {spawn["guid"]} ({distance:.1f} yd).')


def main(argv=None):
    import test_plan_rows_forever as T

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--plan', help='one shipped plan (default: all)')
    parser.add_argument('--tsv', default=S.DATA, help='directory containing the scout spawn, path and formation files')
    parser.add_argument('--movement', default='', help='optional movement file from the plan scout')
    args = parser.parse_args(argv)
    plans = [args.plan] if args.plan else sorted(T.shipped())
    movement = S.read_movement_tsv(args.movement)
    maps, rows = {}, []
    for name in plans:
        plan, map_id, steps, units = S.load_plan_migrations(name)
        if map_id not in maps:
            maps[map_id] = (S.read_spawns_tsv(args.tsv, map_id), S.read_paths_tsv(args.tsv, map_id),
                            S.read_formations_tsv(args.tsv, map_id))
        rows.extend(pull_reach(plan, steps, units, *maps[map_id], movement))
    rows.sort(key=lambda row: (VERDICTS.index(row['verdict']), row['plan'], row['step']))
    columns = ('verdict', 'plan', 'step', 'leg', 'seq', 'origin', 'point', 'limit_yd', 'entries', 'units',
               'spawns', 'home_spawn', 'home_yd', 'patrols', 'longest_wait_s', 'bait', 'patrol_wait_s', 'timeout_s',
               'summoned', 'unmatched_units', 'proposal')
    writer = csv.DictWriter(sys.stdout, columns, delimiter='\t', lineterminator='\n')
    writer.writeheader()
    for row in rows:
        writer.writerow({k: f'{v:.2f}' if isinstance(v, float) else v for k, v in row.items()})
    totals = Counter(row['verdict'] for row in rows)
    counts = ', '.join(f'{totals[v]} {v}' for v in VERDICTS)
    scope = args.plan or f'{len(plans)} shipped plans'
    print(f'{scope}, {len(rows)} pulls ({counts}).', file=sys.stderr)
    print(f'Shot {SHOT_YD:g} yd, stand step-off {STEP_OFF_YD:g} yd, plain read limit kSeeYd {PLAIN_LIMIT_YD:g} yd.',
          file=sys.stderr)
    print('Patrol times use base speeds, a closed loop and zero node delay where movement data is missing.', file=sys.stderr)
    for row in rows[:totals['far']]:
        print(f'{row["plan"]} step {row["step"]} leg/seq {row["leg"]}/{row["seq"]} {row["proposal"]}', file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.exit(main())
