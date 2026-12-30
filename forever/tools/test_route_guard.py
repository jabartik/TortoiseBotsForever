#!/usr/bin/env python3
"""A new world migration must not delete or replace dungeon plan rows on a guard that only counts them.

Accepted:
  * a DELETE or UPDATE conditioned on a content guard of forever/tools/route_guard.py that covers its rows;
  * a DELETE or UPDATE of one step (plan, leg, seq) whose guard compares every column of a row of that step;
  * an UPDATE that compares the old value of every column it sets.
A file with a guard variable is one transaction, has only that one guard, takes `WHERE @var = 1` on every INSERT of
plan rows and records its skip in ai_route_skip. A new file's guards must hold on the rows the earlier files
leave (replayed in sqlite).
REPLACE, ON DUPLICATE KEY UPDATE (other than `col` = `col`), TRUNCATE and DROP TABLE of plan tables are refused. SQL built in a string for
PREPARE is not read. The files merged before this rule are listed by name in route_guard_exceptions.txt.

The database tests run against a scratch database whose client command is in TB_SCRATCH_MYSQL, for example
"docker exec -i <container> mysql -uroot -p<password> scratch"; without it they are skipped. They create the
plan tables from the committed migrations in that database and drop them first, so never point it at a server's.

Run: TB_SCRATCH_MYSQL="..." python3 -m unittest forever/tools/test_route_guard.py
"""
from collections import defaultdict
import glob
from contextlib import ExitStack, closing
from functools import lru_cache
import os
import re
import runpy
import shlex
import sqlite3
import struct
import subprocess
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'forever', 'tools'))
import route_guard as G  # noqa: E402
from test_plan_rows_forever import _creature_state_for, _file_signature, _load_sql_file, _sql_file_statements
from test_plan_rows_forever import REPLAY_COUNTS, ROUTE_BACKUP_MIGRATIONS, _split_outside, _text_key, run_counted_tests
from test_plan_rows_forever import _split_sql_statements as _sql_statements  # noqa: E402

SQL_DIR = os.path.join(ROOT, 'forever', 'sql', 'world')
EXCEPTIONS = os.path.join(ROOT, 'forever', 'tools', 'route_guard_exceptions.txt')
# The newest migration merged before the rule. No later file may be listed as an exception.
LAST_EXCEPTION = '2026_12_25_13_tortoisebots_plan_blackfathom_deeps_route_1225.sql'
FIRST_FLOAT_GUARD = '2026_12_25_12_tortoisebots_plan_shadowfang_keep_route_1225.sql'
# The migration that creates ai_route_skip: a file that writes there comes after it.
SKIP_TABLE = '2026_12_25_09_tortoisebots_route_skips.sql'
EARLY_RECONCILE = '2026_12_26_00_tortoisebots_reconcile_route_skips.sql'
LBRS_PIT_ROUTE = '2026_12_26_00_tortoisebots_plan_lower_blackrock_spire_route_1226.sql'
UPDATED_RECONCILE = '2026_12_26_03_tortoisebots_reconcile_updated_route_skips.sql'
# The four early route updates also used by the skip reconciliation tests.
EARLY_ROUTES = {
    f'2026_12_25_{number}_tortoisebots_plan_{plan}_route_1225.sql': (plan, map_id, steps)
    for number, plan, map_id, steps in (
        ('10', 'lower_blackrock_spire', 229, 535),
        ('11', 'scholomance', 289, 542),
        ('12', 'shadowfang_keep', 33, 309),
        ('13', 'blackfathom_deeps', 48, 394),
    )
}

_STRING = re.compile(r"'(?:[^'\\]|\\.|'')*'", re.S)
_TARGET = re.compile(r'\b(ai_dungeon_\w+|ai_boss_stand|ai_boss_tactic)\b')
_DUPLICATE = re.compile(r'\bON\s+DUPLICATE\s+KEY\s+UPDATE\s+(.*)', re.I | re.S)
_RECORD_SKIP = re.compile(r'\s*INSERT\b[^(]*\bai_route_skip\b', re.I)
_SQL_ESCAPE = re.compile(r"\\(.)|''", re.S)
_DATA_TOKEN = re.compile(r"@(\w+)|'(\d+)'")


_EITHER = r'(?:OR|XOR|\|\|)'   # anything that lets a row through beside the guard


def _mask(text):
    """(text with every string literal replaced by 'N', the literals)."""
    literals = []

    def keep(m):
        literals.append(m.group(0))
        return f"'{len(literals) - 1}'"

    return _STRING.sub(keep, text), literals


def _top_split(text, word):
    """Split masked SQL at `word` outside parentheses."""
    parts, depth, last = [], 0, 0
    for m in re.finditer(rf'\(|\)|\s+{word}\s+', text, re.I):
        if m.group(0) == '(':
            depth += 1
        elif m.group(0) == ')':
            depth -= 1
        elif depth == 0:
            parts.append(text[last:m.start()])
            last = m.end()
    return parts + [text[last:]]


def _equalities(terms, literals):
    """{column: set of values} of the `col = v` and `col IN (...)` terms of a WHERE."""
    out = {}
    for term in terms:
        m = re.fullmatch(r"`?(\w+)`?\s*(?:=\s*('\d+'|-?\d+)|IN\s*\(([^()]*)\))", term.strip(), re.I)
        if m:
            values = [m.group(2)] if m.group(2) else [v.strip() for v in m.group(3).split(',')]
            out[m.group(1)] = {literals[int(v[1:-1])][1:-1].lower() if v.startswith("'") else v for v in values}
    return out


def _full_rows(statement):
    """{(table, plan, leg, seq)} of the COUNT terms of a SET that compare every column of one step or unit row."""
    masked, literals = _mask(statement)
    out = set()
    if re.search(r'\bOR\b|\bNOT\b', masked, re.I):
        return out
    for segment in re.split(r'SELECT\s+COUNT\(\*\)\s+FROM\s+', masked, flags=re.I)[1:]:
        m = re.match(r'`?(ai_dungeon_step(?:_unit)?)`?\s+WHERE\s+(.*)', segment, re.I | re.S)
        if not m:
            continue
        table, body = m.group(1), m.group(2)
        compared = {a or b for a, b in re.findall(r'ABS\(\s*`(\w+)`|`(\w+)`\s*(?:=|IS\s+NULL)', body, re.I)}
        if compared >= {name for name, _k, _n in G.COLUMNS[table][:G.FIRST_COUNT[table]]}:
            key = {}
            for column in ('plan', 'leg', 'seq'):
                value = re.search(rf"`{column}`\s*=\s*('\d+'|\d+)", body)
                if value:
                    v = value.group(1)
                    key[column] = literals[int(v[1:-1])][1:-1].lower() if v.startswith("'") else v
            if len(key) == 3:
                out.add((table, key['plan'], key['leg'], key['seq']))
    return out


def _overwrites(masked):
    """An INSERT that changes a row already there. `col` = `col` is the no-op that skips it."""
    m = _DUPLICATE.search(masked) if 'update' in masked.lower() else None
    return bool(m) and not all(re.fullmatch(r'\s*`?(\w+)`?\s*=\s*`?\1`?\s*', part) for part in m.group(1).split(','))


