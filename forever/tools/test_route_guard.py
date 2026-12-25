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
import glob
import os
import re
import shlex
import sqlite3
import struct
import subprocess
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'forever', 'tools'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import route_guard as G  # noqa: E402
from test_boss_tactics_sql import _sql_statements  # noqa: E402

SQL_DIR = os.path.join(ROOT, 'forever', 'sql', 'world')
EXCEPTIONS = os.path.join(ROOT, 'forever', 'tools', 'route_guard_exceptions.txt')
# The newest migration merged before the rule. No later file may be listed as an exception.
LAST_EXCEPTION = '2026_12_25_13_tortoisebots_plan_blackfathom_deeps_route_1225.sql'
# The migration that creates ai_route_skip: a file that writes there comes after it.
SKIP_TABLE = '2026_12_25_14_tortoisebots_route_skips.sql'

_STRING = re.compile(r"'(?:[^'\\]|\\.|'')*'", re.S)
_TARGET = re.compile(r'\b(ai_dungeon_\w+|ai_boss_stand|ai_boss_tactic)\b')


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
    m = re.search(r'\bON\s+DUPLICATE\s+KEY\s+UPDATE\s+(.*)', masked, re.I | re.S)
    return bool(m) and not all(re.fullmatch(r'\s*`?(\w+)`?\s*=\s*`?\1`?\s*', part) for part in m.group(1).split(','))


def problems(text, name=None):
    """One line per statement of a migration that takes plan rows away without comparing their content."""
    statements = _sql_statements(text)
    changes = []
    for s in statements:
        m = re.match(r'\s*(DELETE|UPDATE|REPLACE|TRUNCATE|DROP\s+TABLE|INSERT)\b', s, re.I)
        target = m and _TARGET.search(_mask(s)[0])
        if target and (m.group(1).upper() != 'INSERT' or _overwrites(_mask(s)[0])):
            changes.append(target.group(1))
    if not any(t.startswith('ai_dungeon_') for t in changes):
        return []   # a file of boss tactics or stands alone is not a plan file

    found, content, rows = [], {}, {}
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
    elif guards:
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
        if (literal and at > last_set and statement.strip() == G.record_sql(var, literal.group(1), literal.group(2))[:-1]
                and name in (None, literal.group(1))):
            return []
    return [f'no record of a skip: put the ai_route_skip line (route_guard.record_sql; guard_sql writes it) with this '
            f'file\'s name after the last SET @{var}. The name must sort after {SKIP_TABLE}']


def _schema():
    """{table: (column definitions, primary key)} as the migrations declare them, for sqlite."""
    columns, keys = {t: {} for t in G.COLUMNS}, {}
    for path in sorted(glob.glob(os.path.join(SQL_DIR, '*.sql'))):
        with open(path, encoding='utf-8') as f:
            text = f.read()
        found = re.findall(r'CREATE TABLE IF NOT EXISTS `(ai_\w+)`\s*\((.*?)\)\s*ENGINE', text, re.S)
        lines = [(t, line) for t, body in found if t in G.COLUMNS for line in body.split('\n')]
        lines += [(t, line) for t, line in re.findall(r"ALTER TABLE `(\w+)` ADD COLUMN (`(?:[^']|'')*?)(?: AFTER `\w+`)?'\s*,?[ \t]*\n",
                                                       text) if t in G.COLUMNS]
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


