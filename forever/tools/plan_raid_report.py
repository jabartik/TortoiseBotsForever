#!/usr/bin/env python3
"""Write one Markdown report per shipped raid plan, or report on named plans."""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re
import sys

import plan_pull_reach
import plan_rest_points
import plan_scout as S
import plan_scout_all as A
import test_plan_rows_forever as T
from plan_clearance import MAP_OPTIONS

LIMITS = 'The report cannot verify line of sight, terrain height or scripted behavior.'
CHECK_LABELS = {
    'C6': 'pull wakes a second group',
    'C1': 'no such spawn',
    'C2': 'step point is near a live group',
    'C3': 'rest or stand is near a live group',
    'C8': 'stand is too far from a listed creature',
    'C9': 'walk to the stand passes a live group',
    'C10': 'patrol wanders away from the pull point',
    'C11': 'pull may miss a target without a fixed spawn',
    'C12': 'boss fight beside another group',
}


def group_sizes():
    header = Path(S.ROOT) / 'src' / 'host' / 'TbGroupFinderPure.h'
    sizes = defaultdict(dict)
    for map_id, size, name in re.findall(r'\{\s*\d+, (\d+), \d+, \d+, (\d+), ActivityKind::\w+, "([^"]+)"',
                                         header.read_text(encoding='utf-8')):
        sizes[int(map_id)][name.lower().replace(' ', '_')] = int(size)
    return sizes


def look_first(findings, boss_steps, names):
    boss_steps = set(boss_steps)

    def rank(finding):
        before_boss = finding.severity == 'hit' and finding.step + 1 in boss_steps
        priority = {'C6': 0, 'C1': 1}.get(finding.check, 2)
        distance = finding.value_yd if finding.value_yd != '' else float('inf')
        return (not before_boss, priority, distance, finding.step, finding.check, finding.severity,
                finding.spawns, finding.units, finding.detail)

    places = []
    by_spawn = defaultdict(list)
    for finding in sorted(findings, key=lambda f: f.step):
        if finding.severity not in ('hit', 'warn'):
            continue
        identity = A.finding_key(finding)[4]
        if identity.startswith('spawn:'):
            previous = by_spawn[finding.plan, identity]
            if previous and finding.step <= previous[-1][-1].step + 1:
                previous[-1].append(finding)
                continue
            place = [finding]
            previous.append(place)
        else:
            place = [finding]
        places.append(place)

    ranked = sorted(((min(place, key=rank), place) for place in places), key=lambda item: rank(item[0]))
    return [place_line(finding, place, names) for finding, place in ranked[:15]]


def place_line(finding, place, names):
    identity = A.finding_key(finding)[4]
    kind, number = identity.split(':', 1) if ':' in identity else ('', '')
    entry = number
    if kind == 'spawn':
        entry = next(token.split(':')[1].split('@')[0] for token in finding.spawns.split(',')
                     if token.startswith(number + ':'))
    elif not entry and finding.check == 'C12':
        match = re.search(r'\bentry (\d+)', finding.detail)
        entry = match[1] if match else ''
    creature = names.get(entry) or (f'creature {entry}' if entry else 'creature unknown')
    description = CHECK_LABELS[finding.check]
    if finding.check == 'C1' and finding.spawns:
        if finding.severity == 'hit':
            description = 'no matching spawn at the listed point'
        elif ' taken by ' in finding.detail:
            description = 'another unit row matched this spawn'
        else:
            description = 'listed unit is offset from its spawn'
    where = f'Step {finding.step}'
    if place[0].step != place[-1].step:
        where = f'Steps {place[0].step}–{place[-1].step}, showing step {finding.step}'
    distance = 'distance unavailable' if finding.value_yd == '' else f'{finding.value_yd:.1f} yd'
    step_kind = finding.kind.replace('_', ' ')
    return (f'- {where} (leg {finding.leg}, row {finding.seq}, {step_kind}, {finding.severity}) — '
            f'{description}, {distance}, {creature}.')


