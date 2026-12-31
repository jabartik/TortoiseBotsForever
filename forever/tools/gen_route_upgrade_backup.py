#!/usr/bin/env python3
"""Generate the one-time route backup from the two published world manifests."""

import argparse
from collections import defaultdict
from contextlib import closing
import re

from test_plan_rows_forever import ROUTE_BACKUP_MIGRATION as SAVE
from test_plan_rows_forever import ROUTE_BACKUP_REPORT as REPORT
from test_route_guard import ALTER, CREATE, _equalities, _full_rows, _mask, _split_outside, _top_split, problems
from test_route_update import G, MANIFEST, PRERELEASE_MANIFEST, WORLD, WRITE, Migration, Replay, blob_id, released_files

NOTES = 'ai_route_upgrade_note'
PREFIX = 'ai_route_upgrade_'
SNAPSHOT = PREFIX + 'snapshot'
EXPECTED = PREFIX + 'expected'
CHECK = PREFIX + 'backup_complete'
LEG_TABLES = {'ai_dungeon_leg', 'ai_dungeon_leg_need', 'ai_dungeon_step', 'ai_dungeon_step_unit'}
GROUPS = {table: ('plan', 'leg') for table in sorted(LEG_TABLES)} | {
    'ai_dungeon_plan': ('plan',),
    'ai_dungeon_boss': ('map', 'entry'),
    'ai_boss_stand': ('map', 'boss_entry'),
    'ai_boss_tactic': ('map', 'boss_entry'),
}
COLLATION = 'ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci'


class ReleaseReplay(Replay):
    def __init__(self):
        super().__init__(schema_ready=False)
        self.definitions = {}

    def _ddl(self, statement, temporary):
        if (create := CREATE.fullmatch(statement)) and create[2] in GROUPS:
            self.definitions.setdefault(create[2], _split_outside(create[3], ','))
        if (alter := ALTER.fullmatch(statement)) and alter[1] in GROUPS:
            self.definitions[alter[1]].insert(-1, alter[2])
        return super()._ddl(statement, temporary)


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


def route_writes(replay, migrations):
    """Collect route writes, including no-op updates and guarded inserts."""
    db = replay.db
    for table, columns in GROUPS.items():
        db.execute(f'CREATE TEMP TABLE capture_{table} AS SELECT {fields(columns)} FROM {table} WHERE 0')
        for action, timing, references in (
            ('INSERT', 'BEFORE', ('NEW',)), ('DELETE', 'AFTER', ('OLD',)), ('UPDATE', 'AFTER', ('OLD', 'NEW')),
        ):
            save = ' '.join(f'INSERT INTO capture_{table} VALUES ({fields(columns, ref)});' for ref in references)
            db.execute(f'CREATE TEMP TRIGGER capture_{table}_{action} {timing} {action} ON {table} BEGIN {save} END')
    for migration in migrations:
        replay.apply(migration.name, '', migration.statements)
        writes = {s: m[1] for _, s in migration.statements if (m := WRITE.match(s)) and m[1] in GROUPS}
        if not writes:
            continue
        groups = defaultdict(set)
        for _, statement in migration.statements:
            if table := writes.get(statement):
                groups[table].update(static_groups(statement, GROUPS[table]))
        for table in groups:
            groups[table].update(map(tuple, db.execute(f'SELECT DISTINCT * FROM capture_{table}')))
            db.execute(f'DELETE FROM capture_{table}')
        yield migration, writes, groups


def insert_values(table, columns, rows):
    if rows:
        return (f'INSERT INTO `{table}` ({fields(columns)}) VALUES\n'
                + ',\n'.join(f'({csv(map(sql_value, row))})' for row in rows) + ';\n')
    return ''


def statement_value(sql):
    flat = ' '.join(line.strip() for line in sql.splitlines())
    parts = re.findall(r"(?:'(?:[^'\\]|\\.|'')*'|[^' ])+ *", flat)
    chunks, chunk = [], ''
    for part in parts:
        if chunk and len(sql_value(chunk + part)) > 108:
            chunks.append(sql_value(chunk))
            chunk = ''
        chunk += part
    chunks.append(sql_value(chunk))
    return chunks[0] if len(chunks) == 1 else 'CONCAT(\n  ' + ',\n  '.join(chunks) + ')'


def guarded_sql(condition, sql, otherwise='DO 0', suffix=None):
    statement = statement_value(sql)
    if suffix:
        statement = f'CONCAT({statement}, {suffix})'
    return f"""SET @route_statement := IF({condition}, {statement}, {statement_value(otherwise)});
PREPARE route_statement FROM @route_statement;
EXECUTE route_statement;
"""


def schema_matches(table, names):
    columns = csv(f'HEX({sql_value(name)})' for name in names)
    return f"""(SELECT COUNT(*) = {len(names)}
        AND COUNT(CASE WHEN HEX(COLUMN_NAME) IN ({columns}) THEN 1 END) = {len(names)}
    FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = {sql_value(table)})"""