def problems(text, name=None, statements=None):
    """One line per statement of a migration that takes plan rows away without comparing their content."""
    if 'ai_' not in text or not _TARGET.search(text):
        return []
    statements = _sql_statements(text) if statements is None else statements
    changes = []
    for s in statements:
        m = re.match(r'\s*(DELETE|UPDATE|REPLACE|TRUNCATE|DROP\s+TABLE|INSERT)\b', s, re.I)
        target = m and _TARGET.search(s) and _TARGET.search(_mask(s)[0])
        if target and (m.group(1).upper() != 'INSERT' or _overwrites(_mask(s)[0])):
            changes.append(target.group(1))
    if not any(t.startswith('ai_dungeon_') for t in changes):
        return []   # a file of boss tactics or stands alone is not a plan file

    found, content, rows = [], {}, {}
    check_float_guards = name and name >= FIRST_FLOAT_GUARD and any(_RECORD_SKIP.match(s) for s in statements)
    guarded, inserts, assigned_at, records = {}, [], {}, []
    for at, s in enumerate(statements):
        masked, literals = _mask(s)
        assigned = re.match(r'\s*SET\s+@(\w+)\s*:?=\s*(.*)', masked, re.I | re.S)
        if assigned:
            var = assigned.group(1)
            assigned_at[var] = at
            narrows = (re.match(rf'@{var}\s*=\s*1\s+AND\s', assigned.group(2), re.I) is not None
                       and len(_top_split(assigned.group(2), _EITHER)) == 1)
            if not narrows:
                content[var], rows[var] = [], set()
            guard = G.parse(s)
            if check_float_guards:
                previous = guard or G.parse(s, exact_floats=True)
                if (previous and not isinstance(previous[5], (G.FloatGuard, G.ExactGuard))
                        and G._float_columns(previous[2], previous[3])):
                    found.append(f'`{previous[2]}` guard must compare FLOAT columns with a tolerance of 0.01')
            if guard and guard[1] == narrows:
                content.setdefault(var, []).append((guard[2], guard[4]))
            rows.setdefault(var, set()).update(_full_rows(s))
            continue
        if re.match(r'\s*INSERT\s+INTO\s+`ai_route_skip`', masked, re.I):
            records.append((at, s))
            continue
        m = re.match(r'\s*(DELETE|UPDATE|REPLACE|TRUNCATE|DROP\s+TABLE|INSERT)\b', masked, re.I)
        target = m and _TARGET.search(masked)
        if not target:
            continue
        verb, table = m.group(1).upper(), target.group(1)
        if verb == 'INSERT':
            inserts.append((table, s, masked))
            if not _overwrites(masked):
                continue
        short = ' '.join(s.split())[:110]
        shape = (re.fullmatch(r'\s*DELETE\s+FROM\s+(?:`?world`?\.)?`?\w+`?\s+()WHERE\s+(.*)', masked, re.I | re.S)
                 if verb == 'DELETE' else
                 re.fullmatch(r'\s*UPDATE\s+(?:`?world`?\.)?`?\w+`?\s+SET\s+(.*?)\s+WHERE\s+(.*)', masked, re.I | re.S)
                 if verb == 'UPDATE' else None)
        if not shape or len(_top_split(shape.group(2), _EITHER)) != 1:
            found.append(f'no content guard can cover this: {short}')
            continue
        terms = _top_split(shape.group(2), 'AND')
        have = _equalities(terms, literals)
        ok = False
        for term in terms:
            flag = re.fullmatch(r'@(\w+)\s*=\s*1', term.strip())
            if not flag:
                continue
            var = flag.group(1)
            guarded.setdefault(table, set()).add(var)
            for scoped, where in content.get(var, []):
                wanted = {c: {str(x).lower() for x in (v if isinstance(v, list) else [v])} for c, v in where.items()}
                ok = ok or (scoped == table and all(c in have and have[c] <= wanted[c] for c in wanted))
            if all(len(have.get(c, ())) == 1 for c in ('plan', 'leg', 'seq')):
                key = (table,) + tuple(next(iter(have[c])) for c in ('plan', 'leg', 'seq'))
                ok = ok or key in rows.get(var, set())
        if not ok and verb == 'UPDATE':
            sets = re.findall(r'(?:^|,)\s*`?(\w+)`?\s*=', shape.group(1))
            old = set()
            for term in terms:
                m_old = re.match(r"\s*(?:ABS\(\s*`?(\w+)`?\s*-|`?(\w+)`?\s*(?:=|IS\s+NULL))", term, re.I)
                if m_old:
                    old.add(m_old.group(1) or m_old.group(2))
            ok = bool(sets) and set(sets) <= old
        if not ok:
            found.append(f'rows taken without comparing their content: {short}')

    guards = {v for v in content if content[v] or rows.get(v)}
    if guards:
        # a guard that does not hold leaves the old rows: every insert must then add nothing
        for table, s, masked in inserts:
            if not _takes_the_guard(masked, guarded.get(table, guards)):
                found.append(f'INSERT without the guard of its file (`... WHERE @var = 1`): {" ".join(s.split())[:110]}')
        found += _one_transaction(statements)
    if len(guards) > 1:
        found.append(f'a file has one guard with every scope in it, not {sorted(guards)}')
    elif guards and (name not in EARLY_ROUTES or records):
        var = next(iter(guards))
        found += _skip_record(var, records, assigned_at[var], name)
    return found


def _takes_the_guard(masked, guards):
    m = re.fullmatch(r'\s*INSERT\s+(?:IGNORE\s+)?INTO\s+[`.\w]+\s*\([^()]*\)\s*SELECT\s+(.*?)\s+WHERE\s+(.*)', masked,
                     re.I | re.S)
    if not m or re.search(r'\bUNION\b', masked, re.I) or len(_top_split(m.group(2), _EITHER)) != 1:
        return False
    flags = [re.fullmatch(r'@(\w+)\s*=\s*1', t.strip()) for t in _top_split(m.group(2), 'AND')]
    return any(f and f.group(1) in guards for f in flags)


def _one_transaction(statements):
    """A guarded file that stops half way must leave nothing: run again, its guard would no longer hold."""
    words = [' '.join(s.split()).upper() for s in statements]
    begins = [i for i, w in enumerate(words) if w in ('START TRANSACTION', 'BEGIN')]
    first = next((i for i, w in enumerate(words) if re.match(r'(SET @|DELETE|UPDATE|INSERT|REPLACE)\b', w)), 0)
    if (len(begins) != 1 or begins[0] > first or words[-1] != 'COMMIT' or words.count('COMMIT') != 1
            or any(re.match(r'(ROLLBACK|CREATE|ALTER|DROP|TRUNCATE|RENAME|PREPARE|EXECUTE)\b', w) for w in words)):
        return ['not one transaction: START TRANSACTION first, COMMIT last, and nothing that commits by itself '
                '(CREATE, ALTER, DROP, TRUNCATE, RENAME, PREPARE) in between']
    return []


def _skip_record(var, records, last_set, name):
    for at, statement in records:
        literal = re.search(r"SELECT\s+'([^']*)'\s*,\s*(\d+)", statement)
        if literal and at > last_set and name in (None, literal.group(1)):
            masked, literals = _mask(statement)
            expected, expected_literals = _mask(G.record_sql(var, *literal.groups())[:-1])
            if ' '.join(masked.split()) == expected and literals == expected_literals:
                return []
    return [f'no record of a skip: put the ai_route_skip line (route_guard.record_sql; guard_sql writes it) with this '
            f'file\'s name after the last SET @{var}. The name must sort after {SKIP_TABLE}']


def world_files():
    return tuple(sorted(glob.glob(os.path.join(SQL_DIR, '*.sql'))))


def _schema():
    return _schema_for(tuple((path, _file_signature(path)) for path in world_files()))


_CREATE_SCHEMA = re.compile(r'CREATE TABLE IF NOT EXISTS `(ai_\w+)`\s*\((.*?)\)\s*ENGINE', re.S)
_ALTER_SCHEMA = re.compile(r"ALTER TABLE `(\w+)` ADD COLUMN (`(?:[^']|'')*?)(?: AFTER `\w+`)?'\s*,?[ \t]*\n")


@lru_cache(maxsize=2)
def _schema_for(files):
    """{table: (column definitions, primary key)} as the migrations declare them, for sqlite."""
    columns, keys = {t: {} for t in G.COLUMNS}, {}
    for path, _signature in files:
        text = _load_sql_file(path)[1]
        found = _CREATE_SCHEMA.findall(text) if 'CREATE TABLE IF NOT EXISTS `ai_' in text else ()
        lines = [(t, line) for t, body in found if t in G.COLUMNS for line in body.split('\n')]
        if ' ADD COLUMN ' in text:
            lines += [(t, line) for t, line in _ALTER_SCHEMA.findall(text) if t in G.COLUMNS]
        for table, line in lines:
            key = re.match(r'\s*PRIMARY KEY\s*\((.*)\)', line)
            column = re.match(r"\s*`(\w+)`\s+(\w+).*?(NOT NULL)?\s*(?:DEFAULT\s+('(?:[^']|'')*'|[-\w.]+))?\s*,?\s*$", line)
            if key:
                keys[table] = key.group(1)
            elif column:
                name, kind, required, default = column.groups()
                sql_type = ('TEXT COLLATE NOCASE' if kind in ('varchar', 'char', 'text') else
                            'REAL' if kind == 'float' else 'INTEGER')
                if default and default.startswith("''") and default.endswith("''") and len(default) > 2:
                    default = default[1:-1]
                columns[table].setdefault(name, f'`{name}` {sql_type}' + (' NOT NULL' if required else '')
                                          + (f' DEFAULT {default}' if default else ''))
    return {t: (list(columns[t].values()), keys[t]) for t in G.COLUMNS}


def _f32(value):
    return None if value is None else struct.unpack('<f', struct.pack('<f', value))[0]


ROUTE_TABLE = re.compile(
    r'\b(ai_dungeon_\w+|ai_boss_stand|ai_boss_tactic|ai_bot_lfg_plan|ai_route_skip|ai_route_upgrade_\w+)\b', re.I
)
CREATE = re.compile(
    r'(CREATE\s+(?:TEMPORARY\s+)?TABLE\s+(?:IF\s+NOT\s+EXISTS\s+)?)`?(\w+)`?\s*\((.*)\)'
    r'(?:\s+ENGINE=\w+(?:\s+DEFAULT\s+CHARSET=\w+)?(?:\s+COLLATE=\w+)?)?', re.I | re.S)
