#!/usr/bin/env python3
"""List pooled pull alternatives from the pinned core SQL as TSV.

Distances are 3D, measured from spawn points. Walk intersections estimate
proximity to route chords. Effects are candidates for checking in game.
"""
import argparse
import csv
import math
import re
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path

import plan_scout as scout
from plan_pull_reach import PACK_RADIUS_YD, inside_interval
from test_plan_rows_forever import shipped

PIN = Path(__file__).resolve().parents[1] / 'PINNED_CORE'
TABLES = r'creature|pool_template|pool_members'
WRITES = re.compile(rf'^[ \t]*(?:(?:INSERT(?: IGNORE)?|REPLACE) INTO|DELETE FROM) `?({TABLES})`?\s+', re.M | re.I)
SQL_TOKEN = re.compile(r"'(?:\\.|''|[^'\\])*'|/\*.*?\*/|--[^\n]*|[();,]", re.S)
DEFAULT_COLUMNS = {
    'creature': ('guid', 'id', 'map', 'zoneid', 'areaid', 'spawndifficulties', 'phaseuseflags', 'phaseid',
                 'phasegroup', 'terrainswapmap', 'modelid', 'equipment_id', 'position_x', 'position_y', 'position_z'),
    'pool_template': ('entry', 'max_limit'),
    'pool_members': ('type', 'spawnid', 'poolspawnid'),
}
REMOVE = re.compile(r'(guid|entry|spawnid|poolspawnid)`?\s*(?:=\s*(\d+)|IN\s*\(([\d,\s]+)\)|BETWEEN\s+(\d+)\s+AND\s+(\d+))',
                    re.I)
COPY = re.compile(r'SELECT\s+(\d+),\s*(\d+),.*?FROM `creature` WHERE `guid`\s*=\s*(\d+)\s+AND `id`\s*=\s*(\d+)',
                  re.S | re.I)


def value_rows(values):
    fields = []
    start = None
    for token in SQL_TOKEN.finditer(values):
        if token[0] == '(':
            fields, start = [], token.end()
        elif start is not None and token[0] in (',', ')'):
            fields.append(values[start:token.start()].strip(" '\t\n"))
            start = token.end()
            if token[0] == ')':
                yield fields
                start = None


