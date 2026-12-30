#!/usr/bin/env python3
"""The player-name token in module texts: the 1.60 client shows `$N` as the name in CAPITALS, `$n` as typed.

Two published files write `$N` (never edited); a later migration in the same folder turns it into `$n`. No other module SQL
writes `$N`.

Run:
  python3 forever/tools/test_name_token_sql.py
"""
import glob
import os
import unittest

SQL_ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sql")
# published file -> (the migration that repairs its texts, the columns it repairs)
FIXED = {
    "world/2026_11_25_02_tortoisebots_hire_contracts.sql":
        ("world/2026_12_23_51_tortoisebots_quest_name_case.sql", ("quest_request_items", ("CompletionText",))),
    "hotfixes/2026_11_25_02_tortoisebots_hire_recruiter_text.sql":
        ("hotfixes/2026_12_23_52_tortoisebots_recruiter_name_case.sql", ("broadcast_text", ("Text", "Text1"))),
}


def statements(path):
    with open(path, "r", encoding="utf-8") as f:
        return "".join(line for line in f if not line.startswith("--"))


class TestNameToken(unittest.TestCase):
    def test_only_the_repaired_files_write_the_capital_token(self):
        repairs = {fix for fix, _ in FIXED.values()}
        for path in glob.glob(os.path.join(SQL_ROOT, "*", "*.sql")):
            rel = os.path.relpath(path, SQL_ROOT).replace("\\", "/")
            if rel not in FIXED and rel not in repairs:
                self.assertNotIn("$N", statements(path), f"`{rel}` writes $N (name in capitals); write $n")

    def test_each_repair_lowers_the_token_and_runs_twice_without_change(self):
        for published, (fix, (table, columns)) in FIXED.items():
            self.assertLess(os.path.basename(published), os.path.basename(fix))
            sql = statements(os.path.join(SQL_ROOT, fix))
            self.assertIn(f"UPDATE `{table}` SET", sql)
            for column in columns:
                self.assertIn(f"`{column}` = REPLACE(`{column}`, '$N', '$n')", sql)
                # the guard: only rows still holding the capital token, so a second run matches nothing
                self.assertIn(f"`{column}` LIKE BINARY '%$N%'", sql)


if __name__ == "__main__":
    unittest.main()
