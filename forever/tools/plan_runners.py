#!/usr/bin/env python3
"""Report living dungeon groups that fleeing enemies could reach for help."""
import argparse
from collections import Counter, defaultdict
from contextlib import nullcontext
import csv
from pathlib import Path
import sys

import plan_scout as S
from test_plan_rows_forever import shipped

FLEE_YD = 30.0
NEAR_FLEE_YD = 35.0
FLOOR_YD = 6.0
FLAG_FIGHT_BACK = 67108864
RUNNERS = 'runners.tsv'
OVERRIDES = 'runner-spawn-overrides.tsv'
RUNNER_COLUMNS = ('kind', 'id', 'health_pct')
COLUMNS = ('plan', 'leg', 'seq', 'step', 'fleeing_entries', 'fight_place', 'severity',
           'group_entries', 'distance_yd', 'group_step')

EXPORT_QUERY = """
SELECT IF(entryorguid < 0, 'spawn', 'entry'), ABS(entryorguid),
       IF(event_type = 2, CAST(event_param2 AS CHAR), '')
FROM smart_scripts
WHERE source_type = 0 AND action_type = 25
UNION
SELECT 'override', -entryorguid, ''
FROM smart_scripts
WHERE source_type = 0 AND entryorguid < 0
ORDER BY 1, 2, 3
""".strip()


def export_runners(command, directory):
    rows = S._mysql_query(command, EXPORT_QUERY)
    with ((directory / RUNNERS).open('w', encoding='utf-8', newline='') as runners,
          (directory / OVERRIDES).open('w', encoding='utf-8', newline='') as overrides):
        runner_writer = csv.writer(runners, delimiter='\t', lineterminator='\n')
        override_writer = csv.writer(overrides, delimiter='\t', lineterminator='\n')
        runner_writer.writerow(RUNNER_COLUMNS)
        override_writer.writerow(('id',))
        for kind, key, health in rows:
            if kind == 'override':
                override_writer.writerow((key,))
            else:
                runner_writer.writerow((kind, key, health))


def read_runners(directory):
    try:
        with ((directory / RUNNERS).open(encoding='utf-8', newline='') as runners,
              (directory / OVERRIDES).open(encoding='utf-8', newline='') as overrides):
            runner_rows = csv.DictReader(runners, delimiter='\t')
            override_rows = csv.DictReader(overrides, delimiter='\t')
            if runner_rows.fieldnames != list(RUNNER_COLUMNS) or override_rows.fieldnames != ['id']:
                raise ValueError('invalid runner export headers')
            return ({(row['kind'], int(row['id'])) for row in runner_rows},
                    {int(row['id']) for row in override_rows})
    except FileNotFoundError as error:
        message = f'missing runner export: {error.filename}; create it with --export-from "<mysql command>"'
        raise ValueError(message) from error


def fight_place(steps, order, index):
    key = order[index]
    row = steps[key]
    flags = int(row.get('flags') or 0)
    if flags & (S.FLAG_STAND_PULL | FLAG_FIGHT_BACK) and index:
        stand_key = order[index - 1]
        stand = steps[stand_key]
        if stand_key[0] == key[0] and stand['kind'] == 'move':
            if flags & FLAG_FIGHT_BACK and index >= 2:
                back_key = order[index - 2]
                back = steps[back_key]
                back_point = S._spawn_xyz(back)
                if back_key[0] == key[0] and back['kind'] in ('move', 'rest') and any(back_point):
                    return back_point
            return S._spawn_xyz(stand)
    return None


def living_groups(hostiles, formations, pulls, matched_by_step, kill_step):
    owners = {}
    for key in pulls:
        for guid in matched_by_step.get(key, ()):
            owners.setdefault(guid, key)
    links = S._links(formations)
    seen = set()
    groups = defaultdict(set)
    for guid in sorted(hostiles):
        if guid in seen:
            continue
        members = S._group(guid, links) & hostiles.keys()
        seen.update(members)
        owner = min((owners[g] for g in members if g in owners), default=None)
        first_kill = min((kill_step[g][0] for g in members if g in kill_step), default=None)
        groups[owner or first_kill or guid].update(members)
    return groups


def nearest_point(points, members, positions):
    return min(((S._dist(point, positions[guid]), point) for point in points for guid in members
                if S._same_storey(point, positions[guid], FLOOR_YD)), default=(float('inf'), None))