ALTER = re.compile(
    r'ALTER\s+TABLE\s+`?(\w+)`?\s+ADD\s+COLUMN\s+(.+?)(?:\s+AFTER\s+`?(\w+)`?)?', re.I | re.S)
COLUMN = re.compile(
    r"\s*`(\w+)`\s+(varchar\(\d+\)|(?:tiny|small|medium|big)?int|float|timestamp)(?:\s+unsigned)?"
    r"(?:\s+CHARACTER\s+SET\s+\w+)?(?:\s+COLLATE\s+\w+)?(\s+NOT\s+NULL)?"
    r"(?:\s+DEFAULT\s+('(?:[^']|'')*'|[-\w.]+))?\s*", re.I)
_DDL_HEAD = re.compile(r'^(?:CREATE|ALTER|DROP)\b', re.I)
_DATA_WRITE = re.compile(r'^(?:DELETE|UPDATE|INSERT|REPLACE)\b', re.I)
_INSERT_IGNORE = re.compile(r'^INSERT\s+IGNORE\b', re.I)
_GUARD_USE = re.compile(r'@(\w+)\s*=\s*1')
_SCHEMA_QUERIES = tuple(
    (re.compile(rf'\bFROM\s+information_schema\.{kind}\s+WHERE\s+TABLE_SCHEMA\s*=\s*DATABASE\(\)'
                r'\s+AND\s+TABLE_NAME\b', re.I),
     f"FROM {source} WHERE sqlite_master.type = 'table' AND sqlite_master.{name}")
    for kind, source, name in (('TABLES', 'sqlite_master', 'name'),
                               ('COLUMNS', 'sqlite_master JOIN pragma_table_info(sqlite_master.name)', 'tbl_name'))
)
_SCHEMA_COLUMN = re.compile(r'\bCOLUMN_NAME\s*=', re.I)
_SCHEMA_ENGINE = re.compile(r'\bENGINE\s*=', re.I)
OUTSIDE = re.compile(
    r'(?:CREATE\s+TABLE(?:\s+IF\s+NOT\s+EXISTS)?|DELETE\s+FROM|INSERT(?:\s+IGNORE)?\s+INTO|UPDATE)'
    r'\s+`?(\w+)`?', re.I)


def _column_sql(match):
    name, kind, required, default = match.groups()
    storage = ('TEXT COLLATE mysql_text' if kind.lower().startswith('varchar') else
               'TEXT' if kind.lower() == 'timestamp' else 'REAL' if kind.lower() == 'float' else 'INTEGER')
    if default and default.upper() == 'CURRENT_TIMESTAMP':
        default = '(replay_timestamp())'
    return f'`{name}` {storage}' + (' NOT NULL' if required else '') + (f' DEFAULT {default}' if default else '')


class Replay:
    """Replay the route tables in SQLite using the loader's splitter and spawn data."""

    def __init__(self, schema_ready=True):
        self.statements_applied = 0
        self.db = sqlite3.connect(':memory:', isolation_level=None)
        self.db.row_factory = sqlite3.Row
        self.db.create_function('f32', 1, _f32)
        self.db.create_function('IF', 3, lambda test, yes, no: yes if test else no)
        self.db.create_function('LEAST', -1, min)
        self.db.create_function('ROW_COUNT', 0, lambda: self.db.execute('SELECT changes()').fetchone()[0])
        self.db.create_function('CONCAT', -1, lambda *parts: ''.join(map(str, parts)) if None not in parts else None)
        # Keep all timestamp columns comparable across the two runs.
        self.timestamp = '2000-01-01 00:00:00'
        self.db.create_function('replay_timestamp', 0, lambda: self.timestamp)

        @lru_cache(maxsize=4096)
        def collation_key(value):
            return _text_key(value.rstrip(' '))

        def compare(left, right):
            if left == right:
                return 0
            left, right = collation_key(left), collation_key(right)
            return (left > right) - (left < right)

        self.db.create_collation('mysql_text', compare)
        self.db.execute('CREATE TABLE DUAL (x)')
        self.db.execute('INSERT INTO DUAL VALUES (1)')
        self.db.execute('CREATE TABLE updates (name TEXT PRIMARY KEY NOT NULL)')
        self.db.execute('CREATE TABLE creature (guid INTEGER PRIMARY KEY, id, map, position_x, position_y, position_z)')
        # The core height guards use the same committed Drowned City spawn data as the plan loader.
        self.db.executemany('INSERT INTO creature VALUES (?, ?, 2970, ?, ?, ?)',
                            ((guid, row['id'], row['x'], row['y'], row['z'])
                             for guid, row in _creature_state_for(2970).items()))
        if schema_ready:
            for table, (columns, key) in _schema().items():
                self.db.execute(f'CREATE TABLE `{table}` ({", ".join(columns)}, PRIMARY KEY ({key}))')
                self._round_floats(table, [c for c, kind, _ in G.COLUMNS[table] if kind == 'f'])
            self.apply_path(os.path.join(SQL_DIR, SKIP_TABLE))

    def apply_path(self, path):
        return self.apply(os.path.basename(path), '', _sql_file_statements(path, with_lines=True)[1])

    def rows(self, table):
        return [dict(r) for r in self.db.execute(f'SELECT * FROM `{table}`')]

    def _round_floats(self, table, columns, temporary=False):
        if not columns:
            return
        floats = ', '.join(f'`{c}` = f32(`{c}`)' for c in columns)
        for event in ('INSERT', 'UPDATE'):
            prefix = 'TEMP ' if temporary else ''
            self.db.execute(f'DROP TRIGGER IF EXISTS {"temp" if temporary else "main"}.`{table}_{event}`')
            self.db.execute(f'CREATE {prefix}TRIGGER `{table}_{event}` AFTER {event} ON `{table}` '
                            f'BEGIN UPDATE `{table}` SET {floats} WHERE rowid = NEW.rowid; END')

    def _ddl(self, statement, temporary):
        like = re.fullmatch(r'CREATE (TEMPORARY TABLE|TABLE IF NOT EXISTS) `(\w+)` LIKE `(\w+)`', statement, re.I)
        if like:
            kind, table, source = like.groups()
            scratch = kind == 'TEMPORARY TABLE'
            if not scratch and self.db.in_transaction:
                self.db.commit()
            definition = self.db.execute('SELECT sql FROM sqlite_master WHERE name = ?', (source,)).fetchone()[0]
            self.db.execute(f'CREATE {kind} `{table}` ' + definition[definition.index('('):])
            if scratch:
                temporary.add(table)
            return True
        create = CREATE.fullmatch(statement)
        if create:
            prefix, table, body = create.groups()
            scratch = bool(re.search(r'\bTEMPORARY\b', prefix, re.I))
            if not scratch and self.db.in_transaction:
                self.db.commit()
            if re.search(r'\bIF\s+NOT\s+EXISTS\b', prefix, re.I) and self._columns(table):
                return True
            columns, floats = [], []
            for part in _split_outside(body, ','):
                if column := COLUMN.fullmatch(part.strip()):
                    columns.append(_column_sql(column))
                    if column[2].lower() == 'float':
                        floats.append(column[1])
                elif re.fullmatch(r'PRIMARY\s+KEY\s*\(`\w+`(?:\s*,\s*`\w+`)*\)', part.strip(), re.I):
                    columns.append(part)
                else:
                    raise ValueError(f'unsupported column or key {part.strip()[:100]}')
            self.db.execute(f'{prefix}`{table}` ({", ".join(columns)})')
            self._round_floats(table, floats, scratch)
            if scratch:
                temporary.add(table)
            return True
        alter = ALTER.fullmatch(statement)
        if alter:
            table, definition, after = alter.groups()
            if table not in temporary and self.db.in_transaction:
                self.db.commit()
            if after and after not in self._columns(table):
                raise ValueError(f'unknown AFTER column {after}')
            column = COLUMN.fullmatch(definition)
            if not column:
                raise ValueError(f'unsupported column {definition}')
            self.db.execute(f'ALTER TABLE `{table}` ADD COLUMN {_column_sql(column)}')
            if column[2].lower() == 'float':
                floats = [r[0] for r in self.db.execute("SELECT name FROM pragma_table_info(?) WHERE type = 'REAL'",
                                                        (table,))]
                self._round_floats(table, floats, table in temporary)
            return True
        drop = re.fullmatch(r'DROP\s+TEMPORARY\s+TABLE\s+(`?\w+`?(?:\s*,\s*`?\w+`?)*)', statement, re.I)
        if drop:
            for table in drop[1].split(','):
                table = table.strip(' `\n\t')
                temporary.remove(table)
                self.db.execute(f'DROP TABLE temp.`{table}`')
            return True
        return False

    def _columns(self, table):
        return [row['name'] for row in self.db.execute('SELECT name FROM pragma_table_info(?)', (table,))]

    def _schema_query(self, sql):
        lower = sql.casefold()
        if 'schema.' in lower:
            for pattern, replacement in _SCHEMA_QUERIES:
                sql = pattern.sub(replacement, sql)
            sql = _SCHEMA_ENGINE.sub("'InnoDB' =", sql)
        return _SCHEMA_COLUMN.sub('pragma_table_info.name =', sql) if 'column_name' in lower else sql

    def _data_sql(self, masked, literals, variables):
        def substitute(match):
            if match[2] is not None:
                return _sqlite_text(literals[int(match[2])])
            value = variables.get(match[1])
            if isinstance(value, str):
                return "'" + value.replace("'", "''") + "'"
            return str(value) if value is not None else 'NULL'

        return _DATA_TOKEN.sub(substitute, masked.replace('<=>', ' IS '))

    def _write(self, statement, variables):
        implicit = re.match(r'(?:INSERT(?:\s+IGNORE)?|REPLACE)\s+INTO\s+`?(\w+)`?\s+(?:VALUES|SELECT)\b', statement, re.I)
        # Full snapshots are created with LIKE, so source and destination have the same column order.
        if implicit and ROUTE_TABLE.fullmatch(implicit[1]) and not implicit[1].startswith('ai_route_upgrade_ai_'):
            raise ValueError('route INSERT needs explicit columns because ALTER places columns differently')
        if ('@' not in statement and '\\' not in statement and '<=>' not in statement
                and 'update' not in statement.lower()):
            self.db.execute(_INSERT_IGNORE.sub('INSERT OR IGNORE', statement))
            return
        masked, literals = _mask(statement)
        duplicate = _DUPLICATE.search(masked)
        if duplicate:
            head = masked[:duplicate.start()].rstrip()
            if re.search(r'\bFROM\b', head, re.I) and not re.search(r'\bWHERE\b', head, re.I):
                head += ' WHERE 1'
            assignments = re.sub(r'VALUES\s*\(\s*`?(\w+)`?\s*\)', r'excluded.`\1`', duplicate[1], flags=re.I)
            masked = f'{head} ON CONFLICT DO UPDATE SET {assignments}'
        masked = _INSERT_IGNORE.sub('INSERT OR IGNORE', masked)
        self.db.execute(self._data_sql(masked, literals, variables))

    def apply(self, name, text, statements=None, outside=None):
        """Run a migration, and return guard mismatches even when SQL completed."""
        temporary, variables, prepared, used, wrong = set(), {}, {}, set(), []
        statements = _sql_statements(text, with_lines=True) if statements is None else statements
        try:
            for line, statement in statements:
                self.statements_applied += 1
                REPLAY_COUNTS['statements'] += 1
                try:
                    self._statement(statement, temporary, variables, prepared, used, wrong, outside, name, line)
                except (sqlite3.Error, ValueError, KeyError) as error:
                    short = ' '.join(statement.split())[:100]
                    raise ValueError(f'{name}:{line}: {error} [{short}]') from error
            if self.db.in_transaction:
                raise ValueError(f'{name}:{line}: open transaction at end of file, so its writes roll back')
        finally:
            if self.db.in_transaction:
                self.db.rollback()
            for table in temporary:
                self.db.execute(f'DROP TABLE IF EXISTS temp.`{table}`')
        return wrong + [f'{name}: the guard @{v} does not hold on the rows the earlier files leave'
                        for v in sorted(used) if variables.get(v) != 1 and not wrong]

    def _statement(self, statement, temporary, variables, prepared, used, wrong, outside, name, line):
        if match := OUTSIDE.match(statement):
            table = match[1]
            if (not ROUTE_TABLE.fullmatch(table) and table not in temporary
                    and (('ai_' not in statement.lower() and statement.isascii()) or not ROUTE_TABLE.search(statement))):
                if outside is not None:
                    outside.add((name, line, ' '.join(statement.split()[:5])))
                return
        exact_floats = statement.startswith('SET @') and 'HEX(ST_AsWKB(POINT(' in statement
        if 'CRC32' in statement and (content := G.parse(statement, exact_floats=exact_floats)) is not None:
            var, narrows, table, count, where, want = content
            held, got = G.compare(table, where, self.rows(table), count, want, exact_floats=exact_floats)
            if not held:
                expected = want.digest if isinstance(want, G.FloatGuard) else want
                if isinstance(want, G.ExactGuard):
                    expected = ' or '.join(want.digests)
                wrong.append(f'{name}:{line}: the guard expects {expected} in `{table}`, the earlier files leave {got}')
            variables[var] = int(held and (not narrows or variables.get(var) == 1))
            return
        if match := re.fullmatch(r'PREPARE\s+(\w+)\s+FROM\s+@(\w+)', statement, re.I):
            prepared[match[1]] = variables[match[2]]
            return
        if match := re.fullmatch(r'EXECUTE\s+(\w+)', statement, re.I):
            ddl = prepared[match[1]]
            if ddl.upper() != 'DO 0' and not self._ddl(ddl, temporary):
                raise ValueError(f'unsupported prepared SQL {ddl}')
            return
        if match := re.fullmatch(r'DEALLOCATE\s+PREPARE\s+(\w+)', statement, re.I):
            del prepared[match[1]]
            return
        if _DDL_HEAD.match(statement) and self._ddl(statement, temporary):
            return
        if re.fullmatch(r'START\s+TRANSACTION|BEGIN', statement, re.I):
            if self.db.in_transaction:
                self.db.commit()
            self.db.execute('BEGIN')
            return
        if re.fullmatch(r'COMMIT|ROLLBACK', statement, re.I):
            if self.db.in_transaction:
                self.db.execute(statement)
            return

        if _DATA_WRITE.match(statement):
            self._write(statement, variables)
            if '@' in statement:
                used.update(_GUARD_USE.findall(_mask(statement)[0]))
            return

        masked, literals = _mask(statement)
        used.update(_GUARD_USE.findall(masked))
        assigned = re.fullmatch(r'SET\s+@(\w+)\s*:?=\s*(.*)', masked, re.I | re.S)
        if assigned:
            sql = self._data_sql(self._schema_query(assigned[2]), literals, variables)
            variables[assigned[1]] = self.db.execute(f'SELECT {sql}').fetchone()[0]
        elif re.match(r'SELECT\b', masked, re.I):
            self.db.execute(self._data_sql(masked, literals, variables)).fetchall()
        else:
            raise ValueError('unsupported SQL')