class Replay:
    """The plan tables as the migrations leave them on an empty database, replayed in sqlite. Floats are kept as the
    4-byte value the server stores, so a guard compares as it does there. A statement it cannot run raises."""

    def __init__(self):
        self.db = sqlite3.connect(':memory:', isolation_level=None)
        self.db.row_factory = sqlite3.Row
        self.db.create_function('f32', 1, _f32)
        self.db.create_function('IF', 3, lambda test, yes, no: yes if test else no)
        for table, (columns, key) in _schema().items():
            self.db.execute(f'CREATE TABLE `{table}` ({", ".join(columns)}, PRIMARY KEY ({key}))')
            floats = ', '.join(f'`{c}` = f32(`{c}`)' for c, kind, _n in G.COLUMNS[table] if kind == 'f')
            for event in ('INSERT', 'UPDATE') if floats else ():
                self.db.execute(f'CREATE TRIGGER `{table}_{event}` AFTER {event} ON `{table}` BEGIN '
                                f'UPDATE `{table}` SET {floats} WHERE rowid = NEW.rowid; END')
        self.db.execute('CREATE TABLE DUAL (x); ')
        self.db.execute('INSERT INTO DUAL VALUES (1)')
        # the spawns a guard asks the core for: the replay is of a world that has them
        self.db.execute('CREATE TABLE creature (guid, id, map, position_x, position_y, position_z)')

    def rows(self, table):
        return [dict(r) for r in self.db.execute(f'SELECT * FROM `{table}`')]

    def _temporary(self, statement):
        """A migration's own scratch table of rows, with floats as the plan tables keep them."""
        name = re.match(r'\s*CREATE\s+TEMPORARY\s+TABLE\s+`?(\w+)', statement, re.I).group(1)
        body = statement[:statement.rindex(')') + 1]
        self.db.execute(re.sub(r'\bCOLLATE\s+\w+|\bCHARACTER\s+SET\s+\w+', '', body, flags=re.I))
        floats = ', '.join(f'`{c}` = f32(`{c}`)' for c in re.findall(r'`(\w+)`\s+float', body, re.I))
        if floats:
            self.db.execute(f'CREATE TEMP TRIGGER `{name}_f` AFTER INSERT ON `{name}` BEGIN '
                            f'UPDATE `{name}` SET {floats} WHERE rowid = NEW.rowid; END')
        return name

    def apply(self, name, text):
        """Runs one migration. Returns what is wrong with its guards on the rows the files before it left."""
        temporary = []
        try:
            return self._apply(name, text, temporary)
        finally:
            for table in temporary:
                self.db.execute(f'DROP TABLE `{table}`')

    def _apply(self, name, text, temporary):
        variables, used, wrong = {}, set(), []
        for guid, entry, z in re.findall(r'FROM `?creature`? WHERE `?guid`? = (\d+) AND `?id`? = (\d+) AND '
                                         r'ABS\(`?position_z`? - \(?(-?[\d.]+)', text):
            self.db.execute('INSERT INTO creature (guid, id, position_z) VALUES (?, ?, ?)',
                            (int(guid), int(entry), float(z)))
        for statement in _sql_statements(text):
            masked, literals = _mask(statement)
            if re.match(r'\s*CREATE\s+TEMPORARY\s+TABLE\b', masked, re.I):
                temporary.append(self._temporary(statement))
                continue
            assigned = re.match(r'\s*SET\s+@(\w+)\s*:?=\s*(.*)', masked, re.I | re.S)
            if not assigned and not (re.match(r'\s*(DELETE|UPDATE|INSERT|REPLACE)\b', masked, re.I)
                                     and (_TARGET.search(masked) or any(t in masked for t in temporary))):
                continue   # schema, transaction words and other tables
            if re.search(r'information_schema', statement, re.I):
                continue   # the column migrations: the tables above already have every column
            content = G.parse(statement)
            if content:
                var, narrows, table, count, where, want = content
                got = G.checksum(table, where, self.rows(table), count)
                if got != want:
                    wrong.append(f'{name}: the guard expects {want} in `{table}`, the earlier files leave {got}')
                variables[var] = int(got == want and (not narrows or variables.get(var) == 1))
                continue
            used.update(re.findall(r'@(\w+)\s*=\s*1', masked))
            sql = (assigned.group(2) if assigned else masked).replace('<=>', ' IS ')
            sql = re.sub(r'@(\w+)', lambda m: str(variables.get(m.group(1), 'NULL')), sql)
            sql = re.sub(r"'(\d+)'", lambda m: _sqlite_text(literals[int(m.group(1))]), sql)
            if assigned:
                variables[assigned.group(1)] = self.db.execute(f'SELECT {sql}').fetchone()[0]
                continue
            sql = re.sub(r'^\s*INSERT\s+IGNORE\b', 'INSERT OR IGNORE', sql, flags=re.I)
            duplicate = re.search(r'\bON\s+DUPLICATE\s+KEY\s+UPDATE\s+(.*)', sql, re.I | re.S)
            if duplicate:
                sql = sql[:duplicate.start()]
                if _overwrites(masked):
                    key = self.db.execute('SELECT group_concat(name) FROM pragma_table_info(?) WHERE pk',
                                          (_TARGET.search(masked).group(1),)).fetchone()[0]
                    sql += f' ON CONFLICT ({key}) DO UPDATE SET ' + re.sub(
                        r'VALUES\s*\(\s*`?(\w+)`?\s*\)', r'excluded.`\1`', duplicate.group(1), flags=re.I)
                else:
                    sql = re.sub(r'^\s*INSERT\b', 'INSERT OR IGNORE', sql, flags=re.I)
            self.db.execute(sql)
        return wrong + [f'{name}: the guard @{v} does not hold on the rows the earlier files leave'
                        for v in sorted(used) if variables.get(v) != 1 and not wrong]


