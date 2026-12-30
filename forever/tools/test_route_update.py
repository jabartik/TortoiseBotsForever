#!/usr/bin/env python3
"""Compare fresh and upgraded world routes and check published SQL checksums.

Run with python3 forever/tools/test_route_update.py. All migrations are visited in name
order within each pass. The test compares route rows and models the updater's per-file
connection in SQLite. --list-outside lists statements aimed at other world tables.
"""

import argparse
from contextlib import closing
from dataclasses import dataclass
import hashlib
from itertools import zip_longest
from pathlib import Path
from typing import Optional
import re
import shutil
import subprocess
import sys
import time

from test_plan_rows_forever import REPLAY_COUNTS, _split_sql_statements, _sql_file_statements
from test_route_guard import EARLY_ROUTES, G, ROUTE_TABLE, SKIP_TABLE, Replay, _full_rows

HERE = Path(__file__).resolve().parent
WORLD = HERE.parent / 'sql' / 'world'
MANIFEST = HERE / 'testdata' / 'world-v0.4.1.blobs'
PRERELEASE_MANIFEST = HERE / 'testdata' / 'world-v1.0.0-pre.1.blobs'
REQUIRED = set(G.COLUMNS) | {'ai_bot_lfg_plan', 'ai_route_skip'}
RECORD = re.compile(r'INSERT\s+INTO\s+`?ai_route_skip`?\s*\(', re.I)
WRITE = re.compile(r'(?:INSERT(?:\s+IGNORE)?\s+INTO|REPLACE\s+INTO|UPDATE|DELETE\s+FROM)\s+`?(\w+)', re.I)


@dataclass
class Migration:
    name: str
    data: bytes
    statements: Optional[tuple] = None

    def __post_init__(self):
        if self.statements is None:
            self.statements = tuple(_split_sql_statements(self.data.decode('utf-8'), with_lines=True))
        self.tables = {match[1].lower() for _, sql in self.statements if 'ai_' in sql.lower() or not sql.isascii()
                       for match in ROUTE_TABLE.finditer(sql)}
        self.note_line = next((line for line, sql in self.statements if RECORD.match(sql)), None)
        changes_routes = any((match := WRITE.match(sql)) and match[1] in G.COLUMNS for _, sql in self.statements)
        self.guard_line = next((line for line, sql in self.statements if G.parse(sql)), None) if changes_routes else None

    def location(self, tables=()):
        for line, sql in self.statements:
            match = WRITE.match(sql)
            if match and match[1] in tables:
                return f'{self.name}:{line}'
        return f'{self.name}:{self.statements[0][0] if self.statements else 1}'


def blob_id(data):
    return hashlib.sha1(f'blob {len(data)}\0'.encode('ascii') + data, usedforsecurity=False).hexdigest()


def released_files(manifest):
    entries = [line.split() for line in manifest.read_text().splitlines() if line and not line.startswith('#')]
    names = [name for digest, name in entries if re.fullmatch(r'[0-9a-f]{40}', digest)
             and re.fullmatch(r'\w+\.sql', name)]
    if not entries or len(entries) != len(names) or names != sorted(set(names)):
        raise ValueError(f'{manifest.name}: expected sorted unique SQL names and their Git blob checksums')
    return {name: digest for digest, name in entries}


def release_blob(digest):
    # Only a checksum failure needs old bytes. A tagless checkout with unchanged SQL needs no Git at all.
    if shutil.which('git'):
        result = subprocess.run(['git', 'cat-file', 'blob', digest], cwd=HERE, capture_output=True, check=False)
        if result.returncode == 0 and blob_id(result.stdout) == digest:
            return result.stdout
    return None


def first_different_line(old, new):
    for line, (before, after) in enumerate(zip_longest(old.splitlines(keepends=True),
                                                     new.splitlines(keepends=True)), 1):
        if before != after:
            return line
    return 1


def tables(db):
    return {name for name, in db.execute("SELECT name FROM sqlite_master WHERE type = 'table'")
            if ROUTE_TABLE.fullmatch(name) and not name.startswith('ai_route_upgrade_')}


def columns_of(db, table, schema='main'):
    return [tuple(row) for row in db.execute(
        'SELECT name, pk, type, "notnull", dflt_value FROM pragma_table_info(?, ?) ORDER BY name', (table, schema))]


def rows(db, table):
    columns = columns_of(db, table)
    names = tuple(row[0] for row in columns)
    key = sorted((column[1], index) for index, column in enumerate(columns) if column[1])
    if not key:
        raise ValueError(f'{table} has no primary key')
    projection = ', '.join(f'`{column}`' for column in names)
    records = {tuple(row[index] for _, index in key): tuple(row)
               for row in db.execute(f'SELECT {projection} FROM `{table}`')}
    return columns, records


