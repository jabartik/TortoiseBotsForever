#!/usr/bin/env python3
"""Check a first server start on empty databases; only reads and judges.

Run after worldserver has been up for at least 10 minutes on databases set up
empty through the core updater. The checks are:
  * every module SQL file in the world, characters and hotfixes folders is recorded once in `updates`;
  * no guarded route update recorded a skip in `ai_route_skip`;
  * every module table is present with the columns its SQL files define;
  * aiplayerbot.conf and worldserver.conf.d/tortoisebots.conf are present;
  * the log has no ASSERT, crash, 'Could not prepare' or unknown column;
  * the log has one start and shows 10 minutes after the ready line without a restart.

It only reads: it never creates, drops or changes a database, starts or stops
a server, or writes a file. Every database session is read only and every query
is a SELECT. The expected SQL files and columns come from the module's
forever/sql folders beside this tool.

Usage:
  python3 forever/tools/first_start_check.py --log Server.log --conf-dir /path/to/etc \
      --db-defaults ~/.my.cnf [--db-host H] [--db-port N] [--db-user U]
      [--world-db world] [--characters-db characters] [--hotfixes-db hotfixes]

Exit codes: 0 FIRST-START-CHECK PASS, 1 FAIL, 2 NOT SEEN (evidence missing).
Database settings also come from FIRST_START_DB_PASS; --ask-pass prompts once without echo.
"""
import argparse
from collections import Counter
from datetime import datetime, timedelta
import getpass
import os
from pathlib import Path
import re

DBS = ("world", "characters", "hotfixes")
RULES = ("SQL files", "Guard skips", "Tables", "Settings", "Log", "Restart", "Uptime")
SQL_DIR = Path(__file__).resolve().parents[1] / "sql"
MIN_UPTIME = timedelta(minutes=10)
LOG_STAMP = re.compile(r"^\s*\[?(\d{4})-(\d{2})-(\d{2})[ T_](\d{2}):(\d{2}):(\d{2})(?:[.,]\d+)?")
READY = re.compile(r"\(worldserver-daemon\) ready\.\.\.\s*$")
RESTART_MARKER = re.compile(
    r"\(worldserver-daemon\) ready\.\.\.\s*$|Updating (?:World|Characters|Hotfixes) database\.\.\.\s*$|"
    r"\bTrinityCore rev\.|\bWorld initialized in\b")
ASSERT_PATTERN = re.compile(r"\bASSERT(?:ION)?\b|Assertion [^\n]* failed\.", re.IGNORECASE)
CRASH_PATTERN = re.compile(
    r"Segmentation fault|received signal SIG(?:SEGV|ABRT|BUS|ILL|FPE)|"
    r"\b(?:ABORTED|terminate called|Restarting worldserver)\b|"
    r"(?:Stack trace|Call stack):|#0\s+0x[0-9a-f]+|forcing a crash!", re.IGNORECASE)
PREPARE_PATTERN = re.compile(r"Could not prepare", re.IGNORECASE)
UNKNOWN_COLUMN_PATTERN = re.compile(r"Unknown column", re.IGNORECASE)
UPDATE_FAIL_PATTERN = re.compile(
    r"Applying of file '[^']+' to database '[^']+' failed|Could not update the \w+ database", re.IGNORECASE)
SETTINGS_FILES = (Path("aiplayerbot.conf"), Path("worldserver.conf.d") / "tortoisebots.conf")


class EvidenceError(ValueError):
    pass


def clean_sql(text):
    """(text with comments removed and strings replaced by '', the decoded string literals)."""
    out, literals = [], []
    index, length = 0, len(text)
    while index < length:
        char = text[index]
        if char == "-" and text[index:index + 2] == "--":
            end = text.find("\n", index)
            index = length if end < 0 else end
        elif char == "/" and text[index:index + 2] == "/*":
            end = text.find("*/", index + 2)
            index = length if end < 0 else end + 2
        elif char == "'":
            cursor = index + 1
            chars = []
            while cursor < length:
                char = text[cursor]
                if char == "\\" and cursor + 1 < length:
                    chars.append(text[cursor + 1])
                    cursor += 2
                elif char == "'":
                    if cursor + 1 < length and text[cursor + 1] == "'":
                        chars.append("'")
                        cursor += 2
                    else:
                        cursor += 1
                        break
                else:
                    chars.append(char)
                    cursor += 1
            literals.append("".join(chars))
            out.append("''")
            index = cursor
        else:
            out.append(char)
            index += 1
    return "".join(out), literals


