#!/usr/bin/env python3
"""The content guard of a migration that replaces dungeon plan rows.

A guard that counts rows lets the file delete rows the server owner changed himself. This one compares what
is in the rows: for each table and scope, the row count and a checksum of the text and integer columns,
computed by the database. The result is the same on MySQL 8 and MariaDB:

* strings go through QUOTE(), so NULL, '' and a comma inside a text cannot be taken for one another;
* FLOAT columns normally allow a difference of 0.01 from the shipped values in the row with the same primary key.
  A migration can instead require an exact match to the shipped FLOAT or the value restored from a six-digit dump.

The skip reconciliation uses exact stored coordinates so it can distinguish smaller edits.

Use it in a new route file, whose name sorts after 2026_12_25_09_tortoisebots_route_skips.sql:

    import route_guard as G
    print('START TRANSACTION;')
    print(G.guard_sql('g_route', [
        ('ai_dungeon_step', {'plan': 'x'}, steps),           # steps: the rows the file expects to find
        ('ai_dungeon_step_unit', {'plan': 'x'}, units),
    ], '2027_01_01_00_tortoisebots_plan_x_route.sql', 33))   # the file's own name and its dungeon's map
    ...                                                      # the changes
    print('COMMIT;')

Condition every DELETE, UPDATE and INSERT of plan rows on `@g_route = 1` (`INSERT ... SELECT ... WHERE @g_route = 1`):
after a skipped DELETE an unguarded INSERT hits the primary key and the server does not start. Give every table the
file replaces its own scope, all in the one guard. The file is one transaction, with nothing in it that commits by
itself (CREATE, ALTER, DROP, TRUNCATE, RENAME, PREPARE) and no MyISAM table: those cannot be rolled back. A skip is
recorded in ai_route_skip and the server names it at its start. The expected rows are what the earlier files leave:
take them from those files, or from a scratch database with all of them applied. Use binary results or select
`x + 0e0` for FLOAT columns to keep their stored precision.

forever/tools/test_route_guard.py fails a new migration that replaces plan rows without this.
"""
from __future__ import annotations

import hashlib
import math
import re
import struct
import textwrap
import zlib
from dataclasses import dataclass

# table -> columns in checksum order: name:type, type s text, i integer, f float, a trailing ? marks a column that
# may be NULL. A column a later migration adds goes at the END (files already merged keep the shorter list).
_SPEC = {
    'ai_dungeon_plan': 'plan:s map:i cc_priority:s cc_always:s kill_first:s cc_never:s interrupt_spells:s source:s '
                       'comment:s',
    'ai_dungeon_leg': 'plan:s leg:i name:s comment:s',
    'ai_dungeon_leg_need': 'plan:s leg:i item:i mode:i pick:i object:i name:s how:s comment:s',
    'ai_dungeon_step': 'plan:s leg:i seq:i kind:s entry:i x:f y:f z:f radius:f item:i param:i door:i vendor:i '
                       'vendor_item:i vendor_count:i object_state:i ledge:s? stand_leash_yd:f? step_off_yd:f? '
                       'patrol_wait_s:i? patrol_clear_yd:f? pull_no_healer:i? rest_hp_pct:i? rest_mana_pct:i? hook:s? '
                       'flags:i timeout_s:i entries:s comment:s',
    'ai_dungeon_step_unit': 'plan:s leg:i seq:i idx:i entry:i x:f y:f z:f role:s comment:s',
    'ai_dungeon_boss': 'map:i entry:i name:s',
    'ai_boss_stand': 'map:i boss_entry:i anchor:i anchor_x:f anchor_y:f anchor_r:f role:s window_spell:i aura:i side:i '
                     'seq:i x:f y:f z:f dx:f dy:f slots:i hold_ms:i release_anchor:i window_signal:s comment:s',
    'ai_boss_tactic': 'map:i boss_entry:i kind:s target_entry:i spell_id:i priority:i param:f burn_order:s hp_min:i '
                      'hp_max:i bot_aura:i tactic_mode:s window_s:f cycle_spell:i cycle_s:f spot_x:f spot_y:f spot_z:f '
                      'healers:i comment:s',
}
COLUMNS = {table: [(c.split(':')[0], c.split(':')[1][0], c.endswith('?')) for c in spec.split()]
           for table, spec in _SPEC.items()}
