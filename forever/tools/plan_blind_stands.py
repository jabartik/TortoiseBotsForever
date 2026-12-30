#!/usr/bin/env python3
"""List the standing units of every stand-pull row that lie far from the row's stand. A read-only report.

DISTANCE ONLY. The repository holds no map files and plan_scout.py asks line of sight from a live server, so this
list does not judge sight: a unit closer than the limit can still be invisible from its stand and is not listed.

Listed: a unit of a stand-pull pull or boss row (the stand is the plain move right before it, as the run takes it)
that walks no waypoints (its own, or as a follower of a waypoint leader; patrol-role rows are left out too) and
whose spawn home is more than --yd (30) from the stand. A unit with random movement is listed and marked
`wanders`; a unit with no matched spawn is measured at the plan row's point and marked `unmatched`.

Inputs: the committed plan migrations and forever/data/plans/{spawns,formations}-mapN.tsv, through plan_scout.py.
Output (stdout), one tab-separated line per unit: plan, step (leg.seq), stand x,y,z, spawn id, entry, distance
in yards, note.

Stdlib Python only.
"""
import argparse
import collections
import sys

import plan_scout as S

WAYPOINT = 2
RANDOM = 1


def walkers(spawns, formations):
    """Spawn ids that walk waypoints: their own, or a follower of a leader that does."""
    own = {int(s['guid']) for s in spawns if int(s.get('move') or 0) == WAYPOINT}
    return own | {member for leader, member, _ai in formations if leader in own}


def plan_lines(plan, steps, units, spawns, formations, limit):
    by_entry = collections.defaultdict(list)
    for s in spawns:
        by_entry[int(s['entry'])].append(s)
    by_guid = {int(s['guid']): s for s in spawns}
    walking = walkers(spawns, formations)
    matched, _tally = S.match_plan_units(units, by_entry)
    out = []
    for u in matched:                                       # ordered by (leg, seq, idx)
        key = (u['leg'], u['seq'])
        if key not in steps or u['role'] == 'patrol':
            continue
        stand = S._live_stand(steps, key)
        if stand is None:
            continue
        spawn = by_guid.get(u['spawn_id']) if u['spawn_id'] is not None else None
        if spawn is not None and int(spawn['guid']) in walking:
            continue
        if spawn is None:
            at, sid, note = (u['x'], u['y'], u['z']), '-', 'unmatched'
        else:
            at, sid = S._spawn_xyz(spawn), str(spawn['guid'])
            note = 'wanders' if int(spawn.get('move') or 0) == RANDOM else ''
        yd = S._dist(stand, at)
        if yd > limit:
            out.append('\t'.join((plan, f'{key[0]}.{key[1]}', ','.join(f'{v:.1f}' for v in stand), sid,
                                  str(u['entry']), f'{yd:.1f}', note)))
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--yd', type=float, default=30.0, help='list units farther than this from the stand (30)')
    ap.add_argument('--tsv', default=S.DATA, help='directory of the spawn and formation lists')
    args = ap.parse_args(argv)
    import test_plan_rows_forever as T  # lazy: the committed SQL replay
    print('# distance only, no sight check (see plan_blind_stands.py)')
    print('# plan\tstep\tstand\tspawn\tentry\tyd\tnote')
    for name in sorted(T.shipped()):
        plan, map_id, steps, units = S.load_plan_migrations(name)
        try:
            spawns = S.read_spawns_tsv(args.tsv, map_id)
        except SystemExit as err:
            print(f'# {plan}: not checked, {err}')
            continue
        formations = S.read_formations_tsv(args.tsv, map_id)
        for line in plan_lines(plan, steps, units, spawns, formations, args.yd):
            print(line)
    return 0


if __name__ == '__main__':
    sys.exit(main())
