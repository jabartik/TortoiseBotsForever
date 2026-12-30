#!/usr/bin/env python3
"""Report living dungeon groups that fleeing enemies could reach for help."""
import argparse
from collections import Counter, defaultdict
import csv
from decimal import Decimal
from functools import cache
from pathlib import Path
import sys
import tempfile

import plan_scout as S
from plan_scout_all import compare_hits, print_known_notes
from test_plan_rows_forever import shipped

FLEE_YD = 30.0
NEAR_FLEE_YD = 35.0
FLOOR_YD = 8.0
FLAG_FIGHT_BACK = 67108864
# Keep the area of the observed wipe visible even when other pulls have longer estimated chains.
WIPE_AREA_PAIRS = {
    ('blackrock_depths', 20047757, 20047745),
    ('blackrock_depths', 20047757, 20047749),
    ('blackrock_depths', 20047745, 20047749),
    ('blackrock_depths', 20047749, 20090623),
}
RUNNERS = 'runners.tsv'
OVERRIDES = 'runner-spawn-overrides.tsv'
KNOWN = 'runners-known.tsv'
KNOWN_COLUMNS = ('plan', 'leg', 'seq', 'group_spawn', 'distance_yd')
RUNNER_COLUMNS = ('kind', 'id', 'health_pct')
COLUMNS = ('plan', 'leg', 'seq', 'step', 'fleeing_entries', 'fight_place', 'severity',
           'group_entries', 'distance_yd', 'group_step', 'group_spawn', 'enemies', 'elites', 'casters',
           'group_enemies', 'group_elites', 'group_casters', 'chain_length', 'chain_enemies', 'floor')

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
    return min((S._dist(point, positions[guid]), point, guid) for point in points for guid in members)


def group_counts(members, hostiles, templates):
    def value(guid, field):
        spawn = hostiles[guid]
        local = spawn.get(field)
        return templates.get(int(spawn['entry']), {}).get(field) if local in (None, '', '?') else local

    def count(field, positive):
        values = [value(g, field) for g in members]
        return '?' if any(value in (None, '', '?') for value in values) else sum(int(v) in positive for v in values)

    return len(members), count('rank', (1, 2, 3)), count('caster', (1,))


def longest_chain(group, targets, sizes):
    @cache
    def search(node, seen):
        choices = (target for target in targets.get(node, ()) if target in sizes and target not in seen)
        length, enemies = max((search(target, seen | {target}) for target in choices), default=(0, 0))
        return length + 1, enemies + sizes[node]

    return search(group, frozenset({group}))


def runner_findings(plan, steps, units, spawns, formations, faction, runners, overrides, templates=None):
    templates = templates or {}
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
    group_spawns = {group: min(members) for group, members in groups.items()}

    findings = defaultdict(list)
    hits = defaultdict(set)
    excluded_by_pull = {}
    pinned_pairs = {(pulled, fetched) for name, pulled, fetched in WIPE_AREA_PAIRS if name == plan}
    matched_pairs = set()

    for key in pulls:
        dead = dead_before[key]
        own = (S._formation_closure(matched_by_step.get(key, ()), formations) & hostiles.keys()) - dead
        active = fleeing & own
        if not active:
            continue
        pull_pins = {(pulled, fetched) for pulled, fetched in pinned_pairs if pulled in own}
        stand = fight_place(steps, order, step_index[key])
        fight_points = [stand] if stand is not None else [positions[g] for g in own]
        homes = [positions[g] for g in active]
        excluded = excluded_by_pull[key] = own | dead
        available = {group: living for group, members in groups.items()
                     if group != key and (living := members - excluded)}
        enemies, elites, casters = group_counts(own, hostiles, templates)
        for group, living in available.items():
            distance, point, guid = nearest_point(fight_points, living, positions)
            severity = 'hit'
            if distance >= FLEE_YD:
                distance, start, guid = min((distance, point, guid), nearest_point(homes, living, positions))
                severity = 'info'
            else:
                start = point
            if distance <= NEAR_FLEE_YD:
                row_pins = {(pulled, fetched) for pulled, fetched in pull_pins if fetched in living}
                matched_pairs.update(row_pins)
                floor = '' if S._same_storey(start, positions[guid], FLOOR_YD) else 'other floor'
                if severity == 'hit' and not floor:
                    hits[key].add(group)
                group_enemies, group_elites, group_casters = group_counts(living, hostiles, templates)
                row = dict(plan=plan, leg=key[0], seq=key[1], step=step_index[key], severity=severity,
                           fleeing_entries=','.join(map(str, sorted({entries[g] for g in active}))),
                           fight_place=','.join(f'{v:.2f}' for v in (stand or point)),
                           group_entries=','.join(map(str, sorted({entries[g] for g in living}))),
                           distance_yd=distance, group_step=step_index.get(group, 'none'),
                           group_spawn=group_spawns[group], enemies=enemies, elites=elites, casters=casters,
                           group_enemies=group_enemies, group_elites=group_elites, group_casters=group_casters,
                           floor=floor, pinned=bool(row_pins))
                findings[key].append((group, row))

    for pulled, fetched in sorted(pinned_pairs - matched_pairs):
        print(f'pinned place not found: {plan} {pulled} -> {fetched}', file=sys.stderr)

    for key, rows in findings.items():
        excluded = excluded_by_pull[key]
        sizes = {group: size for group, members in groups.items()
                 if group != key and (size := len(members - excluded))}
        for group, row in rows:
            length, total = longest_chain(group, hits, sizes)
            yield dict(row, chain_length=length + 1, chain_enemies=total + row['enemies'])


