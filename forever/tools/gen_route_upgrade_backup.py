#!/usr/bin/env python3
"""Generate the one-time route backup from the two published world manifests."""

import argparse
from collections import defaultdict
from contextlib import closing
import re

from test_plan_rows_forever import ROUTE_BACKUP_MIGRATION as SAVE
from test_plan_rows_forever import ROUTE_BACKUP_REPORT as REPORT
from test_route_guard import _equalities, _full_rows, _mask, _top_split, problems
from test_route_update import G, MANIFEST, PRERELEASE_MANIFEST, WORLD, WRITE, Migration, Replay, blob_id, released_files

NOTES = 'ai_route_upgrade_note'
PREFIX = 'ai_route_upgrade_'
RESTORE = PREFIX + 'restore'
LEG_TABLES = {'ai_dungeon_leg', 'ai_dungeon_leg_need', 'ai_dungeon_step', 'ai_dungeon_step_unit'}
GROUPS = {table: ('plan', 'leg') for table in sorted(LEG_TABLES)} | {
    'ai_dungeon_plan': ('plan',),
    'ai_dungeon_boss': ('map', 'entry'),
    'ai_boss_stand': ('map', 'boss_entry'),
    'ai_boss_tactic': ('map', 'boss_entry'),
}
KEY_TYPES = {'plan': 'varchar(32)', 'leg': 'int', 'map': 'int unsigned',
             'entry': 'int unsigned', 'boss_entry': 'int unsigned'}
COLLATION = 'ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci'


def sql_value(value):
    if value is None:
        return 'NULL'
    if isinstance(value, str):
        literal = "'" + value.replace('\\', '\\\\').replace("'", "''") + "'"
        if len(literal) > 108:
            return 'CONCAT(' + csv(sql_value(value[i:i + 48]) for i in range(0, len(value), 48)) + ')'
        return literal
    return repr(value)


def csv(values):
    return ', '.join(values)


def fields(columns, alias=''):
    return csv(f'{alias}.`{col}`' if alias else f'`{col}`' for col in columns)


def wrap_sql(sql):
    words = re.compile(r"(?:'(?:[^'\\]|\\.|'')*'|[^' ])+")
    for line in sql.splitlines():
        if len(line) <= 125:
            yield line
            continue
        current = line[:len(line) - len(line.lstrip())]
        for word in words.findall(line):
            if len(current) + len(word) + 1 > 125:
                yield current
                current = '  '
            current += (' ' if current.strip() else '') + word
        yield current


def checked_migrations(manifest):
    for name, digest in manifest.items():
        data = (WORLD / name).read_bytes()
        if blob_id(data) != digest:
            raise ValueError(f'{name}: published SQL differs from its manifest')
        yield Migration(name, data)


def static_groups(statement, columns):
    """Include empty scopes a shipped write can still touch on an edited database."""
    if not statement.upper().startswith(('DELETE ', 'UPDATE ')):
        return
    masked, literals = _mask(statement)
    where = re.split(r'\bWHERE\b', masked, maxsplit=1, flags=re.I)[1]
    terms = _top_split(where, 'AND')
    keys = _equalities(terms, literals)
    first = columns[0]
    if first not in keys:
        raise ValueError(f'add the scope of this route write: {statement[:120]}')
    primary = sorted(keys[first]) if first == 'plan' else sorted(map(int, keys[first]))
    if len(columns) == 1:
        yield from ((value,) for value in primary)
        return
    second = columns[1]
    if second in keys:
        yield from ((value, int(key)) for value in primary for key in sorted(keys[second]))
        return
    bounds = re.search(rf'`?{second}`? BETWEEN (\d+) AND (\d+)', where, re.I)
    if bounds:
        yield from ((value, key) for value in primary for key in range(int(bounds[1]), int(bounds[2]) + 1))
    elif all(re.fullmatch(rf'\s*(?:@\w+\s*=\s*1|`?{first}`?\s*=\s*(?:\d+|\'\d+\'))\s*', t, re.I)
             for t in terms):
        yield from ((value, None) for value in primary)


def audit_writes(migration, writes, groups):
    statements = tuple(sql for _, sql in migration.statements)
    guards = (s for s in statements if s.upper().startswith('SET '))
    complete = any(G.parse(s, exact_floats='HEX(ST_AsWKB(POINT(' in s) or _full_rows(s) for s in guards)
    if not (problems(migration.data.decode('utf-8'), migration.name, statements)
            or (not complete and any(s.upper().startswith(('INSERT', 'DELETE')) for s in writes))):
        return
    print(migration.name)
    for table, scopes in sorted(groups.items()):
        labels = (f'{key[0]}/{key[1] if key[1] is not None else "*"}' if len(key) > 1 else str(key[0])
                  for key in scopes)
        print(f'  {table} {csv(sorted(labels))}')


