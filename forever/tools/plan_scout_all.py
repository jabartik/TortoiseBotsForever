#!/usr/bin/env python3
"""Scout the shipped plans offline and compare hits with the known findings."""
import argparse
from collections import Counter, defaultdict, deque
import csv
from decimal import Decimal
import json
from pathlib import Path
import re
import sys
import tempfile
import time

import plan_scout as S
import test_plan_rows_forever as T

OLD_KNOWN_HEADER = ('plan', 'leg', 'seq', 'check', 'spawn_or_entry', 'count')
KNOWN_HEADER = (*OLD_KNOWN_HEADER, 'value_yd')
CHECKS_PREFIX = '# checks\t'
WORSE_YD = Decimal('2.0')
# Unlisted offline checks treat a shorter distance to danger as worse.
DISTANCE_DIRECTION = {
    'C1': 1,  # Missing unit to its nearest spawn, if one exists.
    'C8': 1,  # Stand to unit home.
    'C10': 1,  # Pull point to the farthest reach of a walker.
    'C13': 1,  # Pull point to the farthest listed unit outside the band.
}


def raid_maps(data):
    maps = set()
    for path in (data / 'reference').glob('*.json'):
        record = json.loads(path.read_text(encoding='utf-8'))
        if record['group'] == 'raid':
            maps.add(int(record['map']))
    return maps


def finding_key(finding):
    spawns = finding.spawns.split(',')
    if finding.spawns:
        # C6 lists the pull target first and the uncleared spawn second.
        target = spawns[1] if finding.check == 'C6' else spawns[0]
        identity = 'spawn:' + target.split(':', 1)[0]
    else:
        # A missing C1 spawn names the failing entry in the detail, among all the step's units.
        entry = re.match(r'entry (\d+)\b', finding.detail) if finding.check == 'C1' else None
        entry = entry or re.fullmatch(r'\d+:(\d+)', finding.units)
        identity = f'entry:{entry[1]}' if entry else '-'
    return finding.plan, finding.leg, finding.seq, finding.check, identity


def record_distance(distances, key, value):
    worst = max if DISTANCE_DIRECTION.get(key[3], -1) > 0 else min
    distances[key] = worst(value, distances.get(key, value))


def read_known(path):
    with path.open(encoding='utf-8', newline='') as file:
        first = file.readline().rstrip('\r\n')
        rows = csv.reader(file, delimiter='\t')
        header = tuple(next(rows, ()))
        if not first.startswith(CHECKS_PREFIX) or header not in (OLD_KNOWN_HEADER, KNOWN_HEADER):
            raise ValueError(f'{path.name} has an invalid header')
        checks = set(first[len(CHECKS_PREFIX):].split('\t'))
        hits = Counter()
        has_distances = header == KNOWN_HEADER
        distances = {}
        for row in rows:
            plan, leg, seq, check, identity, count, value = row if has_distances else [*row, '']
            key = (plan, int(leg), int(seq), check, identity)
            hits[key] += int(count)
            if value:
                record_distance(distances, key, Decimal(value))
    return checks, hits, distances if has_distances else None


def write_known(path, checks, hits, distances):
    with tempfile.TemporaryDirectory(dir=path.parent) as directory:
        draft = Path(directory) / path.name
        with draft.open('w', encoding='utf-8', newline='') as file:
            file.write(CHECKS_PREFIX + '\t'.join(sorted(checks)) + '\n')
            rows = csv.writer(file, delimiter='\t', lineterminator='\n')
            rows.writerow(KNOWN_HEADER)
            for key, count in sorted(hits.items()):
                value = f'{distances[key]:.2f}' if key in distances else ''
                rows.writerow((*key, count, value))
        draft.replace(path)


def print_known_notes(path):
    notes = path.with_name('known-notes.md')
    if notes.is_file():
        print(f'Known findings review: {notes}', file=sys.stderr)


