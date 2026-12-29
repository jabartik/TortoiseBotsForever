#!/usr/bin/env python3
"""Compare the cached replay helpers with the original splitters and spawn parsing."""
import glob
import os
import re
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_plan_rows_forever import ROOT, _creature_state_for, _split_outside, _split_sql_statements, _sql_file_statements


def _reference_split_sql_statements(text, with_lines=False):
    """Split SQL outside quotes and comments, optionally returning (line, statement) pairs."""
    out, buf = [], []
    i, n = 0, len(text)
    quote = None
    start = None
    line, previous = 1, 0

    def finish():
        nonlocal line, previous
        if start is not None:
            stmt = ''.join(buf).strip()
            if with_lines:
                line += text.count('\n', previous, start)
                previous = start
                out.append((line, stmt))
            else:
                out.append(stmt)

    while i < n:
        ch = text[i]
        if quote:
            buf.append(ch)
            if ch == quote and i + 1 < n and text[i + 1] == quote:
                buf.append(text[i + 1])
                i += 2
                continue
            if ch == '\\' and quote != '`' and i + 1 < n:
                buf.append(text[i + 1])
                i += 2
                continue
            if ch == quote:
                quote = None
        elif ch == '#' or (text.startswith('--', i) and (i + 2 == n or text[i + 2].isspace())):
            end = text.find('\n', i)
            i = n if end == -1 else end
            continue
        elif ch == '/' and text.startswith('/*', i) and not text.startswith(('/*!', '/*M!'), i):
            end = text.find('*/', i + 2)
            buf.append(' ')
            i = n if end == -1 else end + 2
            continue
        elif ch == ';':
            finish()
            buf = []
            start = None
        else:
            if start is None and not ch.isspace():
                start = i
            if ch in "'\"`":
                quote = ch
            buf.append(ch)
        i += 1
    finish()
    return out


def _reference_split_outside(text, sep_pattern):
    """Split `text` on `sep_pattern` only at parenthesis depth 0 outside quotes."""
    rx = re.compile(sep_pattern, re.I)
    out, start = [], 0
    i, n = 0, len(text)
    in_sq = in_bt = False
    depth = 0
    while i < n:
        ch = text[i]
        if in_sq:
            if ch == "'" and i + 1 < n and text[i + 1] == "'":
                i += 2
                continue
            if ch == '\\' and i + 1 < n:
                i += 2
                continue
            if ch == "'":
                in_sq = False
        elif in_bt:
            if ch == '`':
                in_bt = False
        elif ch == "'":
            in_sq = True
        elif ch == '`':
            in_bt = True
        elif ch == '(':
            depth += 1
        elif ch == ')':
            depth = max(0, depth - 1)
        elif depth == 0:
            m = rx.match(text, i)
            if m:
                out.append(text[start:i].strip())
                i = m.end()
                start = i
                continue
        i += 1
    out.append(text[start:].strip())
    return out


class ReplayHelpers(unittest.TestCase):
    def test_all_world_files(self):
        separators = (',', r"\s*,\s*", r",\s*", r"\s+WHERE\s+", r"\s+AND\s+", r"\s+OR\s+",
                      r"\s+ON\s+DUPLICATE\s+KEY\s+UPDATE\b")
        paths = sorted(glob.glob(os.path.join(ROOT, 'sql', 'world', '*.sql')))
        self.assertTrue(paths)
        count = 0
        for path in paths:
            with self.subTest(file=os.path.basename(path)), open(path, encoding='utf-8') as handle:
                text = handle.read()
                expected = _reference_split_sql_statements(text, with_lines=True)
                self.assertEqual(_split_sql_statements(text, with_lines=True), expected)
                self.assertEqual(_split_sql_statements(text), [stmt for _, stmt in expected])
                for _, stmt in expected:
                    count += 1
                    for separator in separators:
                        self.assertEqual(_split_outside(stmt, separator), _reference_split_outside(stmt, separator))
        print(f'Splitter comparison covered {len(paths)} files and {count} statements')

    def test_spawn_tables(self):
        paths = sorted(glob.glob(os.path.join(ROOT, 'data', 'plans', 'spawns-map*.tsv')))
        self.assertTrue(paths)
        for path in paths:
            map_id = int(os.path.basename(path).removeprefix('spawns-map').removesuffix('.tsv'))
            with self.subTest(map_id=map_id), open(path, encoding='utf-8') as handle:
                expected = {}
                for line in handle:
                    if line.startswith('#') or not line.strip():
                        continue
                    cols = line.rstrip('\n').split('\t')
                    if len(cols) >= 8 and cols[6] == 'creature':
                        expected[int(cols[0])] = dict(id=int(cols[1]), x=float(cols[2]),
                                                      y=float(cols[3]), z=float(cols[4]))
                self.assertEqual(_creature_state_for(map_id), expected)

    def test_changed_sql_is_read_again(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'file.sql')
            with open(path, 'w', encoding='utf-8') as handle:
                handle.write('SELECT 1;')
            _, original = _sql_file_statements(path, with_lines=True)
            self.assertIs(_sql_file_statements(path, with_lines=True)[1], original)
            with open(path, 'w', encoding='utf-8') as handle:
                handle.write('\nSELECT 22;')
            self.assertEqual(_sql_file_statements(path, with_lines=True)[1], ((2, 'SELECT 22'),))


if __name__ == '__main__':
    unittest.main()