# The shortest list a merged guard may use: the columns of 2026-12-25. Never raise these.
FIRST_COUNT = {'ai_dungeon_plan': 9, 'ai_dungeon_leg': 4, 'ai_dungeon_leg_need': 9, 'ai_dungeon_step': 29,
               'ai_dungeon_step_unit': 10, 'ai_dungeon_boss': 3, 'ai_boss_stand': 21, 'ai_boss_tactic': 20}
FLOAT_KEYS = {
    'ai_dungeon_step': ('plan', 'leg', 'seq'),
    'ai_dungeon_step_unit': ('plan', 'leg', 'seq', 'idx'),
    'ai_boss_stand': ('map', 'boss_entry', 'anchor', 'role', 'window_spell', 'side', 'seq'),
    'ai_boss_tactic': ('map', 'boss_entry', 'kind', 'target_entry', 'spell_id', 'hp_min', 'hp_max'),
}
FLOAT_TOLERANCE = 0.01


def row_expr(table, count=None, *, exact_floats=False, omit_floats=False):
    """The SQL text of one row of `table`, from its first `count` columns (all of them by default)."""
    parts = []
    for name, kind, nullable in COLUMNS[table][:count]:
        if omit_floats and kind == 'f':
            continue
        if kind == 's':
            parts.append(f'QUOTE(`{name}`)')
        else:
            value = f'`{name}`'
            if kind == 'f':
                # WKB encodes the exact double representation of the stored float.
                value = (f'HEX(ST_AsWKB(POINT(`{name}`, 0)))' if exact_floats
                         else f'CAST(FLOOR(`{name}` * 1000 + 0.5) AS SIGNED)')
            parts.append(f"IFNULL({value}, 'N')" if nullable else value)
    return "CONCAT_WS(',', " + ', '.join(parts) + ')'


def _stored_float(value):
    return struct.unpack('<f', struct.pack('<f', float(value)))[0]


def _restored_float(value):
    return None if value is None else _stored_float(format(value, '.6g'))


def row_text(table, row, count=None, *, exact_floats=False, omit_floats=False):
    """What `row_expr` gives in the database for this row (a dict; a column that may be NULL may be left out)."""
    parts = []
    for name, kind, nullable in COLUMNS[table][:count]:
        if omit_floats and kind == 'f':
            continue
        value = row.get(name) if nullable else row[name]
        if kind == 's':
            if value is None:
                parts.append('NULL')
            else:
                text = str(value).replace('\\', '\\\\').replace("'", "\\'").replace('\0', '\\0').replace('\x1a', '\\Z')
                parts.append(f"'{text}'")
        elif value is None:
            parts.append('N')
        elif kind == 'f':
            stored = _stored_float(value)
            parts.append(struct.pack('<BIdd', 1, 1, stored, 0).hex().upper() if exact_floats
                         else str(math.floor(stored * 1000 + 0.5)))
        else:
            parts.append(str(int(value)))
    return ','.join(parts)


def _in_scope(row, where):
    for column, want in where.items():
        wanted = want if isinstance(want, (list, tuple, set)) else [want]
        if str(row[column]).lower() not in {str(w).lower() for w in wanted}:   # the text columns collate without case
            return False
    return True


def checksum(table, where, rows, count=None, *, exact_floats=False, omit_floats=False):
    """'<rows>:<sum>' of the rows in scope, as the database computes it."""
    crcs = []
    for row in rows:
        if _in_scope(row, where):
            data = row_text(table, row, count, exact_floats=exact_floats, omit_floats=omit_floats).encode('utf-8')
            crcs.append(zlib.crc32(hashlib.sha256(data).hexdigest().encode('ascii')))
    return f'{len(crcs)}:{sum(crcs)}'


def _literal(value):
    if isinstance(value, str):
        if '\\' in value:
            raise ValueError(f'no backslash in a scope value: {value!r}')
        return "'" + value.replace("'", "''") + "'"
    return str(int(value))


