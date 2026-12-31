#!/usr/bin/env python3
"""Audit shipped pull rows for walking spawns before enabling LeaveFarPatroller."""
import argparse
import math
import re
from collections import Counter, defaultdict
from pathlib import Path

from forever_instances import _boss_tables
from plan_doors import CoreScripts, load_leg_needs, load_loot_mysql, load_script_entries_mysql
from plan_scout import (DATA, FLAG_STAND_PULL, PATROL_SEE_YD, SPAWN_OWN_TOL_YD, STAND_PATROL_SEE_YD,
                        Walks, _spawn_xyz, is_hostile, listed_entries, load_plan_migrations, load_spawns_mysql,
                        match_plan_units, read_formations_tsv, read_movement_tsv, read_paths_tsv, read_spawns_tsv,
                        row_allowed)
from test_plan_rows_forever import (ROUTE_BACKUP_MIGRATIONS, _parse_insert_rows, _sql_file_statements, _statement_plan,
                                    shipped)


ROOT = Path(__file__).resolve().parents[2]
FIGHTS = {'pull', 'boss'}
ROUTE_GATES = {'open', 'open_proof', 'wait_object', 'use_on'}
PLAIN = {'pull', 'move', 'move_direct', 'move_hop_exact', 'rest', 'use_item', 'use_item_at'}
NEAR_GATES = ROUTE_GATES | {'hold', 'wait_clear', 'gossip', 'quest', 'loot', 'ritual', 'move_direct',
                           'move_hop_exact', 'boss'}
DEFAULT_RADIUS = {'pull': 15, 'boss': 30, 'hold': 30}
NO_DEFER = 1024  # DungeonPlanPolicy.h: kPlanFlagNoDefer
COLUMNS = ('plan', 'leg', 'seq', 'step', 'entry', 'spawn', 'far_yd', 'verdict', 'reason')
CPP_NUMBER = r'\b(0[xX][0-9a-fA-F]+|\d+)(?:[uUlL]{1,3})?\b'


def row_entries(row):
    return (listed_entries(row) | {int(row.get('entry') or 0)}) - {0}


def row_radius(row):
    return float(row.get('radius') or DEFAULT_RADIUS.get(row['kind'], 40))


def cpp_int(token):
    return int(token, 16 if token.lower().startswith('0x') else 10)


def load_shipped_metadata(directory):
    """Read the boss entries and plan-wide kill lists from the shipped SQL in migration order."""
    bosses, kill_first = defaultdict(set), {}
    for path in sorted(Path(directory).glob('*.sql')):
        if path.name in ROUTE_BACKUP_MIGRATIONS:
            continue
        sql, statements = _sql_file_statements(path)
        if 'ai_dungeon_boss' not in sql and 'kill_first' not in sql:
            continue
        for stmt in statements:
            if re.match(r'^INSERT(?: IGNORE)? INTO `ai_dungeon_(?:plan|boss)`\s*\(', stmt, re.I):
                table, _, rows = _parse_insert_rows(stmt, path.name)
                for row in rows:
                    if table == 'ai_dungeon_boss':
                        bosses[row['map']].add(row['entry'])
                    else:
                        kill_first[row['plan']] = listed_entries({'entries': row.get('kill_first')})
            elif stmt.lower().startswith('delete from `ai_dungeon_boss`'):
                for map_id, entry in re.findall(r'\((\d+),\s*(\d+)\)', stmt):
                    bosses[int(map_id)].discard(int(entry))
                match = re.search(r'`map`\s*=\s*(\d+).*?`entry`\s+IN\s*\(([\d,\s]+)\)', stmt, re.I | re.S)
                if match:
                    bosses[int(match[1])].difference_update(map(int, match[2].split(',')))
            elif stmt.lower().startswith('update `ai_dungeon_plan`'):
                match = re.search(r"`kill_first`\s*=\s*'([\d, ]*)'", re.split(r'\bWHERE\b', stmt, 1, flags=re.I)[0])
                if match and (plan := _statement_plan(stmt)):
                    kill_first[plan] = listed_entries({'entries': match[1]})
    return bosses, kill_first