def finding_order(row):
    return (bool(row['floor']), not row['pinned'], -row['chain_length'], -row['chain_enemies'],
            row['distance_yd'], row['group_spawn'])


def write_findings(out, rows):
    writer = csv.DictWriter(out, COLUMNS, delimiter='\t', lineterminator='\n', extrasaction='ignore')
    writer.writeheader()
    for row in rows:
        writer.writerow(dict(row, distance_yd=f"{row['distance_yd']:.2f}"))


def baseline_key(plan, leg, seq, spawn):
    return plan, int(leg), int(seq), 'runner', int(spawn)


def check_known(path, findings, checked, refresh, accept):
    previous = {}
    if path.is_file():
        with path.open(encoding='utf-8', newline='') as file:
            rows = csv.reader(file, delimiter='\t')
            if tuple(next(rows, ())) != KNOWN_COLUMNS:
                raise ValueError(f'{path.name} has an invalid header')
            previous = {baseline_key(*row[:4]): Decimal(row[4]) for row in rows}
    elif not refresh:
        raise ValueError(f'{path.name} is missing. Use --write-known --accept-new to create it.')

    current = {baseline_key(*(row[column] for column in KNOWN_COLUMNS[:-1])): Decimal(f"{row['distance_yd']:.2f}")
               for row in findings}
    scoped = Counter({key: 1 for key in previous if checked is None or key[0] in checked})
    new, gone, _, worse, _, matched = compare_hits(Counter(current.keys()), scoped, current, previous)
    for key in sorted(new):
        print('NEW', *key[:3], key[4], current[key], sep='\t', file=sys.stderr)
    for old, key in worse:
        print('WORSE', *key[:3], key[4], f'{previous[old]} -> {current[key]}', sep='\t', file=sys.stderr)
    for key in sorted(gone):
        print('GONE', *key[:3], key[4], previous[key], sep='\t', file=sys.stderr)

    if refresh:
        saved = {key: value for key, value in previous.items() if key not in scoped}
        saved.update((key, value) for key, value in current.items() if accept or key not in new)
        if not accept:
            for old, key in matched:
                saved[key] = max(saved[key], previous[old])
        with tempfile.TemporaryDirectory(dir=path.parent) as directory:
            draft = Path(directory) / path.name
            with draft.open('w', encoding='utf-8', newline='') as file:
                rows = csv.writer(file, delimiter='\t', lineterminator='\n')
                rows.writerow(KNOWN_COLUMNS)
                rows.writerows((*key[:3], key[4], f'{value:.2f}') for key, value in sorted(saved.items()))
            draft.replace(path)
    return int(bool(new or worse) and not accept)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--plan', help='one plan from the shipped migrations')
    source.add_argument('--all', action='store_true', help='check every shipped plan')
    source.add_argument('--export-from', help='export from a world database using this MySQL command')
    parser.add_argument('--faction', choices=('horde', 'alliance'), default=S.DEFAULTS['faction'])
    parser.add_argument('--top', type=int, default=15, help='findings to show per plan (default 15)')
    parser.add_argument('--tsv-out', type=Path, help='write all findings to this file')
    parser.add_argument('--write-known', action='store_true', help='refresh the known findings for checked plans')
    parser.add_argument('--accept-new', action='store_true', help='allow a refresh to record new or worse findings')
    args = parser.parse_args(argv)
    if args.top < 0:
        parser.error('--top must be at least zero')
    if args.accept_new and not args.write_known:
        parser.error('--accept-new requires --write-known')

    try:
        if args.export_from is not None:
            export_runners(args.export_from, Path(S.DATA))
            return 0

        data = Path(S.DATA)
        runners, overrides = read_runners(data)
        template_path = data / 'creature-templates.tsv'
        templates = {}
        if template_path.is_file():
            with template_path.open(encoding='utf-8', newline='') as file:
                templates = {int(row['entry']): row for row in csv.DictReader(file, delimiter='\t')}
        findings = {}
        maps = {}
        for name in sorted(shipped()) if args.all else [args.plan]:
            plan, map_id, steps, units = S.load_plan_migrations(name)
            if map_id not in maps:
                maps[map_id] = S.read_spawns_tsv(S.DATA, map_id), S.read_formations_tsv(S.DATA, map_id)
            rows = runner_findings(plan, steps, units, *maps[map_id], args.faction, runners, overrides, templates)
            findings[plan] = sorted(rows, key=finding_order)

        all_rows = [row for rows in findings.values() for row in rows]
        if args.tsv_out:
            with args.tsv_out.open('w', encoding='utf-8', newline='') as out:
                write_findings(out, all_rows)
        write_findings(sys.stdout, (row for rows in findings.values() for row in rows[:args.top]))
        report = sys.stdout if args.tsv_out else sys.stderr
        for plan, rows in findings.items():
            count = sum(row['severity'] == 'hit' for row in rows)
            more = max(0, len(rows) - args.top)
            print(f'{plan}: {count} hit{"s" if count != 1 else ""}, {more} more findings', file=report)
        known_path = data / KNOWN
        result = check_known(known_path, all_rows, None if args.all else findings, args.write_known, args.accept_new)
        print_known_notes(known_path)
        return result
    except (KeyError, OSError, ValueError, SystemExit) as error:
        parser.error(str(error))


if __name__ == '__main__':
    raise SystemExit(main())