def affected_groups(replay, migrations, release, *, audit=False):
    """Track rows actually written, including no-op updates and guarded inserts."""
    found, guarded = defaultdict(set), defaultdict(set)
    db = replay.db
    for table, columns in GROUPS.items():
        db.execute(f'CREATE TEMP TABLE capture_{table} AS SELECT {fields(columns)} FROM {table} WHERE 0')
        for action, timing, references in (
            ('INSERT', 'BEFORE', ('NEW',)), ('DELETE', 'AFTER', ('OLD',)), ('UPDATE', 'AFTER', ('OLD', 'NEW')),
        ):
            save = ' '.join(f'INSERT INTO capture_{table} VALUES ({fields(columns, ref)});' for ref in references)
            db.execute(f'CREATE TEMP TRIGGER capture_{table}_{action} {timing} {action} ON {table} BEGIN {save} END')
    for migration in migrations:
        if migration.name in release:
            continue
        replay.apply(migration.name, '', migration.statements)
        writes = {s: m[1] for _, s in migration.statements if (m := WRITE.match(s)) and m[1] in GROUPS}
        if not writes:
            continue
        groups = defaultdict(set)
        for _, statement in migration.statements:
            if table := writes.get(statement):
                groups[table].update(static_groups(statement, GROUPS[table]))
            exact = 'HEX(ST_AsWKB(POINT(' in statement
            if 'CRC32' in statement and (guard := G.parse(statement, exact_floats=exact)) is not None:
                _, _, table, _, where, _ = guard
                target = [where.get(column) for column in GROUPS[table]]
                if target[0] is None:
                    raise ValueError(f'{migration.name}: add the scope of this route guard')
                if len(target) == 1:
                    guarded[table].add(tuple(target))
                else:
                    primary, secondary = (v if isinstance(v, list) else [v] for v in target)
                    guarded[table].update((p, s) for p in primary for s in secondary)
        for table in groups:
            groups[table].update(map(tuple, db.execute(f'SELECT DISTINCT * FROM capture_{table}')))
            db.execute(f'DELETE FROM capture_{table}')
            found[table].update(groups[table])
        if audit:
            audit_writes(migration, writes, groups)
    legs = set()
    for table in GROUPS:
        found[table].update(map(tuple, db.execute(f'SELECT DISTINCT * FROM capture_{table}')))
        if table in LEG_TABLES:
            legs.update(found[table])
    for table in LEG_TABLES:
        found[table] = legs
    return found, guarded


def scope_sql(scopes, columns, alias=''):
    by_first = defaultdict(set)
    for scope in scopes:
        by_first[scope[0]].add(scope[1] if len(scope) > 1 else None)
    first, *second = fields(columns, alias).split(', ')
    clauses = []
    for value, rest in sorted(by_first.items()):
        match = f'{first} = {sql_value(value)}'
        if None not in rest:
            match += f' AND {second[0]} IN ({csv(map(str, sorted(rest)))})'
        clauses.append(f'({match})')
    return ' OR\n    '.join(clauses) or '0'


def insert_values(table, columns, rows):
    if rows:
        return (f'INSERT INTO `{table}` ({fields(columns)}) VALUES\n'
                + ',\n'.join(f'({csv(map(sql_value, row))})' for row in rows) + ';\n')
    return ''


def equivalent(columns):
    cells = []
    for col, kind, nullable in columns:
        a, e = f'a.`{col}`', f'e.`{col}`'
        if kind == 's':
            cells.append(f'HEX({a}) <=> HEX({e})' if not nullable else
                         f'(({a} IS NULL) = ({e} IS NULL) AND HEX({a}) <=> HEX({e}))')
        elif kind == 'f':
            close = f'ABS({a} - {e}) <= {G.FLOAT_TOLERANCE}'
            cells.append(f'({close} OR ({a} IS NULL AND {e} IS NULL))' if nullable else close)
        else:
            cells.append(f'{a} <=> {e}')
    return ' AND\n      '.join(cells)


def restore_key(group, alias):
    first = f'{alias}.`{group[0]}`'
    if group[0] == 'map':
        first = f"CONCAT('', {first})"
    second = f'{alias}.`{group[1]}`' if len(group) > 1 else '-1'
    return first, second