def shipped_scope(table, plans, bosses, alias=''):
    names = ('plan',) if GROUPS[table][0] == 'plan' else GROUPS[table]
    columns = fields(names, alias)
    if names == ('plan',):
        return f'{columns} IN (' + csv(map(sql_value, plans)) + ')'
    return f'({columns}) IN (' + csv(f'({map_id}, {entry})' for map_id, entry in bosses) + ')'


def reset_sql(table, names, values, scope_var):
    delete = guarded_sql('@route_copy_ok', f'DELETE FROM `{table}`', suffix=scope_var)
    restore = f'INSERT INTO `{table}` ({fields(names)}) SELECT {fields(names)} FROM `{EXPECTED}`'
    return (f'CREATE TEMPORARY TABLE `{EXPECTED}` LIKE `{PREFIX + table}`;\n' + insert_values(EXPECTED, names, values)
            + delete + guarded_sql('@route_copy_ok', restore)
            + f'DROP TEMPORARY TABLE `{EXPECTED}`;\n')


def report_sql(table, names, keys, values, plans, bosses):
    backup = PREFIX + table
    group = GROUPS[table]
    key_match = ' AND '.join(f'a.`{col}` = e.`{col}`' for col in keys)
    floating = {name for name, kind, _ in G.COLUMNS[table] if kind == 'f'}

    def stored_text(alias, col):
        value = fields((col,), alias)
        # Promote FLOAT before converting it to text to preserve its stored precision.
        if col in floating:
            value = f'0e0 + {value}'
        return f'HEX(CAST({value} AS CHAR))'

    match = ' AND\n      '.join(
        f'{stored_text("a", col)} <=> {stored_text("e", col)}' for col in names)

    def note(alias):
        if group[0] == 'plan':
            return f'{alias}.`plan`, 0, 0'
        return f"'', {fields(group, alias)}"

    return f"""CREATE TEMPORARY TABLE `{EXPECTED}` LIKE `{backup}`;
{insert_values(EXPECTED, names, values)}INSERT IGNORE INTO `{NOTES}` (`plan`, `map`, `boss_entry`)
SELECT DISTINCT {note('a')} FROM `{backup}` a
WHERE @route_report AND {shipped_scope(table, plans, bosses, 'a')}
  AND NOT EXISTS (SELECT 1 FROM `{EXPECTED}` e WHERE {key_match} AND
      {match});
INSERT IGNORE INTO `{NOTES}` (`plan`, `map`, `boss_entry`)
SELECT DISTINCT {note('e')} FROM `{EXPECTED}` e
WHERE @route_report
  AND NOT EXISTS (SELECT 1 FROM `{backup}` a WHERE {key_match});
DROP TEMPORARY TABLE `{EXPECTED}`;
"""