def split_top_level(body):
    parts = []
    depth = start = 0
    quote = False
    index = 0
    while index < len(body):
        char = body[index]
        if char == "'":
            if quote and index + 1 < len(body) and body[index + 1] == "'":
                index += 2
                continue
            quote = not quote
        elif not quote:
            if char == "(":
                depth += 1
            elif char == ")":
                depth -= 1
            elif char == "," and depth == 0:
                parts.append(body[start:index])
                start = index + 1
        index += 1
    parts.append(body[start:])
    return parts


RESERVED = {"PRIMARY", "UNIQUE", "KEY", "INDEX", "CONSTRAINT", "FOREIGN", "FULLTEXT", "SPATIAL", "CHECK"}
CREATE_RE = re.compile(
    r"CREATE\s+TABLE\s+(IF\s+NOT\s+EXISTS\s+)?(?:`[^`]+`\.)?`?(\w+)`?\s*\(", re.IGNORECASE)
ALTER_RE = re.compile(r"ALTER\s+TABLE\s+(?:`[^`]+`\.)?`?(\w+)`?\s+", re.IGNORECASE)
RENAME_RE = re.compile(
    r"RENAME\s+TABLE\s+(?:`[^`]+`\.)?`?(\w+)`?\s+TO\s+(?:`[^`]+`\.)?`?(\w+)`?", re.IGNORECASE)
ADD_COLUMN_RE = re.compile(r"\bADD\s+COLUMN\s+(?:`([^`]+)`|(\w+))", re.IGNORECASE)


def parse_create_body(body):
    columns = []
    for part in split_top_level(body):
        match = re.match(r"\s*(?:`([^`]+)`|(\w+))\s+", part)
        if not match:
            continue
        name = match.group(1) or match.group(2)
        if name.upper() not in RESERVED:
            columns.append(name)
    return columns


def apply_create_and_rename(text, tables):
    position = 0
    while True:
        match = CREATE_RE.search(text, position)
        if not match:
            break
        if_not_exists = bool(match.group(1))
        table = match.group(2)
        start = match.end()
        depth = 1
        index = start
        quote = False
        while index < len(text) and depth:
            char = text[index]
            if char == "'":
                if quote and index + 1 < len(text) and text[index + 1] == "'":
                    index += 2
                    continue
                quote = not quote
            elif not quote:
                if char == "(":
                    depth += 1
                elif char == ")":
                    depth -= 1
            index += 1
        if table not in tables or not if_not_exists:
            tables[table] = parse_create_body(text[start:index - 1])
        position = index
    for match in RENAME_RE.finditer(text):
        old, new = match.group(1), match.group(2)
        if old in tables and new not in tables:
            tables[new] = tables.pop(old)


def apply_alter(text, tables):
    for match in ALTER_RE.finditer(text):
        table = match.group(1)
        if table not in tables:
            continue
        actions = text[match.end():].split(";", 1)[0]
        for column in ADD_COLUMN_RE.finditer(actions):
            name = column.group(1) or column.group(2)
            if name not in tables[table]:
                tables[table].append(name)


_SCHEMA_CACHE = {}