def equal_tables(before, after, present):
    """Find equal tables without building Python objects for every cell of every retry."""
    if not hasattr(before, 'serialize') or not hasattr(after, 'deserialize'):
        return set()
    after.execute("ATTACH ':memory:' AS retry_before")
    try:
        after.deserialize(before.serialize(), name='retry_before')
        equal = set()
        for table in present:
            columns = columns_of(after, table, 'retry_before')
            if not columns or columns != columns_of(after, table):
                continue
            if not any(pk for _, pk, *_ in columns) or any(pk and not required for _, pk, _, required, _ in columns):
                continue
            main, prior = f'main.`{table}`', f'retry_before.`{table}`'
            same_count = after.execute(f'SELECT (SELECT COUNT(*) FROM {main}) = '
                                       f'(SELECT COUNT(*) FROM {prior})').fetchone()[0]
            if not same_count:
                continue
            # Route collations can treat changed string values as equal.
            cells = ' AND '.join(f'b.`{name}` IS a.`{name}` COLLATE BINARY' for name, *_ in columns)
            # Retries often keep row IDs. The set comparison also accepts reordered storage.
            by_rowid = (f'SELECT 1 FROM {main} a WHERE NOT EXISTS '
                        f'(SELECT 1 FROM {prior} b WHERE b.rowid = a.rowid AND {cells}) LIMIT 1')
            if after.execute(by_rowid).fetchone() is None:
                equal.add(table)
                continue
            projection = ', '.join(f'`{name}` COLLATE BINARY' for name, *_ in columns)
            a, b = f'SELECT {projection} FROM {main}', f'SELECT {projection} FROM {prior}'
            if (after.execute(f'SELECT 1 FROM ({a} EXCEPT {b}) LIMIT 1').fetchone() is None
                    and after.execute(f'SELECT 1 FROM ({b} EXCEPT {a}) LIMIT 1').fetchone() is None):
                equal.add(table)
        return equal
    finally:
        after.execute('DETACH retry_before')


def difference(before, after, include=None, omit=()):
    """Compare rows by primary key and every stored column by name."""
    found = {}
    before_tables, after_tables = tables(before), tables(after)
    present = before_tables | after_tables
    if include is not None:
        present &= include
    present -= set(omit)
    equal = equal_tables(before, after, present & before_tables & after_tables)
    for table in sorted(present - equal):
        left, expected = rows(before, table) if table in before_tables else ((), {})
        right, actual = rows(after, table) if table in after_tables else ((), {})
        if left != right:
            found[table] = 'different columns'
            continue
        changed = [key for key in expected.keys() & actual.keys() if expected[key] != actual[key]]
        added = actual.keys() - expected.keys()
        removed = expected.keys() - actual.keys()
        if changed or added or removed:
            sample = min(set(changed) | added | removed)
            columns = [col[0] for col, a, b in zip(left, expected.get(sample, ()), actual.get(sample, ())) if a != b]
            extra = f', example {sample!r}' + (f' ({", ".join(columns)})' if columns else '')
            found[table] = f'{len(added)} added, {len(removed)} removed, {len(changed)} changed{extra}'
    return found


def summary(changes):
    return '; '.join(f'{table}: {detail}' for table, detail in changes.items())


def replay_file(replay, migration, outside=None, retry=False):
    initial_time = replay.timestamp
    if retry:
        replay.timestamp = '2000-01-01 00:00:01'
    try:
        wrong = replay.apply(migration.name, '', migration.statements, outside)
        if not retry:
            replay.db.execute('INSERT OR IGNORE INTO updates (name) VALUES (?)', (migration.name,))
        return wrong
    finally:
        replay.timestamp = initial_time


def database_bytes(db):
    # The pages give a fast equality check. Different pages can still contain identical rows.
    return db.serialize() if hasattr(db, 'serialize') else None