def _sqlite_text(literal):
    """A MySQL string literal as sqlite reads it."""
    if '\\' not in literal:
        return literal
    escapes = {'0': '\0', 'n': '\n', 'r': '\r', 't': '\t', 'Z': '\x1a'}
    body = _SQL_ESCAPE.sub(lambda m: "'" if m[1] is None else escapes.get(m[1], m[1]), literal[1:-1])
    return "'" + body.replace("'", "''") + "'"


def unmet(files, skip=()):
    """The guards of the new files among (name, text) that do not hold on what the files before them leave. A file is
    new when its name is after the last merged one, or it has a content guard or records a skip; `skip` names the
    known exceptions."""
    replay = Replay()
    with closing(replay.db):
        return _unmet(((name, _sql_statements(text), replay.apply(name, text)) for name, text in sorted(files)), skip)


def _unmet(results, skip):
    found = []
    for name, statements, wrong in results:
        writes = any(_RECORD_SKIP.match(stmt) for stmt in statements)
        if writes and name <= SKIP_TABLE:
            found.append(f'{name}: it writes to ai_route_skip before {SKIP_TABLE} creates that table (files run in name '
                         'order), so a new server would not start: rename it to sort after that file, and give its '
                         'ai_route_skip line the new name')
        new = name not in skip and (name > LAST_EXCEPTION or writes
                                    or any(G.parse(s) for s in statements if 'CRC32' in s))
        found += wrong if new else []
    return found


def exceptions():
    with open(EXCEPTIONS, encoding='utf-8') as f:
        return [line.strip() for line in f if line.strip() and not line.startswith('#')]


