#!/usr/bin/env python3
"""Every query of the module gives its columns different names.

The core builds an index of the column names of each result and stops the server when two are the same
(ResultSet::ResultSet, QueryResult.cpp). A literal without a name counts too: two empty strings are one name.
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCES = ("ai", "forever/src", "runtime")
LITERAL = r'"(?:[^"\\\n]|\\.)*"'
QUERY = re.compile(r'(?:' + LITERAL + r'\s*)+')


def queries(text):
    text = re.sub(r"//[^\n]*", "", text)
    for match in QUERY.finditer(text):
        sql = "".join(part[1:-1] for part in re.findall(LITERAL, match.group()))
        if re.match(r"\s*SELECT\s", sql, re.I):
            yield text.count("\n", 0, match.start()) + 1, sql


def column_names(sql):
    """The names of the outer SELECT's columns. When the query goes on in code, its last column may be cut off: a cut
    column counts only when it ends like a finished one."""
    body = re.sub(r"^\s*SELECT\s+(?:DISTINCT\s+)?", "", sql, flags=re.I)
    columns, depth, quote, start, i = [], 0, None, 0, 0
    while i < len(body):
        c = body[i]
        if quote:
            quote = None if c == quote else quote
        elif c in "'`":
            quote = c
        elif c in "()":
            depth += 1 if c == "(" else -1
        elif depth == 0 and c == ",":
            columns.append(body[start:i])
            start = i + 1
        elif depth == 0 and re.match(r"\s(?:FROM|UNION)\s", body[i:i + 8], re.I):
            break
        i += 1
    else:
        if quote or depth or not re.search(r"[\w`)]\s+$", body[start:]):
            i = start
    if i > start:
        columns.append(body[start:i])
    names = []
    for column in (c.strip() for c in columns):
        named = re.search(r"\sAS\s+`?(\w+)`?$", column, re.I)
        plain = re.fullmatch(r"(?:`?\w+`?\.)?`?(\w+)`?", column)
        names.append((named or plain).group(1).lower() if named or plain else column.strip("'").lower())
    return names


class QueryColumnNames(unittest.TestCase):
    def test_the_check_sees_the_fault(self):
        for sql in ("SELECT '', '' UNION ALL SELECT `a`,`b` FROM t", "SELECT a.guid, b.guid FROM a JOIN b",
                    "SELECT 1, 1 FROM t", "SELECT mi.`receiver`, m.`receiver` "):
            names = column_names(sql)
            self.assertNotEqual(len(names), len(set(names)), sql)
        for sql in ("SELECT '' AS `key`, '' AS `value` UNION ALL SELECT `a`,`b` FROM t",
                    "SELECT a.guid, b.guid AS other FROM a JOIN b", "SELECT COUNT(*), MAX(`a`, 1) FROM t",
                    "SELECT `a`, `b`, `a"):
            names = column_names(sql)
            self.assertEqual(len(names), len(set(names)), sql)

    def test_no_query_repeats_a_column_name(self):
        seen, bad = 0, []
        for folder in SOURCES:
            for path in sorted((ROOT / folder).rglob("*")):
                if path.suffix not in (".cpp", ".h"):
                    continue
                for line, sql in queries(path.read_text(encoding="utf-8", errors="replace")):
                    names = column_names(sql)
                    if not names or names == ["*"]:
                        continue
                    seen += 1
                    if len(names) != len(set(names)):
                        bad.append(f"{path.relative_to(ROOT)}:{line}: {names}")
        self.assertGreater(seen, 100)
        self.assertEqual(bad, [])


if __name__ == "__main__":
    unittest.main()
