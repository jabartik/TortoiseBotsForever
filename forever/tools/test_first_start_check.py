#!/usr/bin/env python3
"""Tests of forever/tools/first_start_check.py with example logs and a fake database."""

import io
import os
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path

HERE = Path(__file__).resolve().parent
SCRIPT = HERE / "first_start_check.py"
sys.path.insert(0, str(HERE))


def log_text(head, ready, tail, extra=None):
    lines = [
        "2026-12-28 10:00:00 Starting up",
        "2026-12-28 10:00:01 Updating World database...",
        head,
        ready,
        *(() if extra is None else (extra,)),
        tail,
    ]
    return "\n".join(line for line in lines if line) + "\n"


HEAD = "2026-12-28 10:01:00 World initialized in 4 minutes 59 seconds"
READY = "2026-12-28 10:05:00 (worldserver-daemon) ready..."
TAIL = "2026-12-28 10:16:00 World heartbeat"
GOOD_LOG = log_text(HEAD, READY, TAIL)
BAD_LOGS = {
    "assert": log_text(HEAD, READY, TAIL, "2026-12-28 10:06:00 ASSERTION FAILED private-marker"),
    "crash": log_text(HEAD, READY, TAIL, "2026-12-28 10:06:00 Segmentation fault private-marker"),
    "could_not_prepare": log_text(
        HEAD, READY, TAIL, "2026-12-28 10:06:00 Could not prepare statements of the World database private-marker"),
    "unknown_column": log_text(
        HEAD, READY, TAIL, "2026-12-28 10:06:00 Unknown column 'door' in 'field list' private-marker"),
}


class FakeCursor:
    def __init__(self, connection):
        self.connection = connection
        self.rows = []

    def execute(self, sql):
        self.connection.statements.append(sql)
        upper = sql.upper()
        if "TRANSACTION READ ONLY" in upper:
            self.rows = []
        elif "FROM `UPDATES`" in upper or "FROM UPDATES" in upper:
            self.rows = list(self.connection.updates)
        elif "AI_ROUTE_SKIP" in upper:
            self.rows = list(self.connection.skips)
        elif "INFORMATION_SCHEMA" in upper:
            self.rows = list(self.connection.columns)
        else:
            self.rows = []

    def fetchall(self):
        return list(self.rows)


class FakeConnection:
    def __init__(self, updates, skips, columns, statements):
        self.updates = updates
        self.skips = skips
        self.columns = columns
        self.statements = statements
        self.closed = False

    def cursor(self):
        return FakeCursor(self)

    def close(self):
        self.closed = True


class Fixture:
    """A temp log and settings folder plus a fake database built from the shipped SQL."""

    def __init__(self, check, directory, log=GOOD_LOG):
        self.check = check
        self.root = Path(directory)
        self.log_path = self.root / "Server.log"
        self.log_path.write_text(log, encoding="utf-8")
        self.conf = self.root / "etc"
        (self.conf / "worldserver.conf.d").mkdir(parents=True)
        (self.conf / "aiplayerbot.conf").write_text("AiPlayerbot.Enabled = 1\n", encoding="utf-8")
        (self.conf / "worldserver.conf.d" / "tortoisebots.conf").write_text(
            "TortoiseBots.Enable = 1\n", encoding="utf-8")
        self.files = check.expected_sql_files(check.SQL_DIR)
        self.schema = check.load_expected_schema(check.SQL_DIR)
        self.removed_update = None
        self.duplicate_update = None
        self.skips = []
        self.removed_column = None
        self.statements = []

    def connect(self, args, database):
        updates = [(name,) for name in self.files[database]]
        if database == "world":
            updates.append(("core_base.sql",))
        if self.removed_update and self.removed_update[0] == database:
            updates = [row for row in updates if row[0] != self.removed_update[1]]
        if self.duplicate_update and self.duplicate_update[0] == database:
            updates.append((self.duplicate_update[1],))
        columns = [(table, column) for table, cols in self.schema[database].items() for column in cols]
        if self.removed_column and self.removed_column[0] == database:
            columns = [row for row in columns if row != self.removed_column[1:]]
        skips = self.skips if database == "world" else []
        return FakeConnection(updates, skips, columns, self.statements)

    def run(self, check):
        args = ["--log", str(self.log_path), "--conf-dir", str(self.conf)]
        with redirect_stdout(io.StringIO()) as out:
            code = check.main(args, connect=self.connect)
        return code, out.getvalue()


def rule(output, name):
    for line in output.splitlines():
        if line.split(" ", 2)[1:2] == [name] or line.startswith(("PASS " + name, "FAIL " + name, "NOT SEEN " + name)):
            return line
    raise AssertionError(f"no rule {name} in:\n{output}")


