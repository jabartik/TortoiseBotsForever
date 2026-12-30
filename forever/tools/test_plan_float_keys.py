"""Guard: no plan migration finds its rows by an exact FLOAT value the server cannot match.

`ai_dungeon_step` and `ai_dungeon_step_unit` hold x, y, z and radius as FLOAT. MySQL compares such a column with a decimal
literal as doubles, so `x = 105.905` matches no row, while the Python plan overlay matches it: the tests pass on rows the
server never got (two Dire Maul West migrations were never applied that way). Name a row by plan, leg, seq and kind, or
compare with a tolerance (`ABS(x - 105.905) < 0.01`). A literal a FLOAT holds exactly (105.5) is allowed.

Run: python3 -m unittest forever/tools/test_plan_float_keys.py
"""
import re
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_plan_rows_forever as plans  # noqa: E402  (the statement splitter)

SQL = Path(__file__).resolve().parent.parent / "sql" / "world"
# Shipped before the guard and never matched on a server; migration 2026_12_11_85 sets the same rows by key.
KNOWN = {
    "2026_12_11_75_tortoisebots_plan_dire_maul_west_group29_rest_stand.sql",
    "2026_12_11_81_tortoisebots_plan_dire_maul_west_spectre_lane_points.sql",
}
_EQUALS = re.compile(r"\b(?:x|y|z|radius)\b`?\s*(?:=\s*(-?\d+\.\d+)|IN\s*\(([^()]*)\))", re.I)


def held_exactly(value):
    return struct.unpack("f", struct.pack("f", value))[0] == value


def bare_float_keys(sql):
    """The literals of `column = value` / `column IN (...)` row filters on a plan FLOAT column that cannot match."""
    found = []
    for statement in plans._split_sql_statements(sql):
        statement = re.sub(r"(?m)^\s*--.*$", "", statement)
        if not re.search(r"\bai_dungeon_step(_unit)?\b", statement) or not re.match(r"\s*(UPDATE|DELETE|INSERT)\b", statement, re.I):
            continue
        parts = re.split(r"\b(?:WHERE|WHEN)\b", statement, maxsplit=1, flags=re.I)
        if len(parts) < 2:
            continue
        for one, several in _EQUALS.findall(parts[1]):
            for text in ([one] if one else re.findall(r"-?\d+\.\d+", several)):
                if not held_exactly(float(text)):
                    found.append(text)
    return found


class PlanFloatKeys(unittest.TestCase):
    def test_the_guard_sees_an_exact_float_key(self):
        where = "UPDATE `ai_dungeon_step` SET `z` = 1.1 WHERE `plan` = 'p' AND "
        self.assertEqual(bare_float_keys(where + "`x` = 105.905;"), ["105.905"])
        self.assertEqual(bare_float_keys(where + "s.y IN (1.5, -79.628);"), ["-79.628"])
        self.assertEqual(bare_float_keys(where + "x = 105.5 AND ABS(y - 79.628) < 0.01 AND z <= 4.2;"), [])

    def test_no_plan_migration_has_one(self):
        bad = {}
        for path in sorted(SQL.glob("*.sql")):
            text = path.read_text(encoding="utf-8", errors="replace")
            if path.name not in KNOWN and "ai_dungeon_step" in text:
                found = bare_float_keys(text)
                if found:
                    bad[path.name] = found[:3]
        self.assertEqual(bad, {})

    def test_the_known_two_still_have_theirs(self):
        for name in KNOWN:
            self.assertTrue(bare_float_keys((SQL / name).read_text(encoding="utf-8")), name)


if __name__ == "__main__":
    unittest.main()