def _where_sql(where):
    terms = []
    for column, value in where.items():
        if isinstance(value, (list, tuple, set)):
            terms.append(f'`{column}` IN ({",".join(str(int(v)) for v in sorted(value))})')   # numbers only
        else:
            terms.append(f'`{column}` = {_literal(value)}')
    return ' AND '.join(terms)


def _select(table, where, count=None, *, exact_floats=False, omit_floats=False):
    expr = row_expr(table, count, exact_floats=exact_floats, omit_floats=omit_floats)
    return (f"SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2({expr}, 256))), 0)) "
            f'FROM `{table}` WHERE {_where_sql(where)}')


def value_sql(table, where):
    """The query for the historical thousandths checksum."""
    return _select(table, where) + ';'


def _float_columns(table, count):
    return [name for name, kind, _ in COLUMNS[table][:count] if kind == 'f']


def _float_rows(table, count, rows):
    keys, floats = FLOAT_KEYS[table], _float_columns(table, count)
    return {tuple(row[key] for key in keys):
            tuple(None if row.get(c) is None else _stored_float(row[c]) for c in floats) for row in rows}


def _float_sql(table, count, rows, *, exact_or_restored=False, alternates=None):
    keys, floats = FLOAT_KEYS[table], _float_columns(table, count)
    alternates = alternates or {}
    if alternates and (not exact_or_restored or not alternates.keys() <= rows.keys()):
        raise ValueError('alternate FLOAT rows must replace known keys in an exact-or-restored guard')
    for key, coords in alternates.items():
        # A join may count each key only once, even when either state was restored from a dump.
        if all({a, _restored_float(a)} & {b, _restored_float(b)} for a, b in zip(rows[key], coords)):
            raise ValueError(f'overlapping FLOAT states at {key}')

    def number(value):
        if value is None:
            return 'NULL'
        text = str(int(value)) if value.is_integer() else repr(value)
        return text if 'e' in text else text + 'e0'

    def select(prefix, parts):
        line = '  ' + prefix
        for i, part in enumerate(parts):
            if i:
                line += ',\n    ' if len(line.rsplit('\n', 1)[-1]) + len(part) >= 118 else ', '
            line += part
        return line

    restored = {col: i for i, col in enumerate(floats)
                if exact_or_restored and any(row[i] != _restored_float(row[i])
                                             for state in (rows, alternates) for row in state.values())}
    columns = (*keys, *floats, *(f'r_{col}' for col in restored))

    def literals(key, coords):
        rounded = [_restored_float(coords[i]) for i in restored.values()]
        return [*map(_literal, key), *map(number, (*coords, *rounded))]

    values = [literals(key, coords) for key, coords in sorted(rows.items())]
    first = values[0] if values else ['NULL'] * len(columns)
    selects = [select('SELECT ', [f'{value} AS `{col}`' for col, value in zip(columns, first)])]
    selects.extend(select('UNION ALL SELECT ', row) for row in values[1:])
    if not values:
        selects[0] += ' WHERE 1 = 0'
    count_sql, from_indent = 'COUNT(*)', ' '
    if alternates:
        selects = ['  SELECT shipped.*, 0 AS `alternate` FROM (', *selects, '  ) AS shipped']
        selects.extend(select('UNION ALL SELECT ', [*literals(key, coords), '1'])
                       for key, coords in sorted(alternates.items()))
        count_sql += f' * COALESCE(SUM(e.`alternate`) IN (0, {len(alternates)}), 0)'
        from_indent = '\n    '
    terms = [f'a.`{col}` = e.`{col}`' for col in keys]
    for col, kind, nullable in COLUMNS[table][:count]:
        if kind == 'f':
            a, e = f'a.`{col}`', f'e.`{col}`'
            if exact_or_restored:
                match = f'{a} IN ({e}, e.`r_{col}`)' if col in restored else f'{a} = {e}'
            else:
                match = f'ABS({a} - {e}) <= {FLOAT_TOLERANCE}'
            terms.append(f'({match}\n    OR ({a} IS NULL AND {e} IS NULL))' if nullable else match)
    return (f'\n  AND (SELECT {count_sql}{from_indent}FROM `{table}` AS a JOIN (\n'
            + '\n'.join(selects) + '\n) AS e ON ' + '\n  AND '.join(terms) + f') = {len(values)}')


