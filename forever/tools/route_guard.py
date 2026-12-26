#!/usr/bin/env python3
"""The content guard of a migration that replaces dungeon plan rows.

A guard that counts rows lets the file delete rows the server owner changed himself. This one compares what
is in the rows: for each table and scope, the row count and the sum of a CRC32 of the SHA-256 of every row's
columns, computed by the database. The result is the same on MySQL 8 and MariaDB:

* strings go through QUOTE(), so NULL, '' and a comma inside a text cannot be taken for one another;
* a float is compared in thousandths, as FLOOR(value * 1000 + 0.5), never as the text a client prints.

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
take them from those files, or from a scratch database with all of them applied: value_sql() prints the query, and
its result can be passed in place of the rows. Never take them from floats a client printed (`SELECT x` rounds them,
and the guard then never holds).

forever/tools/test_route_guard.py fails a new migration that replaces plan rows without this.
"""
import hashlib
import math
import re
import struct
import zlib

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


def row_expr(table, count=None, *, exact_floats=False):
    """The SQL text of one row of `table`, from its first `count` columns (all of them by default)."""
    parts = []
    for name, kind, nullable in COLUMNS[table][:count]:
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


def row_text(table, row, count=None, *, exact_floats=False):
    """What `row_expr` gives in the database for this row (a dict; a column that may be NULL may be left out)."""
    parts = []
    for name, kind, nullable in COLUMNS[table][:count]:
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
            stored = struct.unpack('<f', struct.pack('<f', float(value)))[0]   # the columns are 4-byte floats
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


def checksum(table, where, rows, count=None, *, exact_floats=False):
    """'<rows>:<sum>' of the rows in scope, as the database computes it."""
    crcs = []
    for row in rows:
        if _in_scope(row, where):
            data = row_text(table, row, count, exact_floats=exact_floats).encode('utf-8')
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


def _select(table, where, count=None):
    return (f"SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2({row_expr(table, count)}, 256))), 0)) "
            f'FROM `{table}` WHERE {_where_sql(where)}')


def value_sql(table, where):
    """The query that gives the value of a scope on a scratch database."""
    return _select(table, where) + ';'


def record_sql(var, file, map_id):
    """The row that keeps a skip visible: the server names it when it loads the plans. A file that was applied once
    never turns into a skipped one by a second run."""
    return (f'INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT {_literal(file)}, {int(map_id)}, '
            f'@{var} = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @{var} = 0);')


def guard_sql(var, scopes, file, map_id):
    """The guard statements: `@var` is 1 only when every scope holds exactly the expected rows. `scopes` is a list
    of (table, {column: value or list}, expected rows or the string value_sql() gave). `file` is the name of the
    migration itself and `map_id` its dungeon, for the record of a skip."""
    lines = []
    for table, where, expected in scopes:
        want = expected if isinstance(expected, str) else checksum(table, where, expected)
        keep = f'@{var} = 1 AND ' if lines else ''
        lines.append(f"SET @{var} := {keep}({_select(table, where)}) = '{want}';")
    if not lines:
        raise ValueError('a guard needs at least one scope')
    return '\n'.join(lines + [record_sql(var, file, map_id), f'SELECT @{var} AS guard_expect_1;']) + '\n'


_STATEMENT = re.compile(
    r"SET @(\w+) := (@\1 = 1 AND )?\(SELECT CONCAT\(COUNT\(\*\), ':', COALESCE\(SUM\(CRC32\(SHA2\((CONCAT_WS\(.*\)), "
    r"256\)\)\), 0\)\) FROM `(\w+)` WHERE (.*)\) = '(\d+:\d+)';?", re.S)
_TERM = re.compile(r"`(\w+)` (?:= ('(?:[^']|'')*'|-?\d+)|IN \((-?\d+(?:,-?\d+)*)\))")


def parse(statement, *, exact_floats=False):
    """(var, narrows, table, column count, where, expected) of one statement of guard_sql, else None. A statement
    whose row expression is not the full one of its table, in order, is not a content guard."""
    statement = statement.strip()
    if not statement.startswith('SET @'):
        return None
    flat = re.sub(r"'(?:[^']|'')*'|\s+", lambda m: ' ' if m[0].isspace() else m[0], statement)
    m = _STATEMENT.fullmatch(flat)
    if not m or m.group(4) not in COLUMNS:
        return None
    table = m.group(4)
    counts = [n for n in range(FIRST_COUNT[table], len(COLUMNS[table]) + 1)
              if row_expr(table, n, exact_floats=exact_floats) == m.group(3)]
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
    return m.group(1), bool(m.group(2)), table, counts[0], where, m.group(6)
