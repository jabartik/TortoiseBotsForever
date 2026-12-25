#!/usr/bin/env python3
"""Scout the shipped plans offline and compare hits with the known findings."""
import argparse
from collections import Counter
import csv
import json
from pathlib import Path
import re
import sys
import tempfile
import time

import plan_scout as S
import test_plan_rows_forever as T

KNOWN_HEADER = ('plan', 'leg', 'seq', 'check', 'spawn_or_entry', 'count')
CHECKS_PREFIX = '# checks\t'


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


def read_known(path):
    with path.open(encoding='utf-8', newline='') as file:
        first = file.readline().rstrip('\r\n')
        rows = csv.reader(file, delimiter='\t')
        if not first.startswith(CHECKS_PREFIX) or tuple(next(rows, ())) != KNOWN_HEADER:
            raise ValueError(f'{path.name} has an invalid header')
        checks = set(first[len(CHECKS_PREFIX):].split('\t'))
        hits = Counter()
        for plan, leg, seq, check, identity, count in rows:
            hits[plan, int(leg), int(seq), check, identity] += int(count)
    return checks, hits


def write_known(path, checks, hits):
    with tempfile.TemporaryDirectory(dir=path.parent) as directory:
        draft = Path(directory) / path.name
        with draft.open('w', encoding='utf-8', newline='') as file:
            file.write(CHECKS_PREFIX + '\t'.join(sorted(checks)) + '\n')
            rows = csv.writer(file, delimiter='\t', lineterminator='\n')
            rows.writerow(KNOWN_HEADER)
            rows.writerows((*key, count) for key, count in sorted(hits.items()))
        draft.replace(path)


def compare_hits(hits, known_hits, known_checks):
    comparable = Counter({key: count for key, count in hits.items() if key[3] in known_checks})
    new = comparable - known_hits
    gone = known_hits - comparable
    for label, counts in (('NEW', new), ('GONE', gone), ('new check, not compared', hits - comparable)):
        for key, count in sorted(counts.items()):
            print(label, *key, count, sep='\t')
    if gone:
        print('Use --write-known to refresh scout-known.tsv.')
    return int(bool(new))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--plan', action='append', default=[], metavar='NAME', help='check a named plan, repeatable')
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--raids', action='store_true', help='check only raid plans')
    group.add_argument('--dungeons', action='store_true', help='check only dungeon plans')
    parser.add_argument('--out', type=Path, default=Path('.'), metavar='DIR', help='directory for scout-all.tsv (default .)')
    parser.add_argument('--write-known', action='store_true', help='refresh the known hits for the checked plans')
    parser.add_argument('--times', action='store_true', help='print the elapsed time for each plan to stderr')
    args = parser.parse_args(argv)

    data = Path(S.DATA)
    known_path = data / 'scout-known.tsv'
    known_checks, known_hits = set(), Counter()
    if known_path.is_file():
        known_checks, known_hits = read_known(known_path)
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

    hits = Counter(finding_key(f) for f in findings if f.severity == 'hit')
    checks = S.CHECK_RANK.keys() | {f.check for f in findings}
    # A full scan can also account for plans that were removed from the migrations.
    in_scope = checked | ({key[0] for key in known_hits} - shipped.keys() if full else set())
    previous = Counter({key: count for key, count in known_hits.items() if key[0] in in_scope})
    if args.write_known:
        kept = known_hits - previous
        # Adopt new checks for all plans together so a filtered refresh cannot hide their older hits.
        saved_checks = checks if full or not known_checks else known_checks
        saved_hits = Counter({key: count for key, count in hits.items() if key[3] in saved_checks})
        write_known(known_path, saved_checks, kept + saved_hits)
        result = 0
    else:
        result = compare_hits(hits, previous, known_checks)

    checks = sorted(checks, key=lambda check: (S.CHECK_RANK.get(check, len(S.CHECK_RANK)), check))
    print('plan', 'steps', *(f'{check} hit/warn' for check in checks), 'status', sep='\t')
    for plan, steps, counts, status in table:
        cells = ['-' if status else f"{counts[check, 'hit']}/{counts[check, 'warn']}" for check in checks]
        print(plan, steps, *cells, status, sep='\t')
    return result


if __name__ == '__main__':
    sys.exit(main())