def table_sql(db, table, written, guarded):
    group = GROUPS[table]
    scopes = written | guarded
    scope = scope_sql(scopes, group)
    columns = list(db.execute('SELECT name, pk FROM pragma_table_info(?)', (table,)))
    names = [col for col, _ in columns]
    keys = [col for col, pk in columns if pk]
    oldest = db.execute(f'SELECT {fields(names)} FROM {table} WHERE {scope} ORDER BY {fields(keys)}').fetchall()
    expected, changed = PREFIX + 'expected', PREFIX + 'changed'
    key_match = ' AND '.join(f'a.`{col}` = e.`{col}`' for col in keys)
    rows_match = equivalent(col for col in G.COLUMNS[table] if col[0] in names)
    group_schema = ',\n  '.join(f'`{col}` {KEY_TYPES[col]} NOT NULL' for col in group)
    qualified_scope = scope_sql(scopes, group, 'a')
    writes = scope_sql(written, group, 'd')
    backup = PREFIX + table
    matching_group = ' AND '.join(f'd.`{col}` = a.`{col}`' for col in group)
    delete_group = ' AND '.join(f'd.`{col}` = `{table}`.`{col}`' for col in group)
    if table in LEG_TABLES or table == 'ai_dungeon_plan':
        label = "d.`plan`, d.`leg`" if table in LEG_TABLES else "d.`plan`, -1"
        source = f'`{changed}` d'
    else:
        label = f"COALESCE(b.`plan`, CONCAT('map ', d.`map`, ' boss ', d.`{group[1]}`)), COALESCE(b.`leg`, -1)"
        source = (f'`{changed}` d LEFT JOIN `{PREFIX}boss_legs` b '
                  f'ON b.`map` = d.`map` AND b.`entry` = d.`{group[1]}`')
    restore = ''
    restore_where = ''
    if guarded - written:
        source_parts = restore_key(group, 'd')
        restore = f"""INSERT INTO `{RESTORE}` (`table_name`, `scope`, `part`)
SELECT '{table}', {csv(source_parts)} FROM `{changed}` d
WHERE NOT ({writes});
"""
        restore_where = f'\nWHERE ({writes})'
    return f"""CREATE TEMPORARY TABLE `{expected}` LIKE `{table}`;
{insert_values(expected, names, oldest)}CREATE TEMPORARY TABLE `{changed}` (
  {group_schema},
  PRIMARY KEY ({fields(group)})
) {COLLATION};
INSERT IGNORE INTO `{changed}` ({fields(group)})
SELECT {fields(group, 'a')} FROM `{table}` a
WHERE @route_upgrade AND ({qualified_scope})
  AND NOT EXISTS (SELECT 1 FROM `{expected}` e WHERE {key_match} AND
      {rows_match});
INSERT IGNORE INTO `{changed}` ({fields(group)})
SELECT {fields(group, 'e')} FROM `{expected}` e
WHERE @route_upgrade
  AND NOT EXISTS (SELECT 1 FROM `{table}` a WHERE {key_match});
INSERT INTO `{backup}` ({fields(names)})
SELECT {fields(names, 'a')} FROM `{table}` a
WHERE EXISTS (SELECT 1 FROM `{changed}` d WHERE {matching_group});
{restore}INSERT IGNORE INTO `{NOTES}` (`scope`, `leg`)
SELECT {label} FROM {source}{restore_where};
DELETE FROM `{table}`
WHERE EXISTS (SELECT 1 FROM `{changed}` d WHERE {delete_group});
INSERT INTO `{table}` ({fields(names)})
SELECT {fields(names, 'a')} FROM `{expected}` a
WHERE EXISTS (SELECT 1 FROM `{changed}` d WHERE {matching_group});
DROP TEMPORARY TABLE `{expected}`, `{changed}`;
"""


def restore_sql(db, table):
    columns = [row[0] for row in db.execute('SELECT name FROM pragma_table_info(?)', (table,))]
    group = GROUPS[table]

    def pending(alias):
        first, part = restore_key(group, alias)
        return (f"SELECT 1 FROM `{RESTORE}` j WHERE j.`table_name` = '{table}'\n"
                f'  AND j.`scope` = {first} AND j.`part` = {part}')

    return f"""DELETE FROM `{table}` WHERE EXISTS ({pending(f'`{table}`')});
INSERT INTO `{table}` ({fields(columns)})
SELECT {fields(columns, 'a')} FROM `{PREFIX}{table}` a WHERE EXISTS ({pending('a')});
"""


def boss_legs(db):
    return set(map(tuple, db.execute(
        "SELECT p.map, s.entry, s.plan, s.leg FROM ai_dungeon_step s JOIN ai_dungeon_plan p ON p.plan = s.plan "
        "WHERE s.kind LIKE 'boss%' AND s.entry <> 0"
    )))