def load_expected_schema(sql_dir):
    """{database: {table: [columns]}} after the shipped SQL files run in file-name order."""
    key = str(Path(sql_dir).resolve())
    if key in _SCHEMA_CACHE:
        return _SCHEMA_CACHE[key]
    schema = {}
    for database in DBS:
        tables = {}
        folder = Path(sql_dir) / database
        paths = sorted(folder.glob("*.sql")) if folder.is_dir() else []
        for path in paths:
            cleaned, literals = clean_sql(path.read_text(encoding="utf-8"))
            apply_create_and_rename(cleaned, tables)
            for literal in literals:
                if re.search(r"\b(?:ALTER|RENAME)\s+TABLE\b", literal, re.IGNORECASE):
                    apply_create_and_rename(literal, tables)
                    apply_alter(literal, tables)
            apply_alter(cleaned, tables)
        schema[database] = {table: sorted(columns) for table, columns in tables.items()}
    _SCHEMA_CACHE[key] = schema
    return schema


def expected_sql_files(sql_dir):
    files = {}
    for database in DBS:
        folder = Path(sql_dir) / database
        files[database] = sorted(path.name for path in folder.glob("*.sql")) if folder.is_dir() else []
    return files


def read_log_lines(paths):
    lines = []
    for index, path in enumerate(paths, 1):
        try:
            content = Path(path).read_text(encoding="utf-8-sig", errors="replace")
        except OSError as error:
            raise EvidenceError(f"log {index} could not be read ({type(error).__name__})") from None
        if not content.strip():
            raise EvidenceError(f"log {index} is empty")
        for number, line in enumerate(content.splitlines(), 1):
            lines.append((f"log {index}:{number}", line))
    return lines


def parse_timestamp(line):
    match = LOG_STAMP.match(line)
    if not match:
        return None
    try:
        return datetime(*map(int, match.groups()))
    except ValueError:
        return None


def format_duration(delta):
    seconds = max(0, int(delta.total_seconds()))
    minutes, seconds = divmod(seconds, 60)
    return f"{minutes} min {seconds} s"


def check_log(paths):
    try:
        lines = read_log_lines(paths)
    except EvidenceError as error:
        result = ("NOT SEEN", str(error))
        return {"Log": result, "Restart": result, "Uptime": result}

    problems = []
    for location, line in lines:
        labels = []
        if ASSERT_PATTERN.search(line):
            labels.append("ASSERT")
        if CRASH_PATTERN.search(line):
            labels.append("crash")
        if PREPARE_PATTERN.search(line):
            labels.append("Could not prepare")
        if UNKNOWN_COLUMN_PATTERN.search(line):
            labels.append("unknown column")
        if UPDATE_FAIL_PATTERN.search(line):
            labels.append("SQL update failed")
        problems.extend(f"{location} {label}" for label in labels)
    log_result = (("FAIL", ", ".join(problems)) if problems
                  else ("PASS", "no ASSERT, crash, 'Could not prepare' or unknown column"))

    ready = [(index, location, line, parse_timestamp(line))
             for index, (location, line) in enumerate(lines) if READY.search(line)]
    if not ready:
        missing = ("NOT SEEN", "no (worldserver-daemon) ready... line")
        return {"Log": log_result, "Restart": missing, "Uptime": missing}
    if len(ready) > 1:
        locations = ", ".join(location for _, location, _, _ in ready)
        restart = ("FAIL", f"{len(ready)} ready lines at {locations}; server restarted")
    else:
        ready_index = ready[0][0]
        markers = [location for location, line in lines[ready_index + 1:] if RESTART_MARKER.search(line)]
        restart = (("FAIL", "new startup at " + ", ".join(markers) + " after ready") if markers
                   else ("PASS", "one ready line and no startup after it"))

    _, ready_location, _, ready_time = ready[0]
    if ready_time is None:
        uptime = ("NOT SEEN", f"{ready_location} ready line has no timestamp")
    else:
        timed = [(location, stamp) for index, (location, line) in enumerate(lines)
                 if index >= ready[0][0] and (stamp := parse_timestamp(line)) is not None]
        latest_location, latest_time = max(timed, key=lambda item: item[1])
        elapsed = latest_time - ready_time
        if elapsed < MIN_UPTIME:
            uptime = ("FAIL", f"server up {format_duration(elapsed)} after ready at {ready_location}; needs 10 minutes")
        else:
            uptime = ("PASS", f"{ready_location} to {latest_location}, {format_duration(elapsed)} after ready")
    return {"Log": log_result, "Restart": restart, "Uptime": uptime}