class Repository(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.files = world_files()
        cls.connections = ExitStack()
        cls.addClassCleanup(cls.connections.close)
        cls.prefix = cls.stock = None

    def replay_before_skips(self):
        """A copy of what the files before SKIP_TABLE leave, replayed once for the class."""
        cls = type(self)
        if cls.prefix is None:
            replay = Replay(schema_ready=False)
            cls.connections.enter_context(closing(replay.db))
            for path in self.files:
                if os.path.basename(path) >= SKIP_TABLE:
                    break
                replay.apply_path(path)
            cls.prefix = replay
        else:
            REPLAY_COUNTS['reused'] += cls.prefix.statements_applied
        return self.copy_replay(cls.prefix)

    def stock_replay(self):
        cls = type(self)
        if cls.stock is None:
            replay = Replay()
            cls.connections.enter_context(closing(replay.db))
            cls.results = []
            for path in self.files:
                name = os.path.basename(path)
                statements = _sql_file_statements(path, with_lines=True)[1]
                cls.results.append((name, tuple(sql for _, sql in statements), replay.apply(name, '', statements)))
            cls.stock = replay
        else:
            REPLAY_COUNTS['reused'] += cls.stock.statements_applied
        return self.copy_replay(cls.stock), cls.results

    def copy_replay(self, source):
        replay = Replay(schema_ready=False)
        self.addCleanup(replay.db.close)
        source.db.backup(replay.db)
        return replay

    def test_restored_release_routes_accept_dumped_coordinates(self):
        manifest = os.path.join(os.path.dirname(__file__), 'testdata', 'world-v0.4.1.blobs')
        with open(manifest, encoding='utf-8') as f:
            release = {line.split()[1] for line in f if line.strip() and not line.startswith('#')}
        replay = Replay(schema_ready=False)
        with closing(replay.db):
            for path in self.files:
                if os.path.basename(path) in release:
                    replay.apply_path(path)
            replay.db.create_function('dump_float', 1, lambda v: None if v is None else float(format(v, '.6g')))
            for table, columns in G.COLUMNS.items():
                present = {r[1] for r in replay.db.execute(f'PRAGMA table_info(`{table}`)')}
                floats = [f'`{name}` = dump_float(`{name}`)' for name, kind, _ in columns if kind == 'f' and name in present]
                if floats:
                    replay.db.execute(f'UPDATE `{table}` SET ' + ', '.join(floats))
            checked = set()
            for path in self.files:
                name = os.path.basename(path)
                if name in release:
                    continue
                wrong = replay.apply_path(path)
                if name.startswith(('2026_12_25_12_', '2026_12_26_06_', '2026_12_26_07_')) or \
                        name.startswith('2026_12_30_') and '_plan_' in name:
                    with self.subTest(file=name):
                        self.assertEqual(wrong, [])
                        skip = replay.db.execute('SELECT skipped FROM ai_route_skip WHERE file = ?', (name,)).fetchone()
                        self.assertIsNotNone(skip)
                        self.assertEqual(skip[0], 0)
                    checked.add(name)
            self.assertEqual(len(checked), 10)
            # Every other guard has to take the rounded rows too: each plan ends with as many rows as on a database never restored.
            fresh = Replay(schema_ready=False)
            with closing(fresh.db):
                for path in self.files:
                    fresh.apply_path(path)
                for table in ('ai_dungeon_step', 'ai_dungeon_step_unit', 'ai_dungeon_leg_need'):
                    query = f'SELECT plan, COUNT(*) FROM `{table}` GROUP BY plan ORDER BY plan'
                    counts = [[tuple(row) for row in db.execute(query)] for db in (replay.db, fresh.db)]
                    self.assertTrue(counts[1], table)
                    self.assertEqual(*counts, table)

    def test_restored_rows_keep_small_owner_edits(self):
        cases = (('2026_12_23_25_', 'razorfen_downs', 1, 60, 'x'), ('2026_12_23_25_', 'razorfen_downs', 1, 61, 'x'),
                 ('2026_12_23_40_', 'scarlet_cathedral', 0, 25, 'x'), ('2026_12_23_40_', 'scarlet_cathedral', 0, 32, 'y'))
        for prefix, plan, leg, seq, axis in cases:
            path = next(p for p in self.files if os.path.basename(p).startswith(prefix))
            replay = Replay(schema_ready=False)
            with closing(replay.db):
                for earlier in self.files[:self.files.index(path)]:
                    replay.apply_path(earlier)
                where = f"WHERE plan = '{plan}' AND leg = {leg} AND seq = {seq}"
                kept = replay.db.execute(f'SELECT {axis} FROM ai_dungeon_step {where}').fetchone()[0]
                rows = f"SELECT leg, seq, kind, x, y, z, entries FROM ai_dungeon_step WHERE plan = '{plan}' ORDER BY leg, seq"
                for change in (-0.01, 0.01):
                    with self.subTest(plan=plan, seq=seq, change=change):
                        edited = float(format(kept, '.6g')) + change
                        replay.db.execute(f'UPDATE ai_dungeon_step SET {axis} = ? {where}', (edited,))
                        before = [tuple(row) for row in replay.db.execute(rows)]
                        replay.apply_path(path)
                        self.assertEqual([tuple(row) for row in replay.db.execute(rows)], before)

    def test_early_route_updates_preserve_owner_edits(self):
        from test_plan_rows_forever import final_plan

        replay = self.replay_before_skips()
        tables = (*G.COLUMNS, 'ai_route_skip')
        cases = 0
        for path in self.files:
            name = os.path.basename(path)
            if name < SKIP_TABLE:
                continue
            if name > LAST_EXCEPTION:
                break
            if name not in EARLY_ROUTES:
                replay.apply_path(path)
                continue

            plan, map_id, steps = EARLY_ROUTES[name]
            before = {table: replay.rows(table) for table in G.COLUMNS}
            edits = 0
            for table, rows in before.items():
                scope, value = ('plan', plan) if G.COLUMNS[table][0][0] == 'plan' else ('map', map_id)
                if not any(row[scope] == value for row in rows):
                    continue
                edits += 1
                with self.subTest(file=name, edited_table=table):
                    edited = Replay(schema_ready=False)
                    try:
                        replay.db.backup(edited.db)
                        column = 'name' if table == 'ai_dungeon_boss' else 'comment'
                        edited.db.execute(f'UPDATE `{table}` SET `{column}` = ? WHERE rowid = '
                                          f'(SELECT rowid FROM `{table}` WHERE `{scope}` = ? LIMIT 1)',
                                          ('Local edit', value))
                        local_rows = {t: edited.rows(t) for t in G.COLUMNS}
                        self.assertNotEqual(local_rows[table], rows)
                        edited.apply_path(path)
                        self.assertEqual({t: edited.rows(t) for t in G.COLUMNS}, local_rows)
                        applied = {t: edited.rows(t) for t in tables}
                        self.assertIn((name, map_id, 1),
                                      [(r['file'], r['map'], r['skipped']) for r in applied['ai_route_skip']])
                        edited.apply_path(path)
                        self.assertEqual({t: edited.rows(t) for t in tables}, applied)
                    finally:
                        edited.db.close()

            cases += 1
            with self.subTest(file=name, state='committed'):
                self.assertGreater(edits, 0)
                self.assertEqual(replay.apply_path(path), [])
                applied = {table: replay.rows(table) for table in tables}
                self.assertEqual(sum(row['plan'] == plan for row in applied['ai_dungeon_step']), steps)
                shipped_steps, shipped_units = final_plan(plan, upto=name)
                for table, shipped in (('ai_dungeon_step', shipped_steps.values()),
                                       ('ai_dungeon_step_unit', shipped_units)):
                    self.assertCountEqual(
                        [G.row_text(table, row, exact_floats=True) for row in applied[table] if row['plan'] == plan],
                        [G.row_text(table, row, exact_floats=True) for row in shipped], table)
                for table, rows in before.items():
                    scope, value = ('plan', plan) if G.COLUMNS[table][0][0] == 'plan' else ('map', map_id)
                    self.assertEqual([row for row in applied[table] if row[scope] != value],
                                     [row for row in rows if row[scope] != value], table)
                self.assertIn((name, map_id, 0),
                              [(r['file'], r['map'], r['skipped']) for r in applied['ai_route_skip']])
                replay.apply_path(path)
                self.assertEqual({table: replay.rows(table) for table in tables}, applied)

        print(f'Early route cases run: {cases}')
        self.assertEqual(cases, 4)

    def test_routes_already_shipped_clear_only_false_skips(self):
        replay = self.replay_before_skips()
        edited = Replay(schema_ready=False)
        self.addCleanup(edited.db.close)
        for path in self.files:
            name = os.path.basename(path)
            if name < SKIP_TABLE:
                continue
            if name == LBRS_PIT_ROUTE:
                for source, skipped in ((replay, 0), (edited, 1)):
                    prior = self.copy_replay(source)
                    wrong = prior.apply_path(os.path.join(SQL_DIR, EARLY_RECONCILE))
                    if not skipped:
                        self.assertEqual(wrong, [])
                    for early_route in EARLY_ROUTES:
                        self.assertEqual(prior.db.execute('SELECT skipped FROM ai_route_skip WHERE file = ?',
                                                         (early_route,)).fetchone()[0], skipped)
            if name == UPDATED_RECONCILE:
                for early_route, (plan, _, _) in EARLY_ROUTES.items():
                    if plan in ('lower_blackrock_spire', 'scholomance'):
                        replay.db.execute('UPDATE ai_route_skip SET skipped = 1 WHERE file = ?', (early_route,))
            replay.apply_path(path)
            if name in EARLY_ROUTES:
                replay.db.execute('DELETE FROM ai_route_skip WHERE file = ?', (name,))
                replay.apply_path(path)
            if name == LAST_EXCEPTION:
                replay.db.backup(edited.db)
                for plan, _, _ in EARLY_ROUTES.values():
                    if plan == 'lower_blackrock_spire':
                        row_id, x = edited.db.execute('SELECT rowid, x FROM ai_dungeon_step WHERE plan = ? '
                                                      'AND x BETWEEN 1 AND 100 ORDER BY rowid LIMIT 1', (plan,)).fetchone()
                        # Stay within the old guard's thousandth while changing the stored float.
                        new_x = _f32(x + (0.0001 if x * 1000 < round(x * 1000) else -0.0001))
                        self.assertNotEqual(x, new_x)
                        self.assertEqual(round(x * 1000), round(new_x * 1000))
                        edited.db.execute('UPDATE ai_dungeon_step SET x = ? WHERE rowid = ?', (new_x, row_id))
                    else:
                        edited.db.execute('UPDATE ai_dungeon_step SET comment = ? WHERE rowid = '
                                          '(SELECT MIN(rowid) FROM ai_dungeon_step WHERE plan = ?)', ('Local edit', plan))
            if name > LAST_EXCEPTION:
                edited.apply_path(path)

        for name, (plan, _, _) in EARLY_ROUTES.items():
            with self.subTest(file=name):
                self.assertEqual(replay.db.execute('SELECT skipped FROM ai_route_skip WHERE file = ?', (name,))
                                 .fetchone()[0], 0)
                self.assertEqual(edited.db.execute('SELECT skipped FROM ai_route_skip WHERE file = ?', (name,))
                                 .fetchone()[0], 1)
                if plan == 'lower_blackrock_spire':
                    self.assertEqual(edited.db.execute('SELECT x FROM ai_dungeon_step WHERE rowid = ?', (row_id,))
                                     .fetchone()[0], new_x)
                else:
                    self.assertEqual(edited.db.execute('SELECT COUNT(*) FROM ai_dungeon_step WHERE plan = ? '
                                                       'AND comment = ?', (plan, 'Local edit')).fetchone()[0], 1)

    def test_new_migrations_compare_content(self):
        known = set(exceptions())
        found = []
        for path in self.files:
            name = os.path.basename(path)
            # The generated upgrade is checked against release history by test_route_upgrade_backup.py.
            if name not in known and name not in ROUTE_BACKUP_MIGRATIONS:
                text = _load_sql_file(path)[1]
                if 'ai_' in text and _TARGET.search(text):
                    _, statements = _sql_file_statements(path)
                    found += [f'{name}: {p}' for p in problems(text, name, statements)]
        self.assertEqual(found[:20], [], f'{len(found)} statement(s); guard them with forever/tools/route_guard.py')

    def test_new_guards_hold_on_the_rows_the_earlier_files_leave(self):
        _, results = self.stock_replay()
        # The historical reconciliation is checked above against its original routes.
        self.assertEqual(_unmet(results, skip={*exceptions(), EARLY_RECONCILE}), [])

    def test_the_replay_leaves_the_rows_the_plan_tests_leave(self):
        import test_plan_rows_forever as T
        replay, _ = self.stock_replay()
        for table in ('ai_dungeon_step', 'ai_dungeon_step_unit'):
            by_plan = defaultdict(list)
            for row in replay.rows(table):
                by_plan[str(row['plan']).lower()].append(row)
            for plan in sorted(T.shipped()):
                rows, units = T.final_plan(plan)
                want = rows.values() if table == 'ai_dungeon_step' else units
                self.assertEqual(G.checksum(table, {'plan': plan}, by_plan[plan.lower()]),
                                 G.checksum(table, {'plan': plan}, want), f'{plan}: `{table}`')

    def test_exceptions_are_merged_files_that_need_it(self):
        names = exceptions()
        self.assertEqual(names, sorted(set(names)))
        for name in names:
            self.assertLessEqual(name, LAST_EXCEPTION, 'a new file is never an exception')
            with open(os.path.join(SQL_DIR, name), encoding='utf-8') as f:
                self.assertTrue(problems(f.read()), f'{name} passes the rule, take it off the list')

    def test_columns_are_those_of_the_migrations(self):
        have = {}
        for path in sorted(glob.glob(os.path.join(SQL_DIR, '*.sql'))):
            with open(path, encoding='utf-8') as f:
                text = f.read()
            for table, body in re.findall(r'CREATE TABLE IF NOT EXISTS `(ai_\w+)`\s*\((.*?)\)\s*ENGINE', text, re.S):
                if table in G.COLUMNS:
                    have.setdefault(table, set()).update(re.findall(r'^\s*`(\w+)`', body, re.M))
            for table, column in re.findall(r'ALTER TABLE `(\w+)` ADD COLUMN `(\w+)`', text):
                if table in G.COLUMNS:
                    have[table].add(column)
        self.assertEqual({t: {c[0] for c in cols} for t, cols in G.COLUMNS.items()}, have)


def step(seq, x=1.5, radius=10.0, comment='made up'):
    return {'plan': 'probe', 'leg': 0, 'seq': seq, 'kind': 'move', 'entry': 0, 'x': x, 'y': -2.0625, 'z': 105.905,
            'radius': radius, 'item': 0, 'param': 0, 'door': 0, 'vendor': 0, 'vendor_item': 0, 'vendor_count': 0,
            'object_state': 0, 'flags': 0, 'timeout_s': 0, 'entries': '', 'comment': comment}


STEPS = [step(0), step(1, x=-1234.5678, comment="it's a, \\ test ; AND OR é"), step(2)]
NAME = '2027_01_01_00_tortoisebots_plan_probe_route.sql'


def guard_of(scopes):
    return G.guard_sql('g', scopes, NAME, 33)


def whole(body):
    return 'START TRANSACTION;\n' + body + '\nCOMMIT;\n'


def row_guard(row):
    """The per-row form: a guard that compares every column of one step row."""
    where = ' AND '.join(f'`{c}` IS NULL' if c not in row else
                         f'ABS(`{c}` - ({row[c]})) < 0.005' if k == 'f' else f'`{c}` = {G._literal(row[c])}'
                         for c, k, _n in G.COLUMNS['ai_dungeon_step'])
    return f'SET @g := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE {where});\n'


STEP_GUARD = guard_of([('ai_dungeon_step', {'plan': 'probe'}, STEPS)])
COUNT_GUARD = ("SET @g := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'probe');\n"
               "SET @g := @g = 3 AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'probe' AND `leg` = 0 "
               "AND `seq` = 0 AND `kind` = 'move' AND ABS(`x` - (1.5)) < 0.005) = 1;\n")
REPLACE = ("DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'probe';\n"
           "INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`) SELECT 'probe',0,0,'move' FROM DUAL "
           "WHERE @g = 1;\n")


class Rule(unittest.TestCase):
    def test_float_guard_annotations_do_not_require_type_union_support(self):
        module = runpy.run_path(G.__file__, init_globals={'dict': lambda: {}})
        self.assertIsNone(module['FloatGuard']('0:0', {}).alternates)

    def test_dump_float_rounding_is_accepted_but_a_half_yard_edit_is_kept(self):
        old = step(0, x=-1234.5678)
        dumped = dict(old, x=float(format(_f32(old['x']), '.6g')))
        self.assertGreater(abs(_f32(dumped['x']) - _f32(old['x'])), 0.001)
        sql = whole(guard_of([('ai_dungeon_step', {'plan': 'probe'}, [old])]) + REPLACE)
        float_check = '(SELECT COUNT(*)' + sql.split('AND (SELECT COUNT(*)', 1)[1].split(';', 1)[0]
        for actual, floats_match, should_apply in (
                (dumped, True, True),
                (dict(old, x=old['x'] + 0.009), True, True),
                (dict(old, x=old['x'] + 0.011), False, False),
                (dict(dumped, x=dumped['x'] + 0.5), False, False),
                (dict(dumped, entry=1), True, False),
                (dict(dumped, stand_leash_yd=0), False, False)):
            replay = Replay()
            with self.subTest(actual=actual), closing(replay.db):
                replay.db.execute(
                    "INSERT INTO ai_dungeon_step (plan, leg, seq, kind, entry, x, y, z, radius, comment, stand_leash_yd) "
                    "VALUES ('probe', 0, 0, 'move', :entry, :x, :y, :z, :radius, :comment, :stand_leash_yd)",
                    {'stand_leash_yd': None, **actual})
                self.assertEqual(replay.db.execute(f'SELECT {float_check}').fetchone()[0], int(floats_match))
                replay.apply(NAME, sql)
                self.assertEqual(replay.db.execute('SELECT skipped FROM ai_route_skip').fetchone()[0],
                                 int(not should_apply))

    def test_a_later_file_with_an_exact_float_guard_is_found(self):
        exact = ('SET @g := (SELECT CONCAT(COUNT(*), \':\', COALESCE(SUM(CRC32(SHA2('
                 + G.row_expr('ai_dungeon_step', exact_floats=True)
                 + ", 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'probe') = '1:1';\n")
        sql = whole(exact + G.record_sql('g', NAME, 33) + '\n' + REPLACE)
        self.assertTrue(any('0.01' in problem for problem in problems(sql, NAME)), NAME)

    def assertRefused(self, body, because=''):
        found = problems(whole(body), NAME)
        self.assertTrue(any(because in p for p in found), f'{found}\n{body}')

    def assertAccepted(self, body):
        self.assertEqual(problems(whole(body), NAME), [])

    def test_counts_only_are_refused(self):
        self.assertRefused(COUNT_GUARD + REPLACE, 'comparing')
        self.assertRefused("DELETE FROM `ai_dungeon_step` WHERE `plan` = 'probe';", 'comparing')
        self.assertRefused(COUNT_GUARD + "DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'probe' AND `leg` = 0 "
                                         "AND `seq` = 0;", 'comparing')

    def test_the_content_guard_is_accepted(self):
        self.assertAccepted(STEP_GUARD + REPLACE)
        narrowed = STEP_GUARD.replace('INSERT INTO `ai_route_skip`',
                                      "SET @g := @g = 1 AND (SELECT COUNT(*) FROM `ai_dungeon_leg`) > 0;\n"
                                      'INSERT INTO `ai_route_skip`')
        self.assertAccepted(narrowed + REPLACE)

    def test_the_guard_must_cover_the_rows_it_deletes(self):
        def refused(delete):
            self.assertRefused(STEP_GUARD + delete, 'comparing')

        refused("DELETE FROM `ai_dungeon_step_unit` WHERE @g = 1 AND `plan` = 'probe';")
        refused("DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'other';")
        refused("DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `leg` = 0;")
        self.assertRefused(STEP_GUARD + "DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'probe' OR 1 = 1;")
        self.assertRefused(STEP_GUARD + "DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'probe' || 1;")
        self.assertRefused(STEP_GUARD + "SET @g := 1;\n" + REPLACE, 'comparing')
        self.assertRefused(STEP_GUARD + "SET @g := @g = 1 AND 0 OR 1;\n" + REPLACE, 'comparing')
        self.assertRefused(STEP_GUARD.replace('QUOTE(`comment`)', "''") + REPLACE, 'comparing')
        legs = guard_of([('ai_dungeon_step', {'plan': 'probe', 'leg': [1, 2]}, STEPS)])
        self.assertAccepted(legs + "DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'probe' AND `leg` = 2;")
        self.assertRefused(legs + "DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'probe' AND `leg` IN (2,3);",
                           'comparing')

    def test_every_table_needs_its_own_scope(self):
        tactic = "DELETE FROM `ai_boss_tactic` WHERE @g = 1 AND `map` = 33;"
        self.assertRefused(STEP_GUARD + REPLACE + tactic, 'comparing')
        both = guard_of([('ai_dungeon_step', {'plan': 'probe'}, STEPS), ('ai_boss_tactic', {'map': 33}, [])])
        self.assertAccepted(both + REPLACE + tactic)
        self.assertEqual(problems("DELETE FROM `ai_boss_tactic` WHERE `map` = 33;"), [])

    def test_an_insert_of_a_guarded_file_takes_the_guard(self):
        delete = "DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'probe';\n"
        head = 'INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`) '
        for insert in (head + "VALUES ('probe',0,0,'move');",
                       head.replace('INSERT', 'INSERT IGNORE') + "VALUES ('probe',0,0,'move');",
                       head + "SELECT 'probe',0,0,'move' FROM DUAL;",
                       head + "SELECT 'probe',0,0,'move' FROM DUAL WHERE @other = 1;",
                       head + "SELECT 'probe',0,0,'move' FROM DUAL WHERE @g = 1 OR 1;",
                       head + "SELECT 'probe',0,0,'move' FROM DUAL WHERE @g = 1 UNION SELECT 'probe',0,1,'move';",
                       "INSERT INTO `ai_dungeon_leg` (`plan`,`leg`) VALUES ('probe',0);"):
            self.assertRefused(STEP_GUARD + delete + insert, 'INSERT')

    def test_a_guarded_file_is_one_transaction(self):
        for text in (STEP_GUARD + REPLACE, 'START TRANSACTION;\n' + STEP_GUARD + REPLACE,
                     REPLACE + whole(STEP_GUARD), STEP_GUARD + whole(REPLACE) + REPLACE,
                     whole(STEP_GUARD + 'COMMIT;\nSTART TRANSACTION;\n' + REPLACE),
                     whole(STEP_GUARD + 'CREATE TABLE IF NOT EXISTS `t` (`a` int);\n' + REPLACE)):
            self.assertTrue(any('transaction' in p for p in problems(text, NAME)), text)

    def test_a_content_guard_records_its_skip(self):
        record = STEP_GUARD[STEP_GUARD.index('INSERT INTO `ai_route_skip`'):STEP_GUARD.index('SELECT @g AS')]
        for wrapped in (record.replace(' FROM DUAL ', '\n  FROM DUAL\n  '),
                        record.replace(' SELECT ', '\n  SELECT ').replace(' FROM DUAL ', '\n  FROM DUAL ')):
            self.assertAccepted(STEP_GUARD.replace(record, wrapped) + REPLACE)
        self.assertRefused(STEP_GUARD.replace(record, '') + REPLACE, 'ai_route_skip')
        self.assertRefused(STEP_GUARD.replace(NAME, 'another_file.sql') + REPLACE, 'ai_route_skip')
        self.assertRefused(STEP_GUARD + "SET @g := @g = 1 AND 0;\n" + REPLACE, 'ai_route_skip')
        self.assertRefused(STEP_GUARD + STEP_GUARD.replace('@g', '@h') + REPLACE, 'one guard')

    def test_a_file_that_records_a_skip_is_named_after_the_table(self):
        earlier = ('2026_12_20_00_a.sql', ''.join(Database.insert('ai_dungeon_step', row) for row in STEPS))
        name = '2026_12_23_38_tortoisebots_plan_probe_route.sql'
        delete = "DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'probe' AND `leg` = 0 AND `seq` = 0;"
        record = G.record_sql('g', name, 33) + '\n'
        for text in (row_guard(STEPS[0]) + record + delete,
                     G.guard_sql('g', [('ai_dungeon_step', {'plan': 'probe'}, STEPS)], name, 33) + delete):
            self.assertEqual(problems(whole(text), name), [])
            found = unmet([earlier, (name, whole(text))])
            self.assertTrue(len(found) == 1 and name in found[0] and 'rename' in found[0], found)
        # a per-row guard with a wrong value is reported under an old name too
        wrong = unmet([earlier, (name, whole(row_guard(step(0, radius=99.0)) + record + delete))])
        self.assertEqual(len(wrong), 2, wrong)
        # without the record line yet, the refusal already names the table's file
        found = problems(whole(row_guard(STEPS[0]) + delete), name)
        self.assertTrue(any(SKIP_TABLE in p and 'record_sql' in p for p in found), found)

    def test_updates_and_other_verbs(self):
        self.assertAccepted("UPDATE `ai_dungeon_step` SET `z` = 2 WHERE `plan` = 'probe' AND `leg` = 0 AND "
                            "`seq` = 0 AND ABS(`z` - (1)) < 0.005;")
        self.assertRefused("UPDATE `ai_dungeon_step` SET `z` = 2 WHERE `plan` = 'probe' AND `leg` = 0 AND `seq` = 0;")
        self.assertRefused(COUNT_GUARD + "UPDATE `ai_dungeon_step` SET `seq` = `seq` + 1000 WHERE @g = 1 AND "
                                         "`plan` = 'probe' AND `seq` BETWEEN 1 AND 9;")
        self.assertRefused("REPLACE INTO `ai_dungeon_step` (`plan`) VALUES ('probe');")
        self.assertRefused("INSERT INTO `ai_dungeon_step` (`plan`) VALUES ('probe') ON DUPLICATE KEY UPDATE `x` = 1;")
        self.assertRefused('TRUNCATE TABLE `ai_dungeon_step`;')
        self.assertAccepted("INSERT IGNORE INTO `ai_dungeon_step` (`plan`) VALUES ('probe');")
        self.assertAccepted("INSERT INTO `ai_dungeon_step` (`plan`) VALUES ('probe') ON DUPLICATE KEY UPDATE "
                            "`seq` = `seq`;")

    def test_a_guard_on_every_column_of_the_rows_is_accepted(self):
        guard = row_guard(STEPS[0])
        delete = "DELETE FROM `ai_dungeon_step` WHERE `plan` = 'probe' AND `leg` = 0 AND `seq` = %d AND @g = 1;"
        record = G.record_sql('g', NAME, 33) + '\n'
        self.assertAccepted(guard + record + delete % 0)
        self.assertRefused(guard + record + delete % 1, 'comparing')
        self.assertRefused(guard + delete % 0, 'ai_route_skip')   # this skip would be silent too

    def test_the_replay_declares_the_columns_as_the_migrations_do(self):
        replay = Replay()
        replay.apply('a.sql', "INSERT INTO `ai_dungeon_plan` (`plan`, `map`) VALUES ('probe', 33);")
        row = replay.rows('ai_dungeon_plan')[0]
        self.assertEqual((row['interrupt_spells'], row['cc_never']), ('', ''))

    def test_replay_uses_the_schema_at_the_time_of_each_migration(self):
        replay = Replay(schema_ready=False)
        table = 'ai_dungeon_probe'
        replay.apply('create.sql', f'CREATE TABLE `{table}` (`id` int NOT NULL, PRIMARY KEY (`id`));')
        migration = f"""
SET @s := (SELECT IF(COUNT(*) = 0,
  'ALTER TABLE `{table}` ADD COLUMN `x` float NOT NULL DEFAULT 0 AFTER `id`', 'DO 0')
  FROM information_schema.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = '{table}' AND COLUMN_NAME = 'x');
PREPARE stmt FROM @s;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;
INSERT INTO `{table}` (`id`, `x`) VALUES (1, 1.123456789)
  ON DUPLICATE KEY UPDATE `x` = VALUES(`x`);
"""
        for _ in range(2):
            replay.apply('alter.sql', migration)
            self.assertEqual(replay.rows(table), [{'id': 1, 'x': _f32(1.123456789)}])

    def test_replay_reports_unknown_route_sql_with_its_line_and_rolls_back(self):
        replay = Replay()
        text = ("# put the comment before the first statement\nSTART TRANSACTION;\n"
                "INSERT INTO `ai_dungeon_plan` (`plan`, `map`) VALUES ('probe; # not a comment', 33);\n"
                "UNSUPPORTED `ai_dungeon_plan`;\nCOMMIT;\n")
        with self.assertRaisesRegex(ValueError, 'probe.sql:4: unsupported SQL'):
            replay.apply('probe.sql', text)
        self.assertEqual(replay.rows('ai_dungeon_plan'), [])

    def test_a_wrong_expected_value_fails(self):
        earlier = ''.join(Database.insert('ai_dungeon_step', row) for row in STEPS)
        delete = "DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'probe';\n"
        right = whole(STEP_GUARD + delete)
        self.assertEqual(unmet([('2027_01_01_00_a.sql', earlier), (NAME, right)]), [])
        stale = whole(guard_of([('ai_dungeon_step', {'plan': 'probe'}, STEPS[:2])]) + delete)
        for text in (stale, whole(guard_of([('ai_dungeon_step', {'plan': 'probe'}, STEPS),
                                             ('ai_boss_tactic', {'map': 33}, [])]).replace("'0:0'", "'0:5'") + delete)):
            found = unmet([('2027_01_01_00_a.sql', earlier), (NAME, text)])
            self.assertTrue(found and NAME in found[0], found)
        counted = whole(COUNT_GUARD.replace('@g = 3', '@g = 4') + delete)
        self.assertTrue(unmet([('2027_01_01_00_a.sql', earlier), (NAME, counted)]))

    def test_the_plan_replay_reads_the_guard(self):
        import test_plan_rows_forever as T
        rows = {(s['leg'], s['seq']): dict(s) for s in STEPS}
        sql = whole(STEP_GUARD + "DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'probe';")
        self.assertEqual(T.apply_migration(rows, [], sql, 'probe')[0], {})
        rows[(0, 2)]['radius'] = 12.0
        self.assertEqual(T.apply_migration(rows, [], sql, 'probe')[0], rows)


class Database(unittest.TestCase):
    """The guard as a real server computes it."""

    def setUp(self):
        # Skipped test by test: a file in which no test ran counts as failed for the tools runner.
        if not os.environ.get('TB_SCRATCH_MYSQL'):
            self.skipTest('no scratch database (set TB_SCRATCH_MYSQL)')

    def sql(self, script):
        run = subprocess.run(shlex.split(os.environ['TB_SCRATCH_MYSQL'])
                             + ['--batch', '--skip-column-names', '--default-character-set=utf8mb4'],
                             input=script.encode('utf-8'), capture_output=True, timeout=300)
        self.assertEqual(run.returncode, 0, run.stderr.decode('utf-8', 'replace'))
        return run.stdout.decode('utf-8').split()

    def create(self):
        script = ''.join(f'DROP TABLE IF EXISTS `{t}`;\n' for t in G.COLUMNS)
        for path in sorted(glob.glob(os.path.join(SQL_DIR, '*.sql'))):
            with open(path, encoding='utf-8') as f:
                text = f.read()
            if 'CREATE TABLE' in text or 'ALTER TABLE' in text:
                if re.search(r'(CREATE TABLE IF NOT EXISTS|ALTER TABLE) `(%s)`' % '|'.join(G.COLUMNS), text):
                    script += ''.join(s + ';\n' for s in _sql_statements(text)
                                      if re.match(r'\s*(CREATE TABLE|SET @|PREPARE|EXECUTE|DEALLOCATE)', s))
        self.sql(script)

    @staticmethod
    def insert(table, row):
        def value(v):
            if v is None:
                return 'NULL'
            return "'" + v.replace('\\', '\\\\').replace("'", "''") + "'" if isinstance(v, str) else repr(v)
        return (f'INSERT INTO `{table}` ({", ".join(f"`{c}`" for c in row)}) VALUES '
                f'({", ".join(value(v) for v in row.values())});\n')

    def held(self, rows, guard, change=''):
        out = self.sql('DELETE FROM `ai_dungeon_step`;\n' + ''.join(self.insert('ai_dungeon_step', r) for r in rows)
                       + change + guard)
        return out[-1]

    def test_the_expected_value_is_the_servers_and_any_change_breaks_it(self):
        self.create()
        extra = dict(step(3, x=0.0005), y=-0.0005, z=1.0625, radius=1234567.0, ledge='NULL', stand_leash_yd=2.5,
                     patrol_wait_s=0, hook='', flags=4294967295, comment='')
        rows = STEPS + [extra]
        guard = guard_of([('ai_dungeon_step', {'plan': 'probe'}, rows)])
        self.assertEqual(self.held(rows, guard), '1')
        value = self.sql(G.value_sql('ai_dungeon_step', {'plan': 'probe'}))[0]
        self.assertEqual(value, G.checksum('ai_dungeon_step', {'plan': 'probe'}, rows))
        for change in ('`x` = `x` + 0.5 WHERE `seq` = 0', "`comment` = 'mine' WHERE `seq` = 0",
                       '`rest_hp_pct` = 0 WHERE `seq` = 0', "`hook` = NULL WHERE `seq` = 3",
                       '`radius` = 12 WHERE `seq` IN (0, 2)', '`seq` = 9 WHERE `seq` = 2'):
            self.assertEqual(self.held(rows, guard, f'UPDATE `ai_dungeon_step` SET {change};\n'), '0', change)

    def test_a_route_file_records_only_a_real_skip(self):
        self.create()
        with open(os.path.join(SQL_DIR, SKIP_TABLE), encoding='utf-8') as f:
            self.sql('DROP TABLE IF EXISTS `ai_route_skip`;\n' + f.read())
        changes = ("DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'probe';\n"
                   'INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`) '
                   "SELECT 'probe', 0, 7, 'move' FROM DUAL WHERE @g = 1;")
        route = whole(STEP_GUARD + changes)
        self.assertEqual(problems(route, NAME), [])
        shipped = ''.join(self.insert('ai_dungeon_step', row) for row in STEPS)
        reset = 'DELETE FROM `ai_dungeon_step`;\n' + shipped
        state = 'SELECT `map`, `skipped` FROM `ai_route_skip`;\nSELECT COUNT(*) FROM `ai_dungeon_step`;\n'
        self.sql(reset + route + route)   # applied, then run again: not a skip
        self.assertEqual(self.sql(state), ['33', '0', '1'])
        self.sql('DELETE FROM `ai_route_skip`;\n' + reset + 'UPDATE `ai_dungeon_step` SET `z` = 1 WHERE `seq` = 0;\n'
                 + route + route)   # an owner's edit: kept, and recorded
        self.assertEqual(self.sql(state), ['33', '1', '3'])
        self.sql(reset + route)   # the shipped rows are back and the file is run once more
        self.assertEqual(self.sql(state), ['33', '0', '1'])

    def test_every_table_reads_the_same_as_python(self):
        self.create()
        for table, columns in G.COLUMNS.items():
            made = [{name: {'s': f"t{n}'é,", 'i': n, 'f': n + 0.125}[kind] for name, kind, _null in columns}
                    for n in (1, 2)]
            self.sql(''.join(self.insert(table, r) for r in made))
            key = columns[0][0]
            where = {key: [1, 2]} if columns[0][1] == 'i' else {key: made[0][key]}
            self.assertEqual(self.sql(G.value_sql(table, where))[0], G.checksum(table, where, made), table)


if __name__ == '__main__':
    sys.exit(run_counted_tests())