@dataclass
class FloatGuard:
    digest: str
    values: dict
    exact_or_restored: bool = False
    alternates: dict | None = None


@dataclass(frozen=True)
class ExactGuard:
    digests: tuple[str, ...]


def compare(table, where, rows, count, expected, *, exact_floats=False):
    """Whether a parsed guard holds, and the actual checksum for replay diagnostics."""
    rows = [row for row in rows if _in_scope(row, where)]
    if isinstance(expected, ExactGuard):
        got = checksum(table, {}, rows, count, exact_floats=True)
        return got in expected.digests, got
    if not isinstance(expected, FloatGuard):
        got = checksum(table, {}, rows, count, exact_floats=exact_floats)
        return got == expected, got
    got = checksum(table, {}, rows, count, omit_floats=True)
    actual = _float_rows(table, count, rows)

    def matches(a, e):
        if expected.exact_or_restored:
            return a == e or a == _restored_float(e)
        return a == e or a is not None and e is not None and abs(a - e) <= FLOAT_TOLERANCE

    def matches_rows(values):
        return all(matches(a, e) for key, coords in values.items() for a, e in zip(actual[key], coords))

    close = actual.keys() == expected.values.keys() and (
        matches_rows(expected.values) or (expected.alternates is not None
                                         and matches_rows(expected.values | expected.alternates)))
    return got == expected.digest and close, got if close else f'{got} (FLOAT values differ)'


def record_sql(var, file, map_id):
    """The row that keeps a skip visible: the server names it when it loads the plans. A file that was applied once
    never turns into a skipped one by a second run."""
    return (f'INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT {_literal(file)}, {int(map_id)}, '
            f'@{var} = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @{var} = 0);')


def scope_sql(var, table, where, rows, count=None, narrows=False, *, exact_or_restored=False):
    keep = f'@{var} = 1 AND ' if narrows else ''
    floats = bool(_float_columns(table, count))
    if isinstance(rows, str):
        if floats:
            raise ValueError(f'{table} needs expected rows to compare FLOAT values')
        want = rows
    else:
        rows = [row for row in rows if _in_scope(row, where)]
        want = checksum(table, {}, rows, count, omit_floats=floats)
    query, scope = _select(table, where, count, omit_floats=floats).split(' WHERE ', 1)
    line = textwrap.fill(f'SET @{var} := {keep}({query}', width=120, subsequent_indent='  ',
                         break_long_words=False, break_on_hyphens=False)
    line += f"\n  WHERE {scope}) = '{want}'"
    if floats:
        line += _float_sql(table, count, _float_rows(table, count, rows), exact_or_restored=exact_or_restored)
    return line + ';'


def exact_scope_sql(var, table, where, *states, narrows=False):
    """Compare known row states using stored FLOAT values, including edits smaller than the usual tolerance."""
    if not states:
        raise ValueError('an exact guard needs at least one row state')
    keep = f'@{var} = 1 AND ' if narrows else ''
    query, scope = _select(table, where, exact_floats=True).split(' WHERE ', 1)
    line = textwrap.fill(f'SET @{var} := {keep}({query}', width=120, subsequent_indent='  ',
                         break_long_words=False, break_on_hyphens=False)
    digests = ', '.join(_literal(checksum(table, where, rows, exact_floats=True)) for rows in states)
    return f"{line}\n  WHERE {scope}) IN ({digests});"


def guard_sql(var, scopes, file, map_id):
    """Set `@var` when all (table, scope, expected rows) checks pass and record the migration result."""
    lines = []
    for table, where, expected in scopes:
        lines.append(scope_sql(var, table, where, expected, narrows=bool(lines)))
    if not lines:
        raise ValueError('a guard needs at least one scope')
    return '\n'.join(lines + [record_sql(var, file, map_id), f'SELECT @{var} AS guard_expect_1;']) + '\n'


_STATEMENT = re.compile(
    r"SET @(\w+) := (@\1 = 1 AND )?\(SELECT CONCAT\(COUNT\(\*\), ':', COALESCE\(SUM\(CRC32\(SHA2\((CONCAT_WS\(.*\)), "
    r"256\)\)\), 0\)\) FROM `(\w+)` WHERE (.*)\) (?:= '(\d+:\d+)'|IN \(('\d+:\d+'(?:, '\d+:\d+')*)\));?", re.S)