def generate(*, audit_only=False):
    release, published = map(released_files, (MANIFEST, PRERELEASE_MANIFEST))
    pending = sorted(published.keys() - release.keys())
    if not max(name for name in release if name < pending[0]) < SAVE < pending[0] or REPORT <= max(published):
        raise ValueError('the backup must bracket the published updates')
    old = ReleaseReplay()
    with closing(old.db):
        for migration in checked_migrations(release):
            old.apply(migration.name, '', migration.statements)
        later = [migration for migration in checked_migrations(published) if migration.name in pending]
        if audit_only:
            for migration, writes, groups in route_writes(old, later):
                audit_writes(migration, writes, groups)
            return {}
        plans = [plan for plan, in old.db.execute('SELECT plan FROM ai_dungeon_plan ORDER BY plan')]
        bosses = sorted({tuple(row) for table, group in GROUPS.items() if group[0] == 'map'
                         for row in old.db.execute(f'SELECT DISTINCT {fields(group)} FROM `{table}`')})
        backup_tables, scope_vars, reset_scopes = [], {}, []
        copies, resets, baseline = [], [], []
        for table in GROUPS:
            backup = PREFIX + table
            definition = csv(part.strip() for part in old.definitions[table])
            backup_tables.append(guarded_sql('@route_schema_ok', f'CREATE TABLE IF NOT EXISTS `{backup}` LIKE `{table}`',
                                             f'CREATE TABLE IF NOT EXISTS `{backup}` ({definition}) {COLLATION}'))
            columns = list(old.db.execute('SELECT name, pk FROM pragma_table_info(?)', (table,)))
            names = [col for col, _ in columns]
            keys = [col for col, pk in columns if pk]
            scope = shipped_scope(table, plans, bosses)
            if scope not in scope_vars:
                scope_vars[scope] = f'@route_scope_{len(scope_vars) + 1}'
                reset_scopes.append(f"SET {scope_vars[scope]} := CONCAT(' WHERE ', {statement_value(scope)});")
            values = old.db.execute(f'SELECT {fields(names)} FROM `{table}` WHERE {scope} ORDER BY {fields(keys)}')
            values = values.fetchall()
            projection = fields(names)
            copies.append(guarded_sql('@route_upgrade', f'INSERT INTO `{PREFIX + table}` ({projection})\n'
                                      f'SELECT {projection} FROM `{table}`'))
            resets.append(reset_sql(table, names, values, scope_vars[scope]))
            baseline.append((table, names, keys, values))

        report_plans, report_bosses = set(plans), set(bosses)
        for _, _, groups in route_writes(old, later):
            for table, scopes in groups.items():
                if GROUPS[table][0] == 'plan':
                    report_plans.update(scope[0] for scope in scopes)
                else:
                    report_bosses.update(scopes)

    backups = {table: PREFIX + table for table in GROUPS}
    backup_tables = ''.join(backup_tables)
    copies = '\n'.join(copies)
    counts = '\n    AND '.join(
        f'(SELECT COUNT(*) FROM `{backup}`) = (SELECT COUNT(*) FROM `{table}`)' for table, backup in backups.items())
    copy_check = guarded_sql('@route_upgrade', f'SET @route_copy_ok := {counts}')
    route_schema = '\n    AND '.join(schema_matches(table, names) for table, names, _, _ in baseline)
    newer_routes = csv(sql_value(m.name) for m in later if set(GROUPS) & m.tables)
    engines = csv(map(sql_value, [*backups, *backups.values(), SNAPSHOT]))
    resets = '\n'.join(resets)
    reset_scopes = '\n'.join(reset_scopes)
    report_plans, report_bosses = sorted(report_plans), sorted(report_bosses)
    reports = '\n'.join(report_sql(*data, report_plans, report_bosses) for data in baseline)
    sql = f"""-- Generated by forever/tools/gen_route_upgrade_backup.py.
SET @route_schema_ok := {route_schema};
-- Persistent DDL comes first because it commits even inside a transaction.
-- Empty backups need the release schema when a live table can no longer supply its columns.
{backup_tables}
CREATE TABLE IF NOT EXISTS `{SNAPSHOT}` (
  `id` tinyint NOT NULL,
  PRIMARY KEY (`id`)
) {COLLATION};
CREATE TEMPORARY TABLE `{CHECK}` (
  `id` tinyint NOT NULL,
  PRIMARY KEY (`id`)
) {COLLATION};

START TRANSACTION;
SET @route_upgrade := EXISTS (SELECT 1 FROM `updates` WHERE `name` = {sql_value(max(release))})
    AND NOT EXISTS (SELECT 1 FROM `updates` WHERE `name` IN ({newer_routes}))
    AND NOT EXISTS (SELECT 1 FROM `{SNAPSHOT}`);
-- A skip marker lets the final migration report a schema mismatch without a snapshot.
INSERT IGNORE INTO `{SNAPSHOT}` (`id`) SELECT 2 FROM DUAL WHERE @route_upgrade AND NOT @route_schema_ok;
SET @route_upgrade := @route_upgrade AND @route_schema_ok;
-- Force the updater to stop if it cannot roll back the backup and reset together.
SET @route_upgrade_innodb := (SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE()
    AND TABLE_NAME IN ({engines}) AND ENGINE = 'InnoDB') = {len(backups) * 2 + 1};
INSERT INTO `{CHECK}` (`id`) VALUES (1);
INSERT INTO `{CHECK}` (`id`) SELECT 1 FROM DUAL WHERE @route_upgrade AND NOT @route_upgrade_innodb;
-- A committed marker prevents another copy even if the updater has not recorded this file yet.
INSERT IGNORE INTO `{SNAPSHOT}` (`id`) SELECT 1 FROM DUAL WHERE @route_upgrade AND @route_upgrade_innodb;
SET @route_upgrade := ROW_COUNT() > 0;
{copies}

SET @route_copy_ok := 0;
{copy_check}INSERT INTO `{CHECK}` (`id`) SELECT 1 FROM DUAL WHERE @route_upgrade AND NOT @route_copy_ok;

{reset_scopes}
{resets}
DEALLOCATE PREPARE route_statement;
COMMIT;
DROP TEMPORARY TABLE `{CHECK}`;
"""
    report = f"""-- Generated by forever/tools/gen_route_upgrade_backup.py.
CREATE TABLE IF NOT EXISTS `{NOTES}` (
  `plan` varchar(32) NOT NULL,
  `map` int unsigned NOT NULL,
  `boss_entry` int unsigned NOT NULL,
  `shown` tinyint NOT NULL DEFAULT 0,
  PRIMARY KEY (`plan`, `map`, `boss_entry`)
) {COLLATION};

START TRANSACTION;
INSERT IGNORE INTO `{NOTES}` (`plan`, `map`, `boss_entry`)
SELECT '', 0, 0 FROM `{SNAPSHOT}` WHERE `id` = 2;
SET @route_report := EXISTS (SELECT 1 FROM `{SNAPSHOT}` WHERE `id` = 1);
{reports}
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
    for name, sql in generate(audit_only=args.audit).items():
        path = WORLD / name
        if args.check:
            if path.read_text(encoding='utf-8') != sql:
                parser.exit(1, f'{name}: regenerate with {__file__}\n')
        else:
            path.write_text(sql, encoding='utf-8')