def owner_edits(replay, migration, before, branch, edited_state):
    """Test one owner edit in each scope with a row to change."""
    scopes = []
    for _, sql in migration.statements:
        if parsed := G.parse(sql):
            scopes.append((parsed[2], parsed[4], [col for col, kind, _ in G.COLUMNS[parsed[2]][:parsed[3]]
                                                  if kind == 's' and col in ('comment', 'name')]))
        elif sql.upper().startswith('SET '):
            for table, plan, leg, seq in sorted(_full_rows(sql)):
                scopes.append((table, {'plan': plan, 'leg': int(leg), 'seq': int(seq)}, ['comment']))
    if not scopes:
        raise ValueError(f'{migration.location()}: no supported owner-edit guard scope')
    edited = 0
    for table, where, candidates in scopes:
        before.backup(branch.db)
        keys = [r[0] for r in branch.db.execute(
            'SELECT name FROM pragma_table_info(?) WHERE pk > 0 ORDER BY pk', (table,))]
        order = ', '.join(f'`{key}`' for key in keys)
        found = next((r for r in branch.db.execute(f'SELECT * FROM `{table}` ORDER BY {order}')
                      if G._in_scope(r, where)), None)
        if found is None:
            continue
        column = candidates[0] if candidates else next(col for col, _, _ in G.COLUMNS[table] if col not in keys)
        conditions = ' AND '.join(f'`{key}` = ?' for key in keys)
        original = found[column]
        custom = ('owner edit' if original != 'owner edit' else 'other edit') if isinstance(original, str) else 1
        if custom == original:
            custom = 2
        branch.db.execute(f'UPDATE `{table}` SET `{column}` = ? WHERE {conditions}',
                          (custom, *(found[key] for key in keys)))
        branch.db.backup(edited_state)
        replay_file(branch, migration)
        if changes := difference(edited_state, branch.db, omit={'ai_route_skip'}):
            raise ValueError(f'{migration.location()}: an owner edit changed routes ({summary(changes)})')
        actual = skip_record(branch.db, migration)
        stock = skip_record(replay.db, migration)
        if actual is None or stock is None or (actual['map'], actual['skipped']) != (stock['map'], 1):
            raise ValueError(f'{migration.location()}: an owner edit in {table} did not record a skip')
        branch.db.backup(edited_state)
        replay_file(branch, migration, retry=True)
        if changes := difference(edited_state, branch.db):
            raise ValueError(f'{migration.location()}: retry changed an owner edit or its skip ({summary(changes)})')
        edited += 1
    if not edited:
        raise ValueError(f'{migration.location()}: no existing row to edit in the guard scopes')
    return edited


def skip_record(db, migration):
    return db.execute('SELECT * FROM ai_route_skip WHERE file = ?', (migration.name,)).fetchone()


def probe(replay):
    selected = replay.db.execute('SELECT s.plan, s.leg, s.seq, p.map FROM ai_dungeon_step s '
                                 'JOIN ai_dungeon_plan p ON p.plan = s.plan ORDER BY s.plan, s.leg, s.seq LIMIT 1')
    plan, leg, seq, map_id = selected.fetchone()
    scope = {'plan': plan, 'leg': leg, 'seq': seq}
    name = '9999_01_01_00_tortoisebots_test_owner_edit.sql'
    guard = G.guard_sql('g_probe', [('ai_dungeon_step', scope, replay.rows('ai_dungeon_step'))], name, map_id)
    target = G._where_sql(scope)
    body = f'UPDATE `ai_dungeon_step` SET `comment` = \'test guard\' WHERE @g_probe = 1 AND {target};'
    return Migration(name, f'START TRANSACTION;\n{guard}{body}\nCOMMIT;\n'.encode())