def compare_known(plan, findings, known):
    checks, recorded, _ = known
    previous = Counter({key: count for key, count in recorded.items() if key[0] == plan})
    hits = Counter(A.finding_key(finding) for finding in findings
                   if finding.severity == 'hit' and finding.check in checks)
    new, _, _, _, _, matched = A.compare_hits(hits, previous, {}, {})
    by_leg = Counter()
    for (_, key), count in matched.items():
        by_leg[key[1]] += count
    return by_leg, sum(new.values())


def check_summaries(plan, map_id, steps, units, inputs, findings, movement):
    if inputs is None:
        return [f'- {check} — not checked (no spawn list)' for check in ('Rest points', 'Pull reach', 'Boss proximity')]
    spawns, paths, formations = inputs
    ignores = MAP_OPTIONS.get(map_id, {}).get('neutral', ())
    rests = Counter(row['verdict'] for row in
                    plan_rest_points.rest_rows(plan, steps, units, spawns, formations, ignore_entries=ignores))
    pulls = Counter(row['verdict'] for row in
                    plan_pull_reach.pull_reach(plan, steps, units, spawns, paths, formations, movement))
    rest_total = rests.total() - rests['no-point']
    rest_result = 'not checked (no rest points with a position)'
    if rest_total:
        rest_near = rests['pack-at-point'] + rests['pack-on-way']
        rest_result = f'{rest_near} of {rest_total} rests too close to a group'
        if rests['no-point']:
            rest_result += f", {rests['no-point']} not checked (missing position)"
    pull_unknown = pulls['check'] + pulls['nobody']
    pull_total = pulls.total() - pull_unknown
    pull_result = 'not checked (no pulls with reach data)'
    if pull_total:
        pull_result = f"{pulls['far']} of {pull_total} pulls out of reach"
        if pull_unknown:
            pull_result += f', {pull_unknown} not checked (missing spawn or movement data)'
    boss_result = 'not checked (no boss steps)'
    if any(row['kind'] == 'boss' and S.row_allowed(row, S.DEFAULTS['faction']) for row in steps.values()):
        boss = Counter(f.severity for f in findings if f.check == 'C12')
        boss_result = (f"{boss['hit']} {'hit' if boss['hit'] == 1 else 'hits'}, "
                       f"{boss['warn']} {'warning' if boss['warn'] == 1 else 'warnings'}")
    return [f'- Rest points — {rest_result}', f'- Pull reach — {pull_result}', f'- Boss proximity — {boss_result}']