def compare_hits(hits, known_hits, distances, known_distances):
    new = hits - known_hits
    gone = known_hits - hits
    anonymous_balance = Counter()
    for key in new.keys() | gone.keys():
        if key[4] == '-':
            anonymous_balance[key[:2] + key[3:]] += new[key] - gone[key]
    by_identity = defaultdict(deque)
    for key in sorted(gone):
        identity = key[:2] + key[3:]
        if not anonymous_balance[identity]:
            by_identity[identity].append(key)

    moved = {}
    for key in sorted(new):
        candidates = by_identity[key[:2] + key[3:]]
        while new[key] and candidates:
            old = candidates[0]
            count = min(new[key], gone[old])
            moved[old, key] = count
            new[key] -= count
            gone[old] -= count
            if not gone[old]:
                candidates.popleft()

    matched = {(key, key): count for key, count in (hits & known_hits).items()}
    matched.update(moved)
    worse = {}
    no_distance = set()
    for (old, key), count in sorted(matched.items()):
        if old not in known_distances:
            continue
        if key not in distances:
            no_distance.add(key)
        else:
            direction = DISTANCE_DIRECTION.get(key[3], -1)
            if direction * (distances[key] - known_distances[old]) >= WORSE_YD:
                worse[old, key] = count
    return +new, +gone, moved, worse, no_distance, matched