def generate(*, audit=False):
    release, published = map(released_files, (MANIFEST, PRERELEASE_MANIFEST))
    pending = sorted(published.keys() - release.keys())
    if not max(name for name in release if name < pending[0]) < SAVE < pending[0] or REPORT <= max(published):
        raise ValueError('the backup must bracket the published updates')
    old, scan = Replay(schema_ready=False), Replay(schema_ready=False)
    with closing(old.db), closing(scan.db):
        for migration in checked_migrations(release):
            old.apply(migration.name, '', migration.statements)
        old.db.backup(scan.db)
        written, guarded = affected_groups(scan, checked_migrations(published), release, audit=audit)
        if audit:
            return {}
        bosses = sorted(boss_legs(old.db) | boss_legs(scan.db))
        active = sorted(table for table in GROUPS if written[table] or guarded[table])
        body = '\n'.join(table_sql(old.db, table, written[table], guarded[table]) for table in active)
        restore = ''.join(restore_sql(old.db, table) for table in active if guarded[table] - written[table])
    backup_tables = '\n'.join(f'CREATE TABLE IF NOT EXISTS `{PREFIX}{table}` LIKE `{table}`;' for table in active)
    sql = f"""-- Generated by forever/tools/gen_route_upgrade_backup.py.
-- Persistent DDL comes first because it commits even inside a transaction.
{backup_tables}
CREATE TABLE IF NOT EXISTS `{NOTES}` (
  `scope` varchar(64) NOT NULL,
  `leg` int NOT NULL,
  `ready` tinyint NOT NULL DEFAULT 0,
  `claimed_by` varchar(36),
  PRIMARY KEY (`scope`, `leg`)
) {COLLATION};
CREATE TABLE IF NOT EXISTS `{RESTORE}` (
  `table_name` varchar(32) NOT NULL,
  `scope` varchar(32) NOT NULL,
  `part` bigint NOT NULL,
  PRIMARY KEY (`table_name`, `scope`, `part`)
) {COLLATION};

START TRANSACTION;
-- Lock the last 0.4.1 update row so two updater clients cannot take the same backup.
UPDATE `updates` SET `name` = `name` WHERE `name` = {sql_value(max(release))};
SET @route_upgrade := EXISTS (SELECT 1 FROM `updates` WHERE `name` = {sql_value(max(release))})
    AND NOT EXISTS (SELECT 1 FROM `updates` WHERE `name` = {sql_value(pending[0])})
    AND NOT EXISTS (SELECT 1 FROM `{NOTES}`)
    AND NOT EXISTS (SELECT 1 FROM `{RESTORE}`);
CREATE TEMPORARY TABLE `{PREFIX}boss_legs` (
  `map` int unsigned NOT NULL,
  `entry` int unsigned NOT NULL,
  `plan` varchar(32) NOT NULL,
  `leg` int NOT NULL,
  PRIMARY KEY (`map`, `entry`, `plan`, `leg`)
) {COLLATION};
{insert_values(PREFIX + 'boss_legs', ('map', 'entry', 'plan', 'leg'), bosses)}
{body}DROP TEMPORARY TABLE `{PREFIX}boss_legs`;
COMMIT;
"""
    report = f"""-- Generated by forever/tools/gen_route_upgrade_backup.py.
-- A guard can read route parts that no pending file writes. Put their local rows back.
START TRANSACTION;
{restore}DELETE FROM `{RESTORE}`;
UPDATE `{NOTES}` SET `ready` = 1 WHERE `ready` = 0;
COMMIT;
"""
    return {name: '\n'.join(wrap_sql(text)) + '\n' for name, text in ((SAVE, sql), (REPORT, report))}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--check', action='store_true')
    mode.add_argument('--list-files', action='store_true', help='print the SQL order for a direct update from 0.4.1')
    mode.add_argument('--audit', action='store_true', help='list writes without a recognized complete old-row check')
    args = parser.parse_args()
    if args.list_files:
        release, published = map(released_files, (MANIFEST, PRERELEASE_MANIFEST))
        print(*sorted((published.keys() - release.keys()) | {SAVE, REPORT}), sep='\n')
        parser.exit()
    for name, sql in generate(audit=args.audit).items():
        path = WORLD / name
        if args.check:
            if path.read_text(encoding='utf-8') != sql:
                parser.exit(1, f'{name}: regenerate with {__file__}\n')
        else:
            path.write_text(sql, encoding='utf-8')