def core_sql(core):
    git = ['git', '-C', core]
    revision = PIN.read_text().strip()
    paths = subprocess.check_output(git + ['grep', '-il', '-E',
        r'^(INSERT( IGNORE)? INTO|REPLACE INTO|DELETE FROM) `?(creature|pool_template|pool_members)`?[ (]',
        revision, '--', 'sql/updates/world', 'sql/custom/world'], text=True).splitlines()
    paths.sort(key=lambda path: ('/custom/' in path, path))
    with subprocess.Popen(git + ['cat-file', '--batch'], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as batch:
        for path in paths:
            batch.stdin.write(path.encode() + b'\n')
            batch.stdin.flush()
            size = int(batch.stdout.readline().split()[-1])
            yield batch.stdout.read(size).decode(errors='replace')
            batch.stdout.read(1)


def use_stacked_spawns(sql, creatures, members):
    stacked = re.search(r'INSERT INTO `dlrand_stack_\d+` .*?WHERE n\.`guid` BETWEEN (\d+) AND (\d+)', sql, re.S)
    if not stacked:
        return
    copies = range(int(stacked[1]), int(stacked[2]) + 1)
    unpooled = defaultdict(list)
    for guid, (entry, map_id, point) in creatures.items():
        if guid not in copies and guid not in members:
            unpooled[entry, map_id].append((guid, point))
    for guid in copies:
        if guid not in creatures or guid not in members:
            continue
        entry, map_id, point = creatures[guid]
        matches = (old for old, at in unpooled[entry, map_id] if all(abs(a - b) < 0.01 for a, b in zip(at, point)))
        original = min(matches, default=None)
        if original is not None:
            members[original] = members.pop(guid)
            del creatures[guid]


def pool_places(sources, maps):
    creatures, limits, members, parents = {}, {}, {}, {}
    for sql in sources:
        skip = set(map(int, re.findall(r'INTO `dlrand_skip_\d+` \(`pool`\) VALUES \((\d+)\)', sql)))
        original = Counter(members.values()) if 'dlrand_orig_' in sql else {}
        for match in WRITES.finditer(sql):
            table = match[1].lower()
            end = next((token.start() for token in SQL_TOKEN.finditer(sql, match.end()) if token[0] == ';'), len(sql))
            statement = sql[match.end():end]
            verb = match[0].lstrip().upper()
            if verb.startswith('DELETE'):
                state = {'creature': creatures, 'pool_template': limits, 'pool_members': members}[table]
                expr = REMOVE.search(statement)
                member_type = re.search(r'`?type`?\s*=\s*([02])\b', statement)
                if not expr or (table == 'pool_members' and not member_type):
                    continue
                if table == 'pool_members' and member_type[1] == '2':
                    state = parents
                field, one, many, start, end = expr.groups()
                ids = (int(one),) if one else set(map(int, many.split(','))) if many else range(int(start), int(end) + 1)
                if field.lower() == 'poolspawnid':
                    ids = [guid for guid, pool in state.items() if pool in ids]
                if isinstance(ids, range) and len(ids) > len(state):
                    ids = [guid for guid in state if guid in ids]
                for guid in ids:
                    state.pop(guid, None)
                continue
            insert = re.match(r'(?:\(([^)]*)\)\s*)?VALUES\s+(.+)', statement, re.S | re.I)
            if not insert:
                copy = COPY.search(statement) if table == 'creature' else None
                if copy:
                    guid, entry, source, expected = map(int, copy.groups())
                    if source in creatures and creatures[source][0] == expected:
                        creatures[guid] = (entry, *creatures[source][1:])
                continue
            columns, values = insert.groups()
            names = [c.strip(' `').lower() for c in columns.split(',')] if columns else DEFAULT_COLUMNS[table]
            for fields in value_rows(values):
                if len(fields) < len(names):
                    continue
                data = dict(zip(names, fields))
                if table == 'creature' and data.get('map', '').isdigit() and int(data['map']) in maps:
                    xyz = tuple(float(data['position_' + axis]) for axis in 'xyz')
                    creatures[int(data['guid'])] = (int(data['id']), int(data['map']), xyz)
                elif table == 'pool_template':
                    limits[int(data['entry'])] = int(data['max_limit'])
                elif table == 'pool_members' and data['type'] == '2':
                    parents[int(data['spawnid'])] = int(data['poolspawnid'])
                elif table == 'pool_members' and data['type'] == '0':
                    guid, pool = int(data['spawnid']), int(data['poolspawnid'])
                    if original and verb.startswith('INSERT IGNORE') and original.get(members.get(guid), 0) > 1:
                        skip.add(pool)
                    elif pool not in skip:
                        members[guid] = pool
        if skip:
            members = {guid: pool for guid, pool in members.items() if pool not in skip}
        use_stacked_spawns(sql, creatures, members)
    groups = defaultdict(list)
    for guid, pool in members.items():
        if limits.get(pool) != 1 or guid not in creatures:
            continue
        seen = {pool}
        while (parent := parents.get(pool)) not in seen and limits.get(parent) == 1:
            pool = parent
            seen.add(pool)
        groups[pool].append((pool, guid, *creatures[guid]))
    return {pool: sorted(group) for pool, group in sorted(groups.items()) if len(group) > 1}


def pull_places(map_id, steps, units, groups):
    order = sorted(steps)
    step_number = {key: index for index, key in enumerate(order, 1)}
    walks = scout._move_segments(order, steps)
    bound = defaultdict(list)
    for unit in units:
        bound[(unit['leg'], unit['seq'])].append(unit)
    names = {key: scout.listed_entries(row) | {row.get('entry', 0)} for key, row in steps.items()}
    key_text = lambda key: f'{key[0]}/{key[1]}'
    for group in groups:
        local = [place for place in group if place[3] == map_id]
        if len(local) < 2:
            continue
        places = len({place[4] for place in local})
        pool = local[0][0]
        owners = {}
        for _, guid, entry, _, point in local:
            owners[guid] = [key for key in order if steps[key]['kind'] in ('pull', 'boss', 'hold') and (
                any(u['entry'] == entry and math.dist(point, scout._spawn_xyz(u)) <= 5 for u in bound[key]) or
                (entry in names[key] and math.dist(point, scout._spawn_xyz(steps[key])) <=
                 (steps[key].get('radius') or PACK_RADIUS_YD)))]
        for key in sorted({key for keys in owners.values() for key in keys if steps[key]['kind'] == 'pull'}):
            row = steps[key]
            radius = row.get('radius') or PACK_RADIUS_YD
            flags = row.get('flags') or 0
            claimed = {guid for guid, keys in owners.items() if key in keys}
            named = ','.join(str(entry) for entry in sorted({p[2] for p in local if p[1] in claimed}))
            for _, guid, entry, _, point in local:
                distance = math.dist(point, scout._spawn_xyz(row))
                other = [key_text(k) for k in owners[guid] if k != key]
                ahead = next((k for k, (a, b) in walks.items()
                              if k > key and inside_interval(point, a, b, 15)[1] is not None), None)
                risk = []
                if flags & scout.FLAG_STAND_PULL and claimed - {guid}:
                    risk.append('stand wait')
                if guid in claimed and distance > radius:
                    risk.append('patrol wait' if row.get('patrol_wait_s') and not flags & scout.FLAG_STAND_PULL
                                else 'check pack hold')
                if not owners[guid] and ahead:
                    risk.append('loose pack')
                walk_end = round(math.dist(point, walks[ahead][1]), 2) if ahead else '-'
                yield (key_text(key), step_number[key], pool, entry, guid, places, len(local), round(distance, 2),
                       'yes' if distance <= radius else 'no', ','.join(other) or '-', key_text(ahead) if ahead else '-',
                       row.get('patrol_wait_s') or 0, row.get('timeout_s') or 0, flags, walk_end, named,
                       'yes' if guid in claimed else 'no', ', '.join(risk) or '-')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('core', help='path to the ForeverCore Git repository')
    args = parser.parse_args()
    plans = shipped()
    pools = pool_places(core_sql(args.core), {value[1] for value in plans.values()})
    writer = csv.writer(sys.stdout, delimiter='\t', lineterminator='\n')
    writer.writerow(('plan', 'leg/seq', 'step', 'pool', 'entry', 'spawn', 'places', 'choices', 'yards', 'in_radius',
                     'other_steps', 'first_walk_within_15yd', 'patrol_wait_s', 'timeout_s', 'flags', 'walk_endpoint_yd',
                     'named_entries', 'claimed_here', 'possible_effect'))
    for plan in sorted(plans):
        _, map_id, steps, units = scout.load_plan_migrations(plan)
        writer.writerows((plan, *row) for row in pull_places(map_id, steps, units, pools.values()))


if __name__ == '__main__':
    main()