def runner_findings(plan, steps, units, spawns, formations, faction, runners, overrides):
    hostiles = {int(s['guid']): s for s in spawns if S.is_hostile(s, ())}
    by_entry = defaultdict(list)
    for s in spawns:
        if s.get('kind') in (None, '', 'creature'):
            by_entry[int(s['entry'])].append(s)
    matches, _ = S.match_plan_units(units, by_entry)
    assist = S.read_conf_assist_radius('') + S.DEFAULTS['assist_margin_yd']
    dead_before, kill_step, matched_by_step, step_index, order = S.simulate_plan(
        steps, spawns, formations, matches, assist, faction)
    pulls = [key for key in order if steps[key]['kind'] in ('pull', 'boss') and S.row_allowed(steps[key], faction)]
    groups = living_groups(hostiles, formations, pulls, matched_by_step, kill_step)
    positions = {guid: S._spawn_xyz(s) for guid, s in hostiles.items()}
    entries = {guid: int(s['entry']) for guid, s in hostiles.items()}
    fleeing = {guid for guid, entry in entries.items()
               if (('spawn', guid) if guid in overrides else ('entry', entry)) in runners}

    for key in pulls:
        own = S._formation_closure(matched_by_step.get(key, ()), formations)
        dead = dead_before[key]
        active = fleeing.intersection(own) - dead
        if not active:
            continue
        stand = fight_place(steps, order, step_index[key])
        fight_points = [stand] if stand is not None else [positions[g] for g in (own & positions.keys()) - dead]
        homes = [positions[g] for g in active]
        excluded = own | dead
        for group, members in groups.items():
            if group == key:
                continue
            living = members - excluded
            if not living:
                continue
            distance, point = nearest_point(fight_points, living, positions)
            severity = 'hit'
            if distance >= FLEE_YD:
                home_distance, _ = nearest_point(homes, living, positions)
                distance = min(distance, home_distance)
                severity = 'info'
            if distance <= NEAR_FLEE_YD:
                yield dict(plan=plan, leg=key[0], seq=key[1], step=step_index[key], severity=severity,
                           fleeing_entries=','.join(map(str, sorted({entries[g] for g in active}))),
                           fight_place=','.join(f'{v:.2f}' for v in (stand or point)),
                           group_entries=','.join(map(str, sorted({entries[g] for g in living}))),
                           distance_yd=distance, group_step=step_index.get(group, 'none'))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--plan', help='one plan from the shipped migrations')
    source.add_argument('--all', action='store_true', help='check every shipped plan')
    source.add_argument('--export-from', help='export from a world database using this MySQL command')
    parser.add_argument('--faction', choices=('horde', 'alliance'), default=S.DEFAULTS['faction'])
    parser.add_argument('--tsv-out', type=Path, help='write findings to this file instead of stdout')
    args = parser.parse_args(argv)

    try:
        if args.export_from is not None:
            export_runners(args.export_from, Path(S.DATA))
            return 0

        runners, overrides = read_runners(Path(S.DATA))
        findings = []
        maps = {}
        names = defaultdict(list)
        hits = Counter()
        for name in sorted(shipped()) if args.all else [args.plan]:
            plan, map_id, steps, units = S.load_plan_migrations(name)
            if map_id not in maps:
                maps[map_id] = S.read_spawns_tsv(S.DATA, map_id), S.read_formations_tsv(S.DATA, map_id)
            rows = list(runner_findings(plan, steps, units, *maps[map_id], args.faction, runners, overrides))
            findings.extend(rows)
            names[map_id].append(plan)
            hits[map_id] += sum(row['severity'] == 'hit' for row in rows)

        with (args.tsv_out.open('w', encoding='utf-8', newline='') if args.tsv_out else nullcontext(sys.stdout)) as out:
            writer = csv.DictWriter(out, COLUMNS, delimiter='\t', lineterminator='\n')
            writer.writeheader()
            for row in findings:
                writer.writerow(dict(row, distance_yd=f"{row['distance_yd']:.2f}"))
        report = sys.stdout if args.tsv_out else sys.stderr
        print('Hits per dungeon', file=report)
        for map_id, plans in sorted(names.items(), key=lambda item: item[1]):
            count = hits[map_id]
            print(f'{", ".join(plans)}: {count} hit{"s" if count != 1 else ""}', file=report)
    except (KeyError, OSError, ValueError, SystemExit) as error:
        parser.error(str(error))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