def run(args):
    start = time.monotonic()
    start_statements = REPLAY_COUNTS['statements']
    current = {path.name: Migration(path.name, path.read_bytes(), _sql_file_statements(path, with_lines=True, raw=True)[1])
               for path in sorted(WORLD.glob('*.sql'))}
    manifest = released_files(MANIFEST)
    published = released_files(PRERELEASE_MANIFEST)
    if any(published.get(name) != digest for name, digest in manifest.items()):
        raise ValueError(f'{PRERELEASE_MANIFEST.name}: missing or changed v0.4.1 entries')
    problems, outside, release, changed = [], set(), [], {}
    unchanged = 0
    for name, digest in published.items():
        present = current.get(name)
        if present and blob_id(present.data) == digest:
            unchanged += 1
            if name in manifest:
                release.append(present)
            continue
        original = release_blob(digest) if present or name in manifest else None
        if name in manifest and original is not None:
            release.append(Migration(name, original))
        if present:
            line = first_different_line(original, present.data) if original is not None else 1
            if name in manifest:
                changed[name] = line
            problems.append(f'D {name}:{line}: released SQL was edited and the updater will run it again')
        else:
            problems.append(f'D {name}:1: released SQL is missing')
    added = [migration for name, migration in current.items() if name not in manifest]

    fresh, upgrade, branch, before, released, edited = (Replay(schema_ready=False) for _ in range(6))
    c_failures, c_checked, guarded, edit_cases = [], 0, 0, 0
    applied = 0
    for migration in current.values():
        if migration.guard_line and not migration.note_line and migration.name not in EARLY_ROUTES:
            problems.append(f'E {migration.name}:{migration.guard_line}: content guard has no skip record')
        try:
            wrong = replay_file(fresh, migration, outside)
            applied += 1
            if migration.note_line:
                result = skip_record(fresh.db, migration)
                if wrong or result is None or result['skipped'] != 0:
                    problems += wrong or [f'A {migration.name}:{migration.note_line}: stock install skipped a route']
        except ValueError as error:
            problems.append(f'A {error}')
            break
        if migration.tables:
            fresh.db.backup(before.db)
        first = database_bytes(fresh.db) if migration.tables else None
        try:
            replay_file(fresh, migration, retry=True)
            c_checked += 1
            if migration.tables and (first is None or first != database_bytes(fresh.db)):
                changes = difference(before.db, fresh.db, include=migration.tables)
                if changes:
                    c_failures.append(f'C {migration.location(changes)}: retry changes routes ({summary(changes)})')
                    before.db.backup(fresh.db)
        except ValueError as error:
            c_failures.append(f'C {error}')
            if migration.tables:
                before.db.backup(fresh.db)

    missing_tables = REQUIRED - tables(fresh.db)
    if missing_tables:
        problems.append(f'A missing route tables {sorted(missing_tables)}')
    print(f'A {applied}/{len(current)} files, {len(tables(fresh.db))} tables')
    if len(release) != len(manifest):
        problems.append('B/D original bytes unavailable for changed or missing release files')
    else:
        try:
            for migration in release:
                replay_file(upgrade, migration)
            if changed:
                upgrade.db.backup(released.db)
            for migration in added:
                record = migration.note_line
                if record:
                    upgrade.db.backup(before.db)
                wrong = replay_file(upgrade, migration)
                if record:
                    guarded += 1
                    result = skip_record(upgrade.db, migration)
                    if wrong or result is None or result['skipped'] != 0:
                        problems += wrong or [f'E {migration.name}:{record}: stock update did not log skipped=0']
                    else:
                        try:
                            edit_cases += owner_edits(upgrade, migration, before.db, branch, edited.db)
                        except ValueError as error:
                            problems.append(f'E {error}')
            changes = difference(fresh.db, upgrade.db)
            if changes:
                problems.append(f'B fresh and update differ ({summary(changes)})')
            count = sum(len(rows(upgrade.db, table)[1]) for table in tables(upgrade.db))
            print(f'B {len(release)} release + {len(added)} new files, {count} rows, {len(changes)} differing tables')
            if changed:
                probe_changed(upgrade, released.db, current, manifest, changed, branch)
            if not guarded:
                migration = probe(upgrade)
                upgrade.db.backup(before.db)
                wrong = replay_file(upgrade, migration)
                stock = skip_record(upgrade.db, migration)
                if wrong or stock is None or stock['skipped'] != 0:
                    problems += wrong or [f'E {migration.location()}: stock probe did not record skipped=0']
                elif 'ai_dungeon_step' not in difference(before.db, upgrade.db, include={'ai_dungeon_step'}):
                    problems.append(f'E {migration.location()}: stock probe did not change the test row')
                else:
                    upgrade.db.backup(branch.db)
                    replay_file(branch, migration, retry=True)
                    if changes := difference(upgrade.db, branch.db):
                        problems.append(f'E {migration.location()}: stock probe retry changed {summary(changes)}')
                    edit_cases += owner_edits(upgrade, migration, before.db, branch, edited.db)
        except ValueError as error:
            problems.append(f'B/E {error}')
    problems += c_failures
    print(f'C {c_checked}/{len(current)} completed retries, {len(c_failures)} faults')
    print(f'D {unchanged}/{len(published)} published files unchanged')
    print(f'E {guarded} shipped guarded files, {edit_cases} owner-edit cases')
    print(f'{len(outside)} out-of-scope statements. Use --list-outside for their locations.')
    if args.list_outside:
        for name, line, head in sorted(outside):
            print(f'{name}:{line}: {head}')
    for problem in problems:
        print(problem)
    checks = applied + len(published) + c_checked + guarded + edit_cases
    print(f"Coverage: {REPLAY_COUNTS['statements'] - start_statements} logical SQL visits, {checks} checks")
    print(f'{len(problems)} faults in {time.monotonic() - start:.2f}s')
    for replay in (fresh, upgrade, branch, before, released, edited):
        replay.db.close()
    return bool(problems)


def probe_changed(clean, released, current, manifest, changed, branch):
    """Replay the updater's changed and new files in name order from the release state."""
    with closing(Replay(schema_ready=False).db) as before:
        released.backup(branch.db)
        for migration in current.values():
            if migration.name in changed:
                branch.db.backup(before)
                try:
                    replay_file(branch, migration)
                except ValueError as error:
                    print(f'D rerun can stop the updater: {error}')
                    return
                changes = difference(before, branch.db)
                effect = summary(changes) if changes else 'no route change'
                print(f'D {migration.name}:{changed[migration.name]}: rerun leaves {effect}')
            elif migration.name not in manifest:
                replay_file(branch, migration)
        changes = difference(clean.db, branch.db)
        print(f'D after the complete update: {summary(changes) if changes else "no route change"}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--list-outside', action='store_true', help='list SQL aimed at tables outside the route check')
    sys.exit(run(parser.parse_args()))