def script_references(core, map_id, entries):
    """Find walker references, boss entries and whether any map sources were available."""
    sources, bosses, constants = {}, set(), {}
    texts = {}
    for file in core.files_for_map(map_id):
        path = Path(file)
        code = re.sub(r'/\*.*?\*/|//[^\n]*', '', path.read_text(encoding='utf-8', errors='replace'), flags=re.S)
        texts[path.relative_to(core.core).as_posix()] = code
        definitions = re.findall(r'\b([A-Za-z_]\w*)\s*=\s*' + CPP_NUMBER, code)
        definitions += re.findall(r'#define\s+(\w+)\s+' + CPP_NUMBER, code)
        constants.update((name, cpp_int(value)) for name, value in definitions)
    for path, code in texts.items():
        for table in _boss_tables(code, constants).values():
            bosses.update(row['entry'] for row in table)
        tokens = set(re.findall(r'\b[A-Za-z_]\w*\b', code))
        named = {cpp_int(tok) for tok in re.findall(CPP_NUMBER, code)}
        for name in tokens & core.script_entries.keys():
            named.update(entry for entry, _, kind in core.script_entries[name] if kind == 'creature')
        for entry in named & entries:
            sources.setdefault(entry, path)
    return sources, bosses, bool(texts)


def row_spawns(steps, units, by_entry, walks):
    """Match explicit unit rows, then home spawns, then patrols that pass a row naming their entry."""
    owned, unit_entries, assigned = defaultdict(set), defaultdict(set), set()
    matched, _ = match_plan_units(units, by_entry)
    for unit in matched:
        key = unit['leg'], unit['seq']
        unit_entries[key].add(unit['entry'])
        if unit['spawn_id'] is not None:
            owned[key].add(unit['spawn_id'])
            assigned.add(unit['spawn_id'])

    passing = []
    for key, row in steps.items():
        if row['kind'] not in FIGHTS:
            continue
        centre = _spawn_xyz(row)
        radius = row_radius(row)
        see = STAND_PATROL_SEE_YD if int(row.get('flags') or 0) & FLAG_STAND_PULL else PATROL_SEE_YD
        for entry in sorted(row_entries(row) - unit_entries[key]):
            for spawn in by_entry.get(entry, ()):
                guid = spawn['guid']
                if guid in assigned or not is_hostile(spawn, ()):
                    continue
                if math.dist(_spawn_xyz(spawn), centre) <= radius + SPAWN_OWN_TOL_YD:
                    owned[key].add(guid)
                    assigned.add(guid)
                    continue
                how, walker = walks.walker(spawn)
                if how in ('path', 'follow') and walker['move'] == 2:
                    if any(math.dist(point, centre) <= radius + see for point, _, _ in walks.pieces(walker)):
                        passing.append((key, guid))
    # A path can pass an earlier row on its way to the spawn's own row.
    for key, guid in passing:
        if guid not in assigned:
            owned[key].add(guid)
            assigned.add(guid)
    return owned


def step_items(row):
    kind = row['kind']
    if kind in ('open', 'open_proof', 'use_on'):
        return {int(row.get(col) or 0) for col in ('item', 'param')} - {0}
    if kind in ('use_item', 'use_item_at'):
        return {int(row.get(col) or 0) for col in ('entry', 'param')} - {0}
    return set()


def needed_items(later, needs, leg):
    return {need['item'] for need in needs if need['leg'] >= leg and need['item']} | set().union(
        *(step_items(row) for _, row in later))


def kept_reason(key, row, entry, later, bosses, boss_rows, kill_first, items, loot):
    if entry in boss_rows:
        return 'boss row'
    if entry in bosses:
        return 'boss table'
    if entry in kill_first:
        return 'kill-first'
    for item in sorted(items):
        if entry in loot.get(item, ()) or any(
                n['kind'] == 'loot' and n.get('item') == item and n.get('entry') == entry for _, n in later):
            return f'needed loot {item}'
    if int(row.get('flags') or 0) & NO_DEFER:
        return 'row cannot be deferred'
    next_fight = False
    for nkey, next_row in later:
        kind = next_row['kind']
        next_fight |= kind in FIGHTS
        if not next_fight and kind in ROUTE_GATES:
            return f'gate before next fight ({kind} {nkey[0]}/{nkey[1]})'
        if kind not in PLAIN and entry in row_entries(next_row):
            return f'named by later {kind} row {nkey[0]}/{nkey[1]}'
        if nkey[0] == key[0] and kind in NEAR_GATES:
            reach = row_radius(row) + row_radius(next_row)
            if math.dist(_spawn_xyz(row), _spawn_xyz(next_row)) <= reach:
                return f'nearby {kind} row {nkey[0]}/{nkey[1]}'
    return ''