def _sqlite_text(literal):
    """A MySQL string literal as sqlite reads it."""
    escapes = {'0': '\0', 'n': '\n', 'r': '\r', 't': '\t', 'Z': '\x1a'}
    body = re.sub(r"\\(.)|''", lambda m: "'" if m.group(1) is None else escapes.get(m.group(1), m.group(1)),
                  literal[1:-1], flags=re.S)
    return "'" + body.replace("'", "''") + "'"


def unmet(files, skip=()):
    """The guards of the new files among (name, text) that do not hold on what the files before them leave. A file is
    new when its name is after the last merged one, or it has a content guard or records a skip; `skip` names the
    known exceptions."""
    replay, found = Replay(), []
    for name, text in sorted(files):
        wrong = replay.apply(name, text)
        writes = any(G.parse(s) or re.match(r'\s*INSERT\b[^(]*\bai_route_skip\b', s, re.I)
                     for s in _sql_statements(text))
        if writes and name <= SKIP_TABLE:
            found.append(f'{name}: it writes to ai_route_skip before {SKIP_TABLE} creates that table (files run in name '
                         'order), so a new server would not start: rename it to sort after that file, and give its '
                         'ai_route_skip line the new name')
        new = name not in skip and (name > LAST_EXCEPTION or writes)
        found += wrong if new else []
    return found


def exceptions():
    with open(EXCEPTIONS, encoding='utf-8') as f:
        return [line.strip() for line in f if line.strip() and not line.startswith('#')]


class Repository(unittest.TestCase):
    def test_new_migrations_compare_content(self):
        known = set(exceptions())
        found = []
        for path in sorted(glob.glob(os.path.join(SQL_DIR, '*.sql'))):
            name = os.path.basename(path)
            if name not in known:
                with open(path, encoding='utf-8') as f:
                    found += [f'{name}: {p}' for p in problems(f.read(), name)]
        self.assertEqual(found[:20], [], f'{len(found)} statement(s); guard them with forever/tools/route_guard.py')

    def test_new_guards_hold_on_the_rows_the_earlier_files_leave(self):
        texts = []
        for path in sorted(glob.glob(os.path.join(SQL_DIR, '*.sql'))):
            with open(path, encoding='utf-8') as f:
                texts.append((os.path.basename(path), f.read()))
        self.assertEqual(unmet(texts, skip=set(exceptions())), [])

    def test_the_replay_leaves_the_rows_the_plan_tests_leave(self):
        import test_plan_rows_forever as T
        replay = Replay()
        for path in sorted(glob.glob(os.path.join(SQL_DIR, '*.sql'))):
            with open(path, encoding='utf-8') as f:
                replay.apply(os.path.basename(path), f.read())
        for table in ('ai_dungeon_step', 'ai_dungeon_step_unit'):
            have = replay.rows(table)
            for plan in sorted(T.shipped()):
                rows, units = T.final_plan(plan)
                want = rows.values() if table == 'ai_dungeon_step' else units
                self.assertEqual(G.checksum(table, {'plan': plan}, have), G.checksum(table, {'plan': plan}, want),
                                 f'{plan}: `{table}`')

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

    def test_a_wrong_expected_value_fails(self):
        earlier = ''.join(Database.insert('ai_dungeon_step', row) for row in STEPS)
        delete = "DELETE FROM `ai_dungeon_step` WHERE @g = 1 AND `plan` = 'probe';\n"
        right = whole(STEP_GUARD + delete)
        self.assertEqual(unmet([('2027_01_01_00_a.sql', earlier), (NAME, right)]), [])
        stale = whole(guard_of([('ai_dungeon_step', {'plan': 'probe'}, STEPS[:2])]) + delete)
        for text in (stale, whole(guard_of([('ai_dungeon_step', {'plan': 'probe'}, STEPS),
                                             ('ai_boss_tactic', {'map': 33}, '1:5')]) + delete)):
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
        for change in ('`x` = `x` + 0.01 WHERE `seq` = 0', "`comment` = 'mine' WHERE `seq` = 0",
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
    unittest.main()