def check_settings(conf_dir):
    missing = [str(relative) for relative in SETTINGS_FILES if not (Path(conf_dir) / relative).is_file()]
    if missing:
        return "FAIL", "missing " + ", ".join(missing)
    return "PASS", "aiplayerbot.conf and worldserver.conf.d/tortoisebots.conf present"


def describe_error(error):
    code = error.args[0] if error.args and isinstance(error.args[0], int) else None
    return type(error).__name__ + (" " + str(code) if code is not None else "")


def fetch_all(connection, sql):
    cursor = connection.cursor()
    cursor.execute(sql)
    return cursor.fetchall()


def check_updates(connections, errors, expected):
    details = []
    failed = unknown = False
    for database in DBS:
        if database in errors:
            details.append(f"{database}: {errors[database]}")
            unknown = True
            continue
        try:
            rows = fetch_all(connections[database], "SELECT `name` FROM `updates`")
        except Exception as error:  # noqa: BLE001 - every failed read is a failed check
            details.append(f"{database}: updates could not be read ({describe_error(error)})")
            failed = True
            continue
        names = expected.get(database, [])
        if not names:
            details.append(f"{database}: no module SQL files found")
            failed = True
            continue
        counts = Counter(row[0] for row in rows if row and row[0] is not None)
        problems = []
        for name in sorted(names):
            count = counts.get(name, 0)
            if count == 0:
                problems.append(f"{name} not recorded")
            elif count > 1:
                problems.append(f"{name} recorded {count} times")
        if problems:
            failed = True
            shown = ", ".join(problems[:10])
            if len(problems) > 10:
                shown += f", and {len(problems) - 10} more"
            details.append(f"{database}: {shown}")
        else:
            details.append(f"{database}: {len(names)} files recorded once")
    status = "FAIL" if failed else "NOT SEEN" if unknown else "PASS"
    return status, "; ".join(details)


def check_guards(connections, errors):
    if "world" in errors:
        return "NOT SEEN", f"world: {errors['world']}"
    try:
        rows = fetch_all(
            connections["world"],
            "SELECT `file`, `map`, `skipped` FROM `ai_route_skip` WHERE `skipped` <> 0 ORDER BY `file`")
    except Exception as error:  # noqa: BLE001 - every failed read is a failed check
        return "FAIL", f"world: ai_route_skip could not be read ({describe_error(error)})"
    if rows:
        names = [str(row[0]) for row in rows]
        return "FAIL", "skipped by a guard: " + ", ".join(names)
    return "PASS", "no SQL file skipped by a guard"


def check_tables(connections, errors, expected_schema):
    databases = [database for database in DBS if expected_schema.get(database)]
    if not databases:
        return "PASS", "no module tables expected"
    details = []
    failed = unknown = False
    for database in databases:
        if database in errors:
            details.append(f"{database}: {errors[database]}")
            unknown = True
            continue
        try:
            rows = fetch_all(
                connections[database],
                "SELECT `TABLE_NAME`, `COLUMN_NAME` FROM `information_schema`.`COLUMNS` "
                "WHERE `TABLE_SCHEMA` = DATABASE()")
        except Exception as error:  # noqa: BLE001 - every failed read is a failed check
            details.append(f"{database}: columns could not be read ({describe_error(error)})")
            failed = True
            continue
        actual = {}
        for table, column in rows:
            actual.setdefault(table, set()).add(column)
        missing_tables = []
        missing_columns = []
        for table in sorted(expected_schema[database]):
            expected_columns = expected_schema[database][table]
            if table not in actual:
                missing_tables.append(table)
            else:
                for column in expected_columns:
                    if column not in actual[table]:
                        missing_columns.append(f"{table}.{column}")
        if missing_tables or missing_columns:
            failed = True
            parts = []
            if missing_tables:
                parts.append("missing tables: " + ", ".join(missing_tables))
            if missing_columns:
                parts.append("missing columns: " + ", ".join(missing_columns))
            details.append(f"{database}: " + "; ".join(parts))
        else:
            details.append(f"{database}: {len(expected_schema[database])} tables present")
    status = "FAIL" if failed else "NOT SEEN" if unknown else "PASS"
    return status, "; ".join(details)