class FirstStartLogTest(unittest.TestCase):
    def test_example_logs_one_good_and_four_bad(self):
        import first_start_check as check
        self.assertIn("FIRST-START-CHECK", check.__doc__ if hasattr(check, "__doc__") else "FIRST-START-CHECK")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            good = root / "good.log"
            good.write_text(GOOD_LOG, encoding="utf-8")
            result = check.check_log([good])
            self.assertEqual(result["Log"][0], "PASS")
            self.assertEqual(result["Restart"][0], "PASS")
            self.assertEqual(result["Uptime"][0], "PASS")
            for name, text in BAD_LOGS.items():
                with self.subTest(name=name):
                    path = root / f"{name}.log"
                    path.write_text(text, encoding="utf-8")
                    result = check.check_log([path])
                    self.assertEqual(result["Log"][0], "FAIL", result)
                    self.assertNotIn("private-marker", result["Log"][1])

    def test_short_uptime_and_restart_fail(self):
        import first_start_check as check
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            short = root / "short.log"
            short.write_text(log_text(HEAD, READY, "2026-12-28 10:14:59 World heartbeat"), encoding="utf-8")
            self.assertEqual(check.check_log([short])["Uptime"][0], "FAIL")
            restarted = root / "restarted.log"
            restarted.write_text(log_text(HEAD, READY, TAIL, "2026-12-28 10:07:00 Updating World database..."),
                                 encoding="utf-8")
            self.assertEqual(check.check_log([restarted])["Restart"][0], "FAIL")
            twice = root / "twice.log"
            twice.write_text(GOOD_LOG + READY + "\n", encoding="utf-8")
            self.assertEqual(check.check_log([twice])["Restart"][0], "FAIL")


class FirstStartFullTest(unittest.TestCase):
    def setUp(self):
        import first_start_check as check
        self.check = check

    def test_good_server_passes_and_only_reads(self):
        with tempfile.TemporaryDirectory() as directory:
            fixture = Fixture(self.check, directory)
            code, output = fixture.run(self.check)
            self.assertEqual(code, 0, output)
            self.assertEqual(output.splitlines()[-1], "FIRST-START-CHECK PASS")
            for name in ("SQL files", "Guard skips", "Tables", "Settings", "Log", "Restart", "Uptime"):
                self.assertTrue(rule(output, name).startswith("PASS "), output)
            self.assertTrue(fixture.statements)
            for sql in fixture.statements:
                normalized = sql.strip().upper()
                self.assertTrue(normalized == "SET SESSION TRANSACTION READ ONLY" or normalized.startswith("SELECT"),
                                sql)

    def test_missing_sql_file_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            fixture = Fixture(self.check, directory)
            fixture.removed_update = ("world", fixture.files["world"][0])
            code, output = fixture.run(self.check)
            self.assertEqual(code, 1, output)
            self.assertTrue(rule(output, "SQL files").startswith("FAIL "), output)
            self.assertIn(fixture.files["world"][0], output)

    def test_repeated_sql_record_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            fixture = Fixture(self.check, directory)
            fixture.duplicate_update = ("characters", fixture.files["characters"][0])
            code, output = fixture.run(self.check)
            self.assertEqual(code, 1, output)
            self.assertTrue(rule(output, "SQL files").startswith("FAIL "), output)

    def test_skipped_guard_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            fixture = Fixture(self.check, directory)
            fixture.skips = [("2026_12_25_10_tortoisebots_plan_lower_blackrock_spire_route_1225.sql", 229, 1)]
            code, output = fixture.run(self.check)
            self.assertEqual(code, 1, output)
            self.assertTrue(rule(output, "Guard skips").startswith("FAIL "), output)
            self.assertIn("lower_blackrock_spire", output)

    def test_missing_table_column_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            fixture = Fixture(self.check, directory)
            fixture.removed_column = ("world", "ai_dungeon_step", "ledge")
            code, output = fixture.run(self.check)
            self.assertEqual(code, 1, output)
            self.assertTrue(rule(output, "Tables").startswith("FAIL "), output)
            self.assertIn("ai_dungeon_step.ledge", output)

    def test_missing_settings_file_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            fixture = Fixture(self.check, directory)
            (fixture.conf / "aiplayerbot.conf").unlink()
            code, output = fixture.run(self.check)
            self.assertEqual(code, 1, output)
            self.assertTrue(rule(output, "Settings").startswith("FAIL "), output)
            self.assertIn("aiplayerbot.conf", output)

    def test_expected_schema_comes_from_shipped_sql(self):
        schema = self.check.load_expected_schema(self.check.SQL_DIR)
        world = {table: set(cols) for table, cols in schema["world"].items()}
        characters = {table: set(cols) for table, cols in schema["characters"].items()}
        self.assertIn("ai_route_skip", world)
        self.assertTrue({"door", "ledge", "stand_leash_yd", "hook", "object_state"} <= world["ai_dungeon_step"])
        self.assertIn("tb_character_row_audit", characters)
        self.assertEqual(characters["tb_pool_character"] & {"name", "state", "lineage_parent", "lineage_founder"},
                         {"name", "state", "lineage_parent", "lineage_founder"})
        self.assertIn("ai_run_given_item_old", characters)
        self.assertNotIn("ai_run_given_item", characters)
        self.assertIn("tortoise_bots_ahbot_buyout_old", characters)
        self.assertEqual(schema["hotfixes"], {})

    def test_help_says_it_never_changes_a_database(self):
        result = subprocess.run([sys.executable, str(SCRIPT), "--help"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        text = result.stdout.lower()
        self.assertIn("only reads", text)
        self.assertIn("never creates, drops or changes a database", text)


if __name__ == "__main__":
    unittest.main()