def make_report(plan, map_id, steps, units, data, size, names, known):
    thresholds = dict(S.DEFAULTS, assist_radius=S.read_conf_assist_radius(''))
    movement = S.read_movement_tsv('')
    inputs, findings = None, []
    if (data / f'spawns-map{map_id}.tsv').is_file():
        spawns = S.read_spawns_tsv(data, map_id)
        if spawns:
            inputs = spawns, S.read_paths_tsv(data, map_id), S.read_formations_tsv(data, map_id)
            findings, _ = S.scout(plan, map_id, steps, units, *inputs, thresholds)

    legs = Counter(leg for leg, _ in steps)
    kinds = Counter(row['kind'] for row in steps.values())
    bosses = {index: key[0] for index, key in enumerate(sorted(steps))
              if steps[key]['kind'] == 'boss' and S.row_allowed(steps[key], thresholds['faction'])}
    boss_legs = set(bosses.values())
    size_text = f'{size} players' if size else 'group size unknown'
    boss_label = 'boss' if kinds['boss'] == 1 else 'bosses'
    lines = [f'# {plan}', '', f'Map {map_id} • {size_text} • {len(steps)} steps • {len(legs)} legs • '
             f"{kinds['pull']} pulls • {kinds['boss']} {boss_label}", '', LIMITS, '']
    if inputs is None:
        lines.append('- Spawn-based checks — not checked (no spawn list).')
    else:
        checks = ', '.join(f'{label} ({check})' for check, label in CHECK_LABELS.items() if check != 'C12' or bosses)
        lines.extend([f'- Offline checks run — {checks}.',
                      '- Patrol reach (C10) uses recorded waypoints and estimates. Full movement data is unavailable.'])
    lines.extend(['- Floor, liquid and walking routes (C2 and C7) — not checked (no walking map).',
                  '- Line of sight and live shot checks (C5) — not checked (no live map).',
                  '- Patrol lanes (C4) — not checked (disabled in the default scout).', '', '## Look at these first', ''])
    places = look_first(findings, bosses, names)
    lines += places or ['No hits or warnings from the checks that ran.' if inputs else 'not checked (no spawn list).']

    known_by_leg, new = compare_known(plan, findings, known) if inputs and known else (Counter(), None)
    counts = Counter((f.leg, f.check, f.severity) for f in findings)
    for leg, count in sorted(legs.items()):
        lines.extend(['', f'## Leg {leg}', '', f'Steps in this leg — {count}', '',
                      '| Check | Hits | Infos |', '| --- | ---: | ---: |'])
        if inputs:
            for check, label in CHECK_LABELS.items():
                hits, infos = counts[leg, check, 'hit'], counts[leg, check, 'info']
                if check == 'C12' and leg not in boss_legs:
                    hits = infos = 'not checked (no boss steps)'
                elif infos and not hits:
                    hits = '—'
                lines.append(f'| {label} | {hits} | {infos} |')
        else:
            missing = 'not checked (no spawn list)'
            lines.append(f'| All checks | {missing} | {missing} |')
        known_count = known_by_leg[leg] if new is not None else 'not checked'
        lines.append(f'| Known hits | {known_count} | — |')

    lines.extend(['', '## Other offline checks', ''])
    lines.extend(check_summaries(plan, map_id, steps, units, inputs, findings, movement))
    last = f'New findings against scout-known.tsv — {new}'
    if inputs is None:
        last = 'New findings — not checked (no spawn list)'
    elif known is None:
        last = 'New findings — not checked (no scout-known.tsv)'
    return '\n'.join([*lines, '', last, ''])


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, epilog=LIMITS)
    parser.add_argument('--plan', action='extend', nargs='+', metavar='NAME', help='select shipped plans, repeatable')
    parser.add_argument('--out', type=Path, default=Path('.'), metavar='DIR', help='report directory (default .)')
    args = parser.parse_args(argv)
    shipped = T.shipped()
    data = Path(S.DATA)
    selected = set(args.plan or ())
    unknown = selected - shipped.keys()
    if unknown:
        parser.error('unknown shipped plan: ' + ', '.join(sorted(unknown)))
    if not selected:
        raids = A.raid_maps(data)
        selected = {name for name, (_, map_id) in shipped.items() if map_id in raids}

    known_path = data / 'scout-known.tsv'
    known = A.read_known(known_path) if known_path.is_file() else None
    names_path = Path(S.ROOT).parent / 'data' / 'boss' / 'names.json'
    creatures = json.loads(names_path.read_text(encoding='utf-8'))['creatures']
    names = {entry: record['name'] for entry, record in creatures.items()}
    sizes = group_sizes()
    args.out.mkdir(parents=True, exist_ok=True)
    for name in sorted(selected):
        plan, map_id, steps, units = S.load_plan_migrations(name)
        sizes_for_map = sizes.get(map_id, {})
        capacities = set(sizes_for_map.values())
        size = capacities.pop() if len(capacities) == 1 else sizes_for_map.get(plan)
        report = make_report(plan, map_id, steps, units, data, size, names, known)
        (args.out / f'{plan}.md').write_text(report, encoding='utf-8')
    return 0


if __name__ == '__main__':
    sys.exit(main())