def connect_database(args, database):
    import pymysql
    options = {"database": getattr(args, database + "_db"), "connect_timeout": 10}
    for key, value in (("host", args.db_host), ("port", args.db_port), ("user", args.db_user),
                       ("password", args.db_pass), ("read_default_file", args.db_defaults)):
        if value is not None:
            options[key] = value
    return pymysql.connect(**options)


def check_database(connect, args, expected, schema):
    connections = {}
    errors = {}
    try:
        for database in DBS:
            connection = None
            try:
                connection = connect(args, database)
                cursor = connection.cursor()
                cursor.execute("SET SESSION TRANSACTION READ ONLY")
                connections[database] = connection
            except ImportError:
                errors[database] = "the pymysql package is not installed"
            except Exception as error:  # noqa: BLE001 - every failed connect is NOT SEEN
                if connection is not None:
                    try:
                        connection.close()
                    except Exception:  # noqa: BLE001 - closing must not hide the error
                        pass
                errors[database] = "cannot connect (" + describe_error(error) + ")"
        results = {
            "SQL files": check_updates(connections, errors, expected),
            "Guard skips": check_guards(connections, errors),
            "Tables": check_tables(connections, errors, schema),
        }
    finally:
        for connection in connections.values():
            try:
                connection.close()
            except Exception:  # noqa: BLE001 - closing must not hide the result
                pass
    return results


def build_parser():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--log", type=Path, action="append", required=True,
                        help="worldserver log file; repeat in capture order")
    parser.add_argument("--conf-dir", type=Path, required=True,
                        help="folder that holds worldserver.conf")
    parser.add_argument("--db-defaults", type=Path, help="MySQL option file with a [client] section")
    parser.add_argument("--db-host", help="MySQL host")
    parser.add_argument("--db-port", type=int, help="MySQL port")
    parser.add_argument("--db-user", help="MySQL user")
    parser.add_argument("--db-pass", help="MySQL password; prefer --db-defaults, --ask-pass or FIRST_START_DB_PASS")
    parser.add_argument("--ask-pass", action="store_true", help="ask for the MySQL password without echo")
    parser.add_argument("--world-db", default="world", help="world database name")
    parser.add_argument("--characters-db", default="characters", help="characters database name")
    parser.add_argument("--hotfixes-db", default="hotfixes", help="hotfixes database name")
    return parser


def parse_args(argv=None):
    parser = build_parser()
    args = parser.parse_args(argv)
    if args.db_pass is None:
        args.db_pass = os.environ.get("FIRST_START_DB_PASS")
    if args.ask_pass:
        args.db_pass = getpass.getpass("MySQL password: ")
    return args


def main(argv=None, connect=None):
    args = parse_args(argv)
    connect = connect or connect_database
    expected = expected_sql_files(SQL_DIR)
    schema = load_expected_schema(SQL_DIR)
    database = check_database(connect, args, expected, schema)
    log = check_log(args.log)
    result = {
        "SQL files": database["SQL files"],
        "Guard skips": database["Guard skips"],
        "Tables": database["Tables"],
        "Settings": check_settings(args.conf_dir),
        "Log": log["Log"],
        "Restart": log["Restart"],
        "Uptime": log["Uptime"],
    }
    for rule in RULES:
        status, evidence = result[rule]
        print(f"{status} {rule} - {evidence}")
    required = [result[rule][0] for rule in RULES]
    overall = "FAIL" if "FAIL" in required else "NOT SEEN" if "NOT SEEN" in required else "PASS"
    print(f"FIRST-START-CHECK {overall}")
    return {"PASS": 0, "FAIL": 1, "NOT SEEN": 2}[overall]


if __name__ == "__main__":
    raise SystemExit(main())