_TERM = re.compile(r"`(\w+)` (?:= ('(?:[^']|'')*'|-?\d+)|IN \((-?\d+(?:,-?\d+)*)\))")
_FLOAT_JOIN = re.compile(r' AND \(SELECT COUNT\(\*\)(?: \* COALESCE\(SUM\(e.`alternate`\) IN \(0, \d+\), 0\))?'
                         r' FROM `\w+` AS a JOIN \(')
_VALUE = re.compile(r"'(?:[^']|'')*'|NULL|-?\d+(?:\.\d+)?(?:e[+-]?\d+)?")


def _parse_floats(table, count, clause):
    data, sep, terms = clause[_FLOAT_JOIN.match(clause).end():].partition(') AS e ON ')
    if not sep:
        return None
    keys, floats = FLOAT_KEYS[table], _float_columns(table, count)
    exact_or_restored = 'ABS(a.`' not in terms
    base = len(keys) + len(floats)

    def parse_rows(data):
        rows = {}
        for row in data.split(' UNION ALL SELECT '):
            row = row.strip().removeprefix('SELECT ')
            if row.endswith(' WHERE 1 = 0'):
                break
            values = _VALUE.findall(re.sub(r' AS `\w+`', '', row))
            if len(values) < base:
                raise ValueError('missing FLOAT values')
            key = tuple(v[1:-1].replace("''", "'") if v.startswith("'") else int(v) for v in values[:len(keys)])
            rows[key] = tuple(None if v == 'NULL' else float(v) for v in values[len(keys):base])
        return rows

    prefix = 'SELECT shipped.*, 0 AS `alternate` FROM ('
    data = data.strip()
    alternate = ''
    if data.startswith(prefix):
        data, _, alternate = data[len(prefix):].partition(') AS shipped UNION ALL SELECT ')
    try:
        rows = parse_rows(data)
        alternates = parse_rows(alternate) if alternate else None
        canonical = _flat_sql(_float_sql(table, count, rows, exact_or_restored=exact_or_restored, alternates=alternates))
    except ValueError:
        return None
    return (rows, exact_or_restored, alternates) if canonical.strip() == clause.strip() else None


def _flat_sql(statement):
    return re.sub(r"'(?:[^']|'')*'|\s+", lambda m: ' ' if m[0].isspace() else m[0], statement)


def parse(statement, *, exact_floats=False):
    """(var, narrows, table, column count, where, expected) of one statement of guard_sql, else None. A statement
    whose row expression is not the full one of its table, in order, is not a content guard."""
    statement = statement.strip()
    if not statement.startswith('SET @'):
        return None
    flat = _flat_sql(statement).removesuffix(';')
    join = _FLOAT_JOIN.search(flat)
    m = _STATEMENT.fullmatch(flat[:join.start()] if join else flat)
    if not m or m.group(4) not in COLUMNS:
        return None
    table = m.group(4)
    exact_states = m.group(7)
    if exact_states and join:
        return None
    counts = [n for n in range(FIRST_COUNT[table], len(COLUMNS[table]) + 1)
              if row_expr(table, n, exact_floats=exact_floats or bool(exact_states), omit_floats=bool(join)) == m.group(3)]
    if not counts:
        return None
    where = {}
    terms = list(_TERM.finditer(m.group(5)))
    if ' AND '.join(t.group(0) for t in terms) != m.group(5):
        return None
    for term in terms:
        column, value, values = term.groups()
        if values is not None:
            where[column] = [int(v) for v in values.split(',')]
        else:
            where[column] = value[1:-1].replace("''", "'") if value.startswith("'") else int(value)
    expected = m.group(6)
    if exact_states:
        expected = ExactGuard(tuple(re.findall(r'\d+:\d+', exact_states)))
    elif join:
        if table not in FLOAT_KEYS:
            return None
        parsed = _parse_floats(table, counts[0], flat[join.start():])
        if parsed is None or len(parsed[0]) != int(expected.split(':', 1)[0]):
            return None
        expected = FloatGuard(expected, *parsed)
    return m.group(1), bool(m.group(2)), table, counts[0], where, expected
