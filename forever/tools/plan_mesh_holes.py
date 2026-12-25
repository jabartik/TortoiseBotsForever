#!/usr/bin/env python3
"""Feed consecutive dungeon plan rows to the offline Detour checker."""
import argparse
import datetime
import math
import re
import subprocess
from pathlib import Path

import plan_scout

HERE = Path(__file__).resolve().parent
KNOWN = HERE.parent / 'data' / 'plans' / 'known-mesh-holes.tsv'


def read_point(values):
    point = tuple(float(value) for value in values)
    if len(point) != 3 or any(not math.isfinite(value) for value in point):
        raise ValueError('expected three finite coordinates')
    return point


def load_known(path):
    known = {}
    for number, line in enumerate(path.read_text(encoding='utf-8').splitlines(), 1):
        if not line.strip() or line.startswith('#'):
            continue
        try:
            plan, start, end, start_xyz, end_xyz, day, reason = line.split('\t')
            key = (plan, start, end, read_point(start_xyz.split(',')), read_point(end_xyz.split(',')))
            if (not re.fullmatch(r'[A-Za-z0-9_]+', plan) or not re.fullmatch(r'\d+:\d+', start)
                    or not re.fullmatch(r'\d+:\d+', end) or not reason.strip() or key in known
                    or datetime.date.fromisoformat(day).isoformat() != day):
                raise ValueError('invalid or duplicate known hop')
        except ValueError as error:
            raise ValueError(f'{path}:{number}: {error}') from error
        known[key] = (day, reason)
    return known


def hop_lines(plan, map_id, steps, known):
    if not re.fullmatch(r'[A-Za-z0-9_]+', plan) or map_id < 0 or not steps:
        raise ValueError('expected a named plan with a map and route rows')
    points = []
    for (leg, seq), row in sorted(steps.items()):
        point = read_point(row[axis] for axis in 'xyz')
        points.append((f'{leg}:{seq}', point))
    for (start, a), (end, b) in zip(points, points[1:]):
        line = ' '.join(map(str, (map_id, plan, start, end, *a, *b)))
        proof = known.get((plan, start, end, a, b))
        yield '\t'.join((line, *proof)) if proof else line


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--plan', help='plan name from the shipped migrations')
    source.add_argument('--dump-plan', type=Path, help='SQL dump for a single plan')
    parser.add_argument('--mmaps', required=True, help='directory containing the walking map files')
    parser.add_argument('--checker', default='./plan_mesh_holes', help='path to the built checker')
    parser.add_argument('--known', type=Path, default=KNOWN, help='TSV of hops that passed a run')
    args = parser.parse_args(argv)
    try:
        if args.dump_plan:
            plan, map_id, steps, _ = plan_scout.load_plan_dump(args.dump_plan)
        else:
            plan, map_id, steps, _ = plan_scout.load_plan_migrations(args.plan)
        lines = '\n'.join(hop_lines(plan, map_id, steps, load_known(args.known)))
        return subprocess.run([args.checker, args.mmaps], input=lines, text=True).returncode
    except (KeyError, OSError, ValueError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    raise SystemExit(main())