def main(argv=None):
    parser = argparse.ArgumentParser(
        description=__doc__,
        epilog='NEW, WORSE, NO DISTANCE and NOT CHECKED give exit code 1. '
               'NO DISTANCE means a matched hit lost its measurement. '
               'NOT CHECKED counts known hits in a selected plan with no spawn list. '
               'Hits without a spawn or entry move in row order when counts match within each plan, leg and check.')
    parser.add_argument('--plan', action='append', default=[], metavar='NAME', help='check a named plan, repeatable')
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--raids', action='store_true', help='check only raid plans')
    group.add_argument('--dungeons', action='store_true', help='check only dungeon plans')
    parser.add_argument('--out', type=Path, default=Path('.'), metavar='DIR', help='directory for scout-all.tsv (default .)')
    parser.add_argument('--write-known', action='store_true',
                        help='refresh checked plans, keeping the better of the stored and scanned distances')
    parser.add_argument('--accept-new', action='store_true',
                        help='record new hits and scanned distances during refresh, clearing NEW and WORSE failures')
    parser.add_argument('--times', action='store_true', help='print the elapsed time for each plan to stderr')
    args = parser.parse_args(argv)

    data = Path(S.DATA)
    known_path = data / 'scout-known.tsv'
    known_checks, known_hits, known_distances = set(), Counter(), {}
    if known_path.is_file():
        known_checks, known_hits, known_distances = read_known(known_path)
        if known_distances is None:
            print('scout-known.tsv has no value_yd column. Distance changes are skipped.')
            known_distances = {}
    elif not args.write_known:
        parser.error('scout-known.tsv is missing. Use --write-known to create it.')

    shipped = T.shipped()
    unknown = set(args.plan) - shipped.keys()
    if unknown:
        parser.error('unknown shipped plan: ' + ', '.join(sorted(unknown)))
    full = not (args.plan or args.raids or args.dungeons)
    names = sorted(set(args.plan) or shipped)
    if args.raids or args.dungeons:
        raids = raid_maps(data)
        names = [name for name in names if (shipped[name][1] in raids) == args.raids]

    findings = []
    table = []
    checked = set()
    maps = {}
    thresholds = dict(S.DEFAULTS, assist_radius=S.read_conf_assist_radius(''))
    for name in names:
        start = time.monotonic()
        plan, map_id, steps, units = S.load_plan_migrations(name)
        local = []
        status = 'not checked: no spawn list'
        if (data / f'spawns-map{map_id}.tsv').is_file():
            if map_id not in maps:
                maps[map_id] = (S.read_spawns_tsv(data, map_id), S.read_paths_tsv(data, map_id),
                                S.read_formations_tsv(data, map_id))
            local, _ = S.scout(plan, map_id, steps, units, *maps[map_id], thresholds)
            findings.extend(local)
            checked.add(plan)
            status = ''
        table.append((plan, len(steps), Counter((f.check, f.severity) for f in local), status))
        if args.times:
            print(f'{plan}\t{time.monotonic() - start:.3f}s', file=sys.stderr, flush=True)

    findings.sort(key=lambda f: (f.plan, f.leg, f.seq, f.check, tuple(map(str, f))))
    args.out.mkdir(parents=True, exist_ok=True)
    with (args.out / 'scout-all.tsv').open('w', encoding='utf-8', newline='') as file:
        rows = csv.writer(file, delimiter='\t', lineterminator='\n')
        rows.writerow(S.Finding._fields)
        rows.writerows(findings)

    hits = Counter()
    distances = {}
    for finding in findings:
        if finding.severity == 'hit':
            key = finding_key(finding)
            hits[key] += 1
            if finding.value_yd != '':
                record_distance(distances, key, Decimal(f'{finding.value_yd:.2f}'))
    checks = S.CHECK_RANK.keys() | {f.check for f in findings}
    unchecked = set(names) - checked
    not_checked = Counter()
    for key, count in known_hits.items():
        if key[0] in unchecked:
            not_checked[key[0]] += count
    # A full scan can also account for plans that were removed from the migrations.
    in_scope = checked | ({key[0] for key in known_hits} - shipped.keys() if full else set())
    previous = Counter({key: count for key, count in known_hits.items() if key[0] in in_scope})
    # Adopt new checks for all plans together so a filtered refresh cannot hide their older hits.
    adopt_checks = args.write_known and (full or not known_checks)
    saved_checks = checks if adopt_checks else known_checks
    comparable = Counter({key: count for key, count in hits.items() if key[3] in saved_checks})
    new, gone, moved, worse, no_distance, matched = compare_hits(comparable, previous, distances, known_distances)

    for key, count in sorted(new.items()):
        print('NEW', *key, count, sep='\t')
    for (old, key), count in worse.items():
        print('WORSE', *key, count, f'{known_distances[old]:.2f} -> {distances[key]:.2f}', sep='\t')
    for key in sorted(no_distance):
        print('NO DISTANCE', *key, sep='\t')
    for plan, count in sorted(not_checked.items()):
        print('NOT CHECKED', plan, count, sep='\t')
    for (old, key), count in moved.items():
        print('MOVED', *key[:2], f'{old[2]} -> {key[2]}', *key[3:], count, sep='\t')
    for label, counts in (('GONE', gone), ('new check, not compared', hits - comparable)):
        for key, count in sorted(counts.items()):
            print(label, *key, count, sep='\t')

    result = int(bool(new or worse))
    if args.write_known:
        kept = known_hits - previous
        saved_distances = {**known_distances, **distances}
        for old, key in matched:
            if old in known_distances and (not args.accept_new or key not in distances):
                best = min if DISTANCE_DIRECTION.get(key[3], -1) > 0 else max
                value = known_distances[old]
                saved_distances[key] = best(saved_distances.get(key, value), value)
        if args.accept_new:
            result = 0
        else:
            comparable -= new
            if result:
                refused = sum(new.values()) + sum(worse.values())
                print(f'Did not accept {refused} new or worse hits. Use --accept-new to record them.')
        write_known(known_path, saved_checks, kept + comparable, saved_distances)
    elif moved or gone:
        print('Use --write-known to refresh scout-known.tsv.')

    checks = sorted(checks, key=lambda check: (S.CHECK_RANK.get(check, len(S.CHECK_RANK)), check))
    print('plan', 'steps', *(f'{check} hit/warn' for check in checks), 'status', sep='\t')
    for plan, steps, counts, status in table:
        cells = ['-' if status else f"{counts[check, 'hit']}/{counts[check, 'warn']}" for check in checks]
        print(plan, steps, *cells, status, sep='\t')
    print_known_notes(known_path)
    return 1 if no_distance or not_checked else result


if __name__ == '__main__':
    sys.exit(main())
