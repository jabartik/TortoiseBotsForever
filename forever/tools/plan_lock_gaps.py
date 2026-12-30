#!/usr/bin/env python3
"""List shut-door crossings with no known opener before the crossing or on its leg."""

import argparse
from pathlib import Path

import plan_doors as doors
import test_plan_rows_forever as plans
from plan_rows_forever import read_objects


def lock_gaps(plan, rows, objects, locks, needs, units=(), map_id=0):
    candidates = [dict(entry=entry, x=x, y=y, z=z, type=0, state=1, lock=entry, centre_only=True)
                  for entry in locks for x, y, z in objects.get(entry, ())]
    lock_data = {entry: dict(key_item=key, pick=pick) for entry, (key, pick) in locks.items()}
    findings = doors.evaluate_plan(plan, map_id, rows, candidates, units, locks=lock_data,
                                   leg_needs=needs, hops=doors.read_hops(doors.DEFAULT_ROOT, plan), audit=True)
    return sorted({(plan, f['door_entry'], f['key_item'], f['pick'], f['leg'], f['seq_to']) for f in findings})


def shipped_lock_gaps(names):
    shipped = plans.shipped()
    needs = {name: doors.load_leg_needs(doors.DEFAULT_ROOT, name) for name in shipped}
    locks = {n['object']: (n['item'], n['pick']) for rows in needs.values() for n in rows
             if n['mode'] == 2 and (n['item'] or n['pick'])}
    objects = {}
    for name in names:
        map_id = int(shipped[name][1])
        spawn_file = Path(doors.DEFAULT_ROOT) / 'forever/data/plans' / f'spawns-map{map_id}.tsv'
        if map_id not in objects:
            objects[map_id] = read_objects(map_id) if spawn_file.is_file() else {}
            if not spawn_file.is_file():
                print(f'Missing spawn list for map {map_id}')
        rows, units = plans.final_plan(name)
        yield from lock_gaps(name, rows, objects[map_id], locks, needs[name], units, map_id)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--doors-tsv', help='world door list for a full audit')
    parser.add_argument('--lock-dbc', help='lock data for the world door list')
    parser.add_argument('--core', help='local core scripts for identifying earlier openers')
    parser.add_argument('--display-boxes', help='door model bounds for the world door list')
    args = parser.parse_args()
    if bool(args.doors_tsv) != bool(args.lock_dbc) or (args.core and not args.doors_tsv):
        parser.error('provide --doors-tsv and --lock-dbc together, with --core for script checks')
    shipped = plans.shipped()
    print(f'Plan count {len(shipped)}')
    if not args.doors_tsv:
        print('Using shipped key rules and spawn centres. Other doors and script openers are unknown.')
        for plan, entry, item, pick, leg, seq in shipped_lock_gaps(sorted(shipped)):
            print(f'{plan} door {entry} key {item} Lockpicking {pick} leg {leg} seq {seq}')
        return
    world = doors.load_doors_tsv(args.doors_tsv)
    locks = doors.parse_lock_dbc(args.lock_dbc)
    boxes = doors.read_display_boxes(args.display_boxes)
    core = doors.CoreScripts(args.core) if args.core else None
    if not core:
        print('Script openers are unknown without --core.')
    for name, (_, map_id) in sorted(shipped.items()):
        map_id = int(map_id)
        if map_id not in world:
            print(f'{name} missing door list for map {map_id}')
            continue
        rows, units = plans.final_plan(name)
        candidates = world[map_id]
        openers = core.openers(map_id, [d['entry'] for d in candidates if d['type'] == 0]) if core else {}
        hits = doors.evaluate_plan(name, map_id, rows, candidates, units, boxes, locks, openers,
                                   leg_needs=doors.load_leg_needs(doors.DEFAULT_ROOT, name),
                                   hops=doors.read_hops(doors.DEFAULT_ROOT, name), audit=True)
        for hit in hits:
            if hit['verdict'] != 'OPENED BY SCRIPT':
                print('{plan} door {door_entry} key {key_item} Lockpicking {pick} leg {leg} seq {seq_to}'
                      ' [{verdict}]'.format(**hit))


if __name__ == '__main__':
    main()