def audit(plan, map_id, steps, units, spawns, paths, formations, *, core=None, boss_entries=(), kill_first=(),
          needs=(), loot=None, faction='horde'):
    order = sorted(steps)
    active = {key: steps[key] for key in order if row_allowed(steps[key], faction)}
    units = [u for u in units if (u['leg'], u['seq']) in active]
    by_entry = defaultdict(list)
    for spawn in spawns:
        by_entry[spawn['entry']].append(spawn)
    walks = Walks(spawns, paths, formations, read_movement_tsv(''))
    owned = row_spawns(active, units, by_entry, walks)
    boss_rows = set().union(*(row_entries(row) for row in active.values() if row['kind'] == 'boss'))
    boss_rows.update(u['entry'] for u in units if active[u['leg'], u['seq']]['kind'] == 'boss' or u.get('role') == 'boss')
    candidates = []
    for index, key in enumerate(order):
        row = active.get(key)
        if row is None or row['kind'] != 'pull':
            continue
        for guid in sorted(owned[key]):
            spawn = walks.by_guid[guid]
            how, walker = walks.walker(spawn)
            if how in ('path', 'follow') and walker['move'] == 2:
                far = max(math.dist(_spawn_xyz(row), node[1:4]) for node in paths[walker['path']])
                candidates.append((index, key, spawn['entry'], guid, far))

    entries = {candidate[2] for candidate in candidates}
    sources, core_bosses, has_map_sources = script_references(core, map_id, entries) if core else ({}, set(), False)
    bosses = core_bosses.union(boss_entries)
    findings = []
    for index, key, entry, guid, far in candidates:
        later = [(k, active[k]) for k in order[index + 1:] if k in active]
        reason = kept_reason(key, active[key], entry, later, bosses, boss_rows, kill_first,
                             needed_items(later, needs, key[0]), loot or {})
        if reason:
            verdict = 'kept'
        elif core is None:
            verdict, reason = 'unknown', 'core sources not supplied'
        elif not has_map_sources:
            verdict, reason = 'unknown', f'no core sources found for map {map_id}'
        elif entry in sources:
            verdict, reason = 'script', sources[entry]
        else:
            verdict, reason = 'free', 'no known reason to keep'
        findings.append(dict(plan=plan, leg=key[0], seq=key[1], step=index, entry=entry, spawn=guid,
                             far_yd=far, verdict=verdict, reason=reason))
    return findings


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    plans = parser.add_mutually_exclusive_group(required=True)
    plans.add_argument('--plan', help='one shipped plan')
    plans.add_argument('--all', action='store_true', help='every shipped plan')
    parser.add_argument('--core', type=Path, help='ForeverCore source tree')
    parser.add_argument('--mysql', help='mysql command for read-only world spawn, loot and script data')
    parser.add_argument('--faction', choices=('horde', 'alliance'), default='horde')
    args = parser.parse_args(argv)
    if args.core and not (args.core / 'src/server/scripts').is_dir():
        parser.error('--core must point to a tree containing src/server/scripts')
    names = sorted(shipped()) if args.all else [args.plan]
    script_entries = load_script_entries_mysql(args.mysql) if args.core and args.mysql else {}
    core = CoreScripts(args.core, script_entries) if args.core else None
    not_read = []
    if core is None:
        not_read.append('core sources')
    if not script_entries:
        not_read.append('script bindings')
    not_read.append('smart_scripts')
    coverage = f"(read: rows, spawns, paths; not read: {', '.join(not_read)})"
    bosses, kill_first = load_shipped_metadata(ROOT / 'forever/sql/world')
    maps = {}
    print('\t'.join(COLUMNS))
    for name in names:
        plan, map_id, steps, units = load_plan_migrations(name)
        if map_id not in maps:
            maps[map_id] = load_spawns_mysql(args.mysql, map_id) if args.mysql else (
                read_spawns_tsv(DATA, map_id), read_paths_tsv(DATA, map_id), read_formations_tsv(DATA, map_id))
        needs = load_leg_needs(ROOT, plan)
        items = needed_items(steps.items(), needs, 0)
        loot = {item: {row['entry'] for row in rows if row['kind'] == 'creature'}
                for item, rows in load_loot_mysql(args.mysql, items).items()} if args.mysql else {}
        findings = audit(plan, map_id, steps, units, *maps[map_id], core=core, boss_entries=bosses.get(map_id, ()),
                         kill_first=kill_first.get(plan, ()), needs=needs, loot=loot, faction=args.faction)
        for row in findings:
            print('\t'.join(f'{row[col]:.1f}' if col == 'far_yd' else str(row[col]) for col in COLUMNS))
        counts = Counter(row['verdict'] for row in findings)
        candidates = {row['entry'] for row in findings if row['verdict'] != 'kept'}
        result = 'no walker found that would be left'
        if candidates:
            entries = ', '.join(map(str, sorted(candidates)))
            counts_text = f"script {counts['script']}, unknown {counts['unknown']}, free {counts['free']}"
            result = f'not proven: {counts_text}; entries {entries}'
        print(f'# {plan}\t{len(findings)} walkers\t{result} {coverage}')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
