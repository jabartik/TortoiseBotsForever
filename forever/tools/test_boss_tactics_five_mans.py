"""Guards the original five-man boss rows and the additive Stratholme event stands.

Three things a typo would silently break, because the loaders only count a refused row in the log:
  * an interrupt/avoid_cast/behind row naming a spell ForeverCore does not carry, or a boss that does not cast it
    (checked against forever/data/waterys/tactic-spells.csv, which records existence in the client DB2 build 70938
    and the cast on the Forever world data);
  * a shipped five-man plan whose boss step has no row at all, so the party sees generic AI at that boss;
  * a stand row the table refuses (bad role, slots, side, anchor radius or a duplicate key).
"""
import csv
import io
import math
import pathlib
import re
import sqlite3
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from test_route_guard import Replay

ROOT = pathlib.Path(__file__).resolve().parents[2]
SQL_DIR = ROOT / "forever/sql/world"
NEW_SQL = SQL_DIR / "2026_11_29_00_tortoisebots_boss_tactics_five_mans.sql"
EVENT_STANDS = SQL_DIR / "2026_12_05_91_tortoisebots_stratholme_event_stands.sql"
GANDLING_SQL = SQL_DIR / "2026_12_25_00_tortoisebots_boss_tactics_gandling.sql"
ZF_WARD_SQL = SQL_DIR / "2026_12_25_18_tortoisebots_boss_tactics_zulfarrak_ward.sql"
CORE_0145_SQL = SQL_DIR / "2026_12_30_05_tortoisebots_boss_tactics_core_0145.sql"
ZF_GUIDE = ROOT / "docs/play/dungeons/zulfarrak.md"
ARCHAEDAS_SQL = SQL_DIR / "2026_12_10_00_tortoisebots_uldaman_archaedas.sql"
SPELLS = ROOT / "forever/data/waterys/tactic-spells.csv"

MAPS = {36, 70, 209, 289, 329}
ZONE = {36: "The Deadmines", 70: "Uldaman", 209: "Zul'Farrak", 289: "Scholomance",
        329: "Stratholme (Live and Undead)"}
ROLES = {"tank", "ranged", "healer", "melee"}
# A spell listed in the creature's template spell list but with no timer in the world data: the row is kept for the
# cleave cone, and must be the only one without cast evidence.
TEMPLATE_LIST_ONLY = {("Zul'Farrak", "Chief Ukorz Sandscalp", 15496)}
# Boss steps of the newer run plans that deliberately ship without a boss-tactics row: a route loads and walks before
# its per-boss rows exist, and the row work is tracked on its own. Every other plan boss must be covered.
ROUTE_ONLY = {(209, 7271), (209, 7274)}
KNOWN_GAPS = {}

# TBF #1163, the Uldaman Archaedas event: the kill order, the east seats and the hold spot beside his spawn.
ARCHAEDAS_ADD = 2748          # Archaedas
ARCHAEDAS_GUARDIAN = 7076     # the six Earthen Guardians woken at 66 %
ARCHAEDAS_CUSTODIAN = 7309    # the wall Earthen Custodians (Reconstruct 10260 on him below 50 %)
ARCHAEDAS_WALL = {7077, 7309} # the wall line: Hallshapers and Custodians
ARCHAEDAS_WARDER = 10120      # the two inner Vault Warders woken at 33 %
ARCHAEDAS_SPAWN = (104.34, 272.31)            # his spawn, and the stand set's anchor
ARCHAEDAS_ANCHOR_R = 8.0
ARCHAEDAS_HOLD = (102.0, 271.0, -51.7)        # the tank's hold spot (leg 13 seq 4)
ARCHAEDAS_HOLD_KEY = (13, 4)
ARCHAEDAS_ENTRIES = "2748,7309,7077,7076,10120"   # the hold step's entries, unchanged by the migration
# The three east seats: (role, side, seq) -> (x, y, z).
ARCHAEDAS_SEATS = {('healer', 0, 0): (113.0, 277.0, -51.7),
                   ('ranged', 0, 0): (112.0, 275.5, -51.7),
                   ('ranged', 0, 1): (114.0, 278.0, -51.7)}
SEAT_GUARDIAN_YD = 7.0        # a seat stays this far off every Guardian statue (they used to sit on one)
SEAT_WALL_YD = 20.0           # and this far off the wall line, which wakes a minion every 10 s
SEAT_HOLD_YD = 15.0           # heal and cast range: the seats stay close to the tank
SEAT_ANCHOR_YD = 30.0         # inside the caster's worst-case range from the anchor
INNER_WARDER_YD = 35.0        # a Vault Warder spawn this close to the anchor is one of the two inner ones
STAND_COLUMNS = {'map': int, 'boss_entry': int, 'anchor': int, 'anchor_x': float, 'anchor_y': float,
                 'anchor_r': float, 'role': str, 'window_spell': int, 'aura': int, 'side': int, 'seq': int,
                 'x': float, 'y': float, 'z': float, 'dx': float, 'dy': float, 'slots': int, 'hold_ms': int,
                 'release_anchor': int, 'window_signal': str, 'comment': str}
STAND_DEFAULTS = {'slots': 5, 'hold_ms': 8000, 'window_signal': 'cast'}


def _tuples(body):
    """The ( ... ) tuples of a VALUES body, split on top-level commas (comments carry parentheses)."""
    out, cur, i, depth, quote = [], [], 0, 0, False
    while i < len(body):
        ch = body[i]
        if quote:
            cur.append(ch)
            if ch == "'":
                if i + 1 < len(body) and body[i + 1] == "'":
                    cur.append(body[i + 1])
                    i += 1
                else:
                    quote = False
        elif ch == "'":
            quote = True
            cur.append(ch)
        elif ch == "(":
            if depth == 0:
                cur = []
            else:
                cur.append(ch)
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                out.append("".join(cur))
                cur = []
            else:
                cur.append(ch)
        elif depth > 0:
            cur.append(ch)
        i += 1
    return out


def values_body(text, start):
    """The VALUES text from `start` (after the VALUES keyword) to its `;` outside quotes."""
    body, quote, i = [], False, start
    while i < len(text):
        ch = text[i]
        if quote:
            body.append(ch)
            if ch == "'":
                if i + 1 < len(text) and text[i + 1] == "'":
                    body.append(text[i + 1])
                    i += 1
                else:
                    quote = False
        elif ch == "'":
            quote = True
            body.append(ch)
        elif ch == ";":
            break
        else:
            body.append(ch)
        i += 1
    return "".join(body)


def values_bodies(text, table):
    """The VALUES bodies of every INSERT into `table`, ending at a `;` outside quotes (comments carry `;`)."""
    pattern = r"INSERT\s+(?:IGNORE\s+)?INTO\s+`%s`\s*(?:\([^)]*\)\s*)?VALUES\b" % re.escape(table)
    return [values_body(text, match.end()) for match in re.finditer(pattern, text, re.I)]


def ward_row_documented(sql_text, page_text):
    """The Known limits bullet naming the Greater Healing Ward 8179 kill_first row, or '' when either side is missing."""
    rows = named_rows(sql_text, "ai_boss_tactic")
    if not any((r.get("map"), r.get("boss_entry"), r.get("kind"), r.get("target_entry")) ==
               ("209", "8179", "kill_first", "0") for r in rows):
        return ""
    limits = page_text.split("## Known limits", 1)[-1].split("\n## ", 1)[0]
    for bullet in limits.split("\n- ")[1:]:
        if ("The tactic rows name four bosses" in bullet and "Greater Healing Ward" in bullet
                and "8179" in bullet and "kill_first" in bullet and "visible" in bullet):
            return bullet
    return ""


def strip_line_comments(text):
    """The text without its `--` comments: a comment's apostrophe or comma must not read as a value or a quote."""
    out, quote, i = [], False, 0
    while i < len(text):
        ch = text[i]
        if quote:
            out.append(ch)
            if ch == "'":
                if i + 1 < len(text) and text[i + 1] == "'":
                    out.append(text[i + 1])
                    i += 1
                else:
                    quote = False
        elif ch == "'":
            quote = True
            out.append(ch)
        elif text.startswith("--", i):
            at = text.find("\n", i)
            i = len(text) if at < 0 else at
            continue
        else:
            out.append(ch)
        i += 1
    return "".join(out)


def named_rows(text, table):
    """Every inserted row of `table` as a dict of the statement's column list (stripped, unquoted names)."""
    out = []
    text = strip_line_comments(text)
    for match in re.finditer(r"INSERT\s+(?:IGNORE\s+)?INTO\s+`%s`\s*\(([^)]*)\)\s*VALUES" % re.escape(table),
                             text, re.I):
        columns = [c.strip().strip("`") for c in match.group(1).split(",")]
        for raw in _tuples(values_body(text, match.end())):
            fields = next(csv.reader(io.StringIO(raw), quotechar="'", skipinitialspace=True))
            out.append(dict(zip(columns, (f.strip() for f in fields))))
    return out


def insert_rows(text, table):
    rows = []
    for body in values_bodies(text, table):
        for raw in _tuples(body):
            fields = next(csv.reader(io.StringIO(raw), quotechar="'", skipinitialspace=True))
            rows.append([f.strip() for f in fields])
    return rows


def deleted_maps(text, table):
    out = set()
    for match in re.finditer(r"DELETE\s+FROM\s+`%s`\s+WHERE\s+`map`\s+IN\s*\(([^)]*)\)" % re.escape(table),
                             text, re.I):
        out |= {int(v) for v in re.findall(r"\d+", match.group(1))}
    return out


def sql_statements(text):
    """The SQL statements of a file, split on `;` outside single-quoted strings, line comments removed."""
    text = strip_line_comments(text)
    out, cur, quote, i = [], [], False, 0
    while i < len(text):
        ch = text[i]
        if quote:
            cur.append(ch)
            if ch == "'":
                if i + 1 < len(text) and text[i + 1] == "'":
                    cur.append(text[i + 1])
                    i += 1
                else:
                    quote = False
        elif ch == "'":
            quote = True
            cur.append(ch)
        elif ch == ";":
            out.append("".join(cur))
            cur = []
        else:
            cur.append(ch)
        i += 1
    if "".join(cur).strip():
        out.append("".join(cur))
    return out


TACTIC_DDL = (
    "CREATE TABLE ai_boss_tactic (map INTEGER NOT NULL, boss_entry INTEGER NOT NULL, kind TEXT NOT NULL, "
    "target_entry INTEGER NOT NULL DEFAULT 0, spell_id INTEGER NOT NULL DEFAULT 0, "
    "priority INTEGER NOT NULL DEFAULT 0, param REAL NOT NULL DEFAULT 0, "
    "burn_order TEXT NOT NULL DEFAULT '', hp_min INTEGER NOT NULL DEFAULT 0, "
    "hp_max INTEGER NOT NULL DEFAULT 100, bot_aura INTEGER NOT NULL DEFAULT 0, "
    "tactic_mode TEXT NOT NULL DEFAULT '', window_s INTEGER NOT NULL DEFAULT 7, "
    "cycle_spell INTEGER NOT NULL DEFAULT 0, cycle_s INTEGER NOT NULL DEFAULT 0, "
    "spot_x REAL NOT NULL DEFAULT 0, spot_y REAL NOT NULL DEFAULT 0, spot_z REAL NOT NULL DEFAULT 0, "
    "healers INTEGER NOT NULL DEFAULT 0, comment TEXT NOT NULL DEFAULT '', "
    "PRIMARY KEY (map, boss_entry, kind, target_entry, spell_id, hp_min, hp_max))")
BOSS_TACTICS_DOC = ROOT / "docs/play/boss-tactics.md"


def replay_tactic_counts(maps):
    """Row counts per map after replaying the shipped migrations in file-name order."""
    replay = Replay()
    try:
        for path in sorted(SQL_DIR.glob("*.sql")):
            replay.apply_path(path)
        return {map_id: replay.db.execute("SELECT count(*) FROM ai_boss_tactic WHERE map = ?",
                                          (map_id,)).fetchone()[0] for map_id in maps}
    finally:
        replay.db.close()


def boss_tactics_table():
    """{map: (dungeon, map cell, tactic cell, stand cell)} of the docs table of maps with rows."""
    out = {}
    for line in BOSS_TACTICS_DOC.read_text().splitlines():
        match = re.match(r"^\|\s*([^|]+?)\s*\|\s*(\d+)\s*\|\s*([^|]+?)\s*\|\s*([^|]+?)\s*\|$", line)
        if match:
            out[int(match.group(2))] = match.groups()
    return out


def policy_maps(name):
    """The map ids of a `BossTacticsFiveManPolicy.h` switch, e.g. `FiveManMap` or `RaidTacticsMap`."""
    policy = (ROOT / "ai/playerbot/BossTacticsFiveManPolicy.h").read_text()
    source = policy[policy.index("inline bool %s(uint32_t map)" % name):]
    source = source[:source.index("\n}\n")]
    return {int(v) for v in re.findall(r"case\s+(\d+)\s*:", source)}


def plan_bosses():
    """(map, plan, boss entry) for every `boss` step of a shipped plan."""
    out = []
    for path in sorted(SQL_DIR.glob("*.sql")):
        text = path.read_text()
        plans = {}
        for body in values_bodies(text, "ai_dungeon_plan"):
            for raw in _tuples(body):
                fields = next(csv.reader(io.StringIO(raw), quotechar="'", skipinitialspace=True))
                plans[fields[0].strip()] = int(fields[1])
        for body in values_bodies(text, "ai_dungeon_step"):
            for raw in _tuples(body):
                fields = next(csv.reader(io.StringIO(raw), quotechar="'", skipinitialspace=True))
                plan, _, _, kind, entry = (f.strip() for f in fields[:5])
                if kind == "boss" and plan in plans:
                    out.append((plans[plan], plan, int(entry)))
    return out


def plan_maps():
    """{plan: map} from every ai_dungeon_plan row of the shipped files."""
    out = {}
    for path in sorted(SQL_DIR.glob("*.sql")):
        for row in insert_rows(path.read_text(), "ai_dungeon_plan"):
            out[row[0]] = int(row[1])
    return out


def hold_steps():
    """(plan, leg, seq) -> the hold step's `entries`, newest file wins (an update of its point keeps them)."""
    out = {}
    for path in sorted(SQL_DIR.glob("*.sql")):
        for row in insert_rows(path.read_text(), "ai_dungeon_step"):
            if row[3] == "hold":
                out[(row[0], int(row[1]), int(row[2]))] = row[13]
    return out


def _stand_row(raw):
    row = {}
    for column, conv in STAND_COLUMNS.items():
        value = raw.get(column)
        if value is None or value == "":
            row[column] = STAND_DEFAULTS.get(column, "" if conv is str else conv(0))
        else:
            row[column] = conv(value)
    return row


def _where_matches(row, where):
    """Whether a row matches a `col` = N / IN (...) WHERE clause (no condition, no match)."""
    terms = re.findall(r"`(\w+)`\s*(=\s*\d+|IN\s*\([^)]*\))", where)
    if not terms:
        return False
    for column, condition in terms:
        if column not in row:
            return False
        if row[column] not in {int(v) for v in re.findall(r"\d+", condition)}:
            return False
    return True


def stand_rows(skip=()):
    """{key: row} of the ai_boss_stand rows the shipped files leave, in file-name order: a DELETE drops rows, an
    INSERT replaces the row of its primary key. `skip` leaves files out (the state before a migration)."""
    out = {}
    for path in sorted(SQL_DIR.glob("*.sql")):
        if path.name in skip:
            continue
        text = path.read_text()
        for match in re.finditer(r"DELETE\s+FROM\s+`ai_boss_stand`\s+WHERE(.*?);", text, re.I | re.S):
            for key in [k for k, row in out.items() if _where_matches(row, match.group(1))]:
                del out[key]
        for raw in named_rows(text, "ai_boss_stand"):
            row = _stand_row(raw)
            out[(row["map"], row["boss_entry"], row["anchor"], row["role"], row["window_spell"], row["side"],
                 row["seq"])] = row
    return out


def spawn_list(map_id):
    """[(guid, entry, x, y)] of the map's committed spawn list (patrol waypoints included)."""
    out = []
    path = ROOT / ("forever/data/plans/spawns-map%d.tsv" % map_id)
    if not path.exists():
        return out
    for line in path.read_text().splitlines():
        if line.startswith("#") or not line.strip():
            continue
        parts = line.split()
        if parts[6] != "creature":
            continue
        out.append((int(parts[0]), int(parts[1]), float(parts[2]), float(parts[3])))
    return out


def seats_on_a_hold_entry(stands, holds, maps):
    """Seats standing within 1 yd of a spawn of an entry that the boss's own hold step lists in `entries`.

    A hold step frees the spot its own mobs stand on, so no stand seat of that boss may stand on one of them: the
    Archaedas seats sat on the Earthen Guardians' statues, which is where a waking add found its nearest target.
    Scope: hold steps whose first entry is a boss entry with stand rows."""
    spawns = {}
    hits = []
    for (plan, leg, seq), entries in sorted(holds.items()):
        listed = [int(v) for v in entries.split(",") if v.strip()]
        map_id = maps.get(plan)
        if not listed or map_id is None:
            continue
        seats = [row for row in stands.values() if row["map"] == map_id and row["boss_entry"] == listed[0]]
        if not seats:
            continue
        if map_id not in spawns:
            spawns[map_id] = spawn_list(map_id)
        for row in seats:
            for guid, entry, x, y in spawns[map_id]:
                if entry in listed and math.hypot(x - row["x"], y - row["y"]) < 1.0:
                    hits.append((plan, leg, seq, entry, guid))
    return hits


class FiveManRows(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.sql = NEW_SQL.read_text() + "\n" + EVENT_STANDS.read_text()
        cls.tactics = insert_rows(cls.sql, "ai_boss_tactic")
        cls.stands = insert_rows(cls.sql, "ai_boss_stand")
        cls.spells = {}
        for row in csv.DictReader(io.StringIO(SPELLS.read_text())):
            cls.spells[(row["raid_or_dungeon"], row["boss"], int(row["spell_id"]))] = row

    def test_every_map_has_tactic_and_stand_rows(self):
        self.assertEqual(deleted_maps(self.sql, "ai_boss_tactic"), MAPS)
        self.assertEqual(deleted_maps(self.sql, "ai_boss_stand"), MAPS)
        self.assertEqual({int(r[0]) for r in self.tactics}, MAPS)
        self.assertEqual({int(r[0]) for r in self.stands}, MAPS)

    def test_every_shipped_plan_boss_has_a_row(self):
        covered = {(int(r[0]), int(r[1])) for r in self.tactics} | {(int(r[0]), int(r[1])) for r in self.stands}
        covered |= {(int(r[0]), int(r[1])) for r in insert_rows(GANDLING_SQL.read_text(), "ai_boss_tactic")}
        bosses = [(m, p, e) for m, p, e in plan_bosses() if m in MAPS]
        self.assertTrue(bosses, "no shipped plan on the five maps found")
        for map_id, plan, entry in bosses:
            if (map_id, entry) in ROUTE_ONLY or (map_id, entry) in KNOWN_GAPS:
                continue
            self.assertIn((map_id, entry), covered, "plan %s boss %u has no row" % (plan, entry))

    def test_summoned_boss_stands_have_all_roles_and_source_coordinates(self):
        rows = insert_rows(EVENT_STANDS.read_text(), "ai_boss_stand")
        self.assertEqual(len(rows), 8)
        arrivals = {10808: (3614.7, -3187.64, 131.406),
                    10439: (4033.009, -3404.3293, 115.3554)}
        spawn_ids = {10808: 20053242, 10439: 20054050}
        spawns = {}
        for line in (ROOT / "forever/data/plans/spawns-map329.tsv").read_text().splitlines():
            if line.startswith("#") or not line.strip():
                continue
            parts = line.split()
            if parts[6] == "creature":
                spawns[int(parts[0])] = tuple(float(v) for v in parts[2:5])
        for boss, arrival in arrivals.items():
            selected = [r for r in rows if int(r[1]) == boss]
            self.assertEqual({r[6] for r in selected}, ROLES)
            for row in selected:
                self.assertEqual(int(row[0]), 329)
                self.assertEqual(tuple(float(v) for v in row[3:5]), arrival[:2])
                self.assertEqual(float(row[5]), 3)
                self.assertEqual(int(row[12]), 1)
                point = tuple(float(v) for v in row[9:12])
                if row[6] in ("tank", "melee"):
                    self.assertEqual(point, arrival)
                else:
                    self.assertEqual(point, spawns[spawn_ids[boss]])
                    self.assertLess(math.dist(point, arrival) + float(row[5]), 30)
        self.assertFalse(insert_rows(EVENT_STANDS.read_text(), "ai_boss_tactic"))

    def test_event_stands_replace_only_the_two_bosses_idempotently(self):
        columns = "map boss_entry anchor anchor_x anchor_y anchor_r role side seq x y z slots comment".split()
        with sqlite3.connect(":memory:") as db:
            db.execute("CREATE TABLE ai_boss_stand (" + ",".join(columns) + ")")
            untouched = [(329, 10440, 1), (289, 1853, 1), (1, 10808, 1)]
            db.executemany("INSERT INTO ai_boss_stand (map,boss_entry,anchor) VALUES (?,?,?)",
                           untouched + [(329, 10808, 99), (329, 10439, 99)])
            db.commit()
            sql = EVENT_STANDS.read_text().replace("START TRANSACTION;", "BEGIN;")
            for _ in range(2):
                db.executescript(sql)
                self.assertEqual(db.execute("SELECT count(*) FROM ai_boss_stand").fetchone()[0], 11)
                self.assertEqual(db.execute("SELECT count(*) FROM ai_boss_stand WHERE anchor=99").fetchone()[0], 0)
                for item in untouched:
                    self.assertEqual(db.execute("SELECT count(*) FROM ai_boss_stand WHERE map=? AND boss_entry=? AND anchor=?",
                                                item).fetchone()[0], 1)

    def test_event_rows_load_and_release_in_production_stand_policy(self):
        rows = insert_rows(EVENT_STANDS.read_text(), "ai_boss_stand")
        with tempfile.TemporaryDirectory() as temp:
            binary = str(pathlib.Path(temp) / "event_stands")
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(ROOT / "forever/tools/event_boss_stand_probe.cpp"), "-o", binary], check=True)
            result = subprocess.run([binary], input="\n".join(" ".join(r[:13]) for r in rows) + "\n",
                                    text=True, capture_output=True, check=True)
            self.assertIn("8 event stand rows: PASS", result.stdout)

    def test_gandling_rows_are_exact_without_waiving_stratholme(self):
        self.assertEqual(KNOWN_GAPS, {})
        self.assertNotIn((329, 10808), ROUTE_ONLY | KNOWN_GAPS.keys())
        self.assertNotIn((329, 10439), ROUTE_ONLY | KNOWN_GAPS.keys())
        self.assertIn((289, "scholomance", 1853), plan_bosses())
        rows = named_rows(GANDLING_SQL.read_text(), "ai_boss_tactic")
        self.assertEqual(
            [(int(r["map"]), int(r["boss_entry"]), r["kind"], int(r["target_entry"]), int(r["spell_id"]),
              int(r["priority"]), float(r["param"])) for r in rows],
            [(289, 1853, "tank_ignore", 11598, 0, 0, 0.0),
             (289, 1853, "kill_first", 11598, 0, 1, 0.0),
             (289, 1853, "kill_first", 1853, 0, 1, 0.0)])
        self.assertEqual([r["comment"] for r in rows], [
            "Darkmaster Gandling: the tank stays on him, the Risen Guardians 11598 are the damage dealers' own",
            "Darkmaster Gandling: a Risen Guardian on the healer first, else the nearest",
            "Darkmaster Gandling: himself, same priority as his guardians",
        ])

    def test_no_other_five_man_map_has_a_tank_ignore_row(self):
        policy = (ROOT / "ai/playerbot/BossTacticsFiveManPolicy.h").read_text()
        source = policy[policy.index("inline bool FiveManMap(uint32_t map)"):]
        source = source[:source.index("\n}\n")]
        five_man_maps = {int(v) for v in re.findall(r"case\s+(\d+)\s*:", source)}
        self.assertEqual(len(five_man_maps), 19)
        rows = [(path.name, row) for path in sorted(SQL_DIR.glob("*.sql"))
                for row in named_rows(path.read_text(), "ai_boss_tactic")
                if row.get("kind") == "tank_ignore"]
        five_man = [(name, int(row["map"]), int(row["boss_entry"]), int(row["target_entry"]))
                    for name, row in rows if int(row["map"]) in five_man_maps]
        self.assertEqual(five_man, [(GANDLING_SQL.name, 289, 1853, 11598)])

    def test_zulfarrak_ward_row_is_additive_and_idempotent(self):
        sql = ZF_WARD_SQL.read_text()
        rows = named_rows(sql, "ai_boss_tactic")
        columns = ("map", "boss_entry", "kind", "target_entry", "spell_id", "priority")
        self.assertEqual([tuple(row[column] for column in columns) for row in rows],
                         [("209", "8179", "kill_first", "0", "0", "0")])
        existing = [(int(m), int(b), k, int(t), int(s), int(p)) for m, b, k, t, s, p, *_ in self.tactics]
        expected = sorted(existing + [(209, 8179, "kill_first", 0, 0, 0)])
        db = sqlite3.connect(":memory:")
        self.addCleanup(db.close)
        db.execute("""CREATE TABLE ai_boss_tactic (
            map INTEGER, boss_entry INTEGER, kind TEXT, target_entry INTEGER, spell_id INTEGER, priority INTEGER,
            hp_min INTEGER DEFAULT 0, hp_max INTEGER DEFAULT 100, comment TEXT,
            PRIMARY KEY (map, boss_entry, kind, target_entry, spell_id, hp_min, hp_max))""")
        db.executemany("INSERT INTO ai_boss_tactic (%s) VALUES (?, ?, ?, ?, ?, ?)" % ", ".join(columns), existing)
        for _ in range(2):
            db.executescript(sql.replace("INSERT IGNORE", "INSERT OR IGNORE"))
            self.assertEqual(sorted(db.execute("SELECT %s FROM ai_boss_tactic" % ", ".join(columns))), expected)

    def test_zulfarrak_ward_row_is_named_in_the_known_limits(self):
        sql = ZF_WARD_SQL.read_text()
        page = ZF_GUIDE.read_text()
        self.assertTrue(ward_row_documented(sql, page),
                        "Known limits must name the Greater Healing Ward (8179) kill_first row")
        self.assertEqual(ward_row_documented(sql.replace("8179", "8178"), page), "",
                         "removing the SQL row must fail the check")
        self.assertEqual(
            ward_row_documented(sql, page.replace("Greater Healing Ward (8179)", "")), "",
            "removing the guide sentence must fail the check")

    def test_zulfarrak_ward_can_be_scanned_attacked_and_kept_as_target(self):
        tactics = (ROOT / "forever/src/slice/SliceBossTactics.cpp").read_text()
        scan = tactics[tactics.index("BossTacticsFight ScanBossTactics("):]
        scan = scan[:scan.index("BossInterruptScan FindBossInterrupt(")]
        attack = tactics[tactics.index("bool BossTacticsKillFirstAction::Execute("):]
        attack = attack[:attack.index("\n}\n")]
        eligibility = tactics[tactics.index("\nbool PassiveKillFirstTarget("):tactics.index(scan)]
        self.assertIn('for (char const* key:{"attackers","possible targets no los"})', scan)
        self.assertIn("bot->IsWithinLOSInMap(unit)", eligibility)
        self.assertIn("FindBossKillFirst(ai,bot,ScanBossTactics(ai,bot))", attack)
        self.assertIn("KillFirstSummonTarget(ai,bot,pick)", attack)
        self.assertIn("TortoiseBots::run::BotInLiveRun(bot)", eligibility)
        self.assertIn("return KillFirstSummon(facts);", eligibility)
        invalid = (ROOT / "ai/playerbot/strategy/values/InvalidTargetValue.cpp").read_text()
        self.assertIn('qualifier == "current target" && KillFirstSummonTarget(ai, bot, target)', invalid)

    def test_ward_first_hit_does_not_change_eligibility(self):
        tactics = (ROOT / "forever/src/slice/SliceBossTactics.cpp").read_text()
        eligibility = tactics.split("BossTacticsFight ScanBossTactics(", 1)[0]
        eligibility = eligibility[eligibility.rindex("\nbool PassiveKillFirstTarget("):]
        self.assertFalse("unit->IsInCombat()" in eligibility, "A hit must not end the ward exemption")
        self.assertFalse("unit->IsTotem()" in eligibility, "The row must also work for an NPC guardian summon")
        self.assertIn("FiveManMap(bot->GetMapId())", eligibility)
        self.assertIn("unit->ToTempSummon()", eligibility)
        scan = tactics.split("BossTacticsFight ScanBossTactics(", 1)[1].split("// Viscidus' globs", 1)[0]
        self.assertIn("IsListedKillFirstSummon(bot,unit) ? !KillFirstSummonTarget(ai,bot,unit) : !Engaged(bot,unit)", scan)

    def test_row_spells_are_forever_casts(self):
        for row in self.tactics:
            map_id, boss, kind, target, spell = (int(row[0]), int(row[1]), row[2], int(row[3]), int(row[4]))
            comment_boss = row[7].split(":", 1)[0]
            if kind in ("interrupt", "avoid_cast", "behind"):
                self.assertGreater(spell, 0, row)
                fact = self.spells.get((ZONE[map_id], comment_boss, spell))
                self.assertIsNotNone(fact, "no Forever fact for %s %s %u" % (ZONE[map_id], comment_boss, spell))
                self.assertEqual(fact["exists"], "yes", fact)
                if (ZONE[map_id], comment_boss, spell) not in TEMPLATE_LIST_ONLY:
                    self.assertNotIn("no static evidence", fact["cast_on_forever"], fact)
                if kind in ("avoid_cast", "behind"):
                    self.assertGreater(float(row[6]), 0.0, row)
            else:
                self.assertEqual(kind, "kill_first", row)
                self.assertGreater(target, 0, row)

    def test_stand_rows_are_loadable(self):
        keys = set()
        anchors = {}
        self.assertEqual({int(r[0]) for r in self.stands}, MAPS)
        for row in self.stands:
            map_id, boss, anchor = int(row[0]), int(row[1]), int(row[2])
            ax, ay, ar = float(row[3]), float(row[4]), float(row[5])
            role, side, seq = row[6], int(row[7]), int(row[8])
            x, y, slots = float(row[9]), float(row[10]), int(row[12])
            self.assertIn(role, ROLES, row)
            self.assertGreater(ar, 0.0, row)
            self.assertIn(side, (0, 1), row)
            self.assertTrue(1 <= slots <= 8, row)
            self.assertLessEqual(math.hypot(x - ax, y - ay), 24.0 + 0.01, row)
            key = (map_id, boss, anchor, role, side, seq)
            self.assertNotIn(key, keys, "duplicate stand key %s" % (key,))
            keys.add(key)
            have = anchors.setdefault((map_id, boss, anchor), (ax, ay, ar))
            self.assertEqual(have, (ax, ay, ar), "anchor %s disagrees with its first row" % (key,))


class Core0145TacticRows(unittest.TestCase):
    def setUp(self):
        self.db = sqlite3.connect(":memory:")
        self.addCleanup(self.db.close)
        self.db.execute(TACTIC_DDL)
        for sql in sql_statements(NEW_SQL.read_text()):
            if sql.strip().startswith("INSERT INTO `ai_boss_tactic`"):
                self.db.execute(sql)

    def rows(self):
        return set(self.db.execute("SELECT * FROM ai_boss_tactic"))

    def test_removes_only_the_shipped_balnazzar_interrupt_on_each_apply(self):
        self.db.execute("INSERT INTO ai_boss_tactic (map, boss_entry, kind, spell_id) VALUES "
                        "(329, 10813, 'interrupt', 1326114), (329, 10813, 'dispel_priority', 12098)")
        obsolete = self.db.execute("SELECT * FROM ai_boss_tactic WHERE map = 329 AND boss_entry = 10813 "
                                   "AND kind = 'interrupt' AND spell_id = 12098").fetchone()
        before = self.rows()
        self.assertIn(obsolete, before)
        for _ in range(2):
            self.db.executescript(CORE_0145_SQL.read_text())
            self.assertEqual(self.rows(), before - {obsolete})

    def test_preserves_edited_balnazzar_interrupt(self):
        self.db.execute("UPDATE ai_boss_tactic SET priority = 1 WHERE map = 329 AND boss_entry = 10813")
        before = self.rows()
        self.db.executescript(CORE_0145_SQL.read_text())
        self.assertEqual(self.rows(), before)


class BossTacticsTableDocs(unittest.TestCase):
    def test_plan_maps_with_route_upgrade_migrations(self):
        self.assertEqual(plan_maps()["uldaman"], 70)

    def test_tactic_row_counts_match_the_sql_replay(self):
        counts = replay_tactic_counts((36, 70, 329, 429))
        self.assertEqual(counts, {36: 6, 70: 18, 329: 8, 429: 6})
        table = boss_tactics_table()
        self.assertEqual({map_id: table[map_id][2] for map_id in counts},
                         {map_id: str(count) for map_id, count in counts.items()})

    def test_hall_of_thanes_rows_are_marked_not_run_and_map_3065_is_not_armed(self):
        cell = boss_tactics_table()[3065][2]
        self.assertIn("not run", cell)
        self.assertIn("4", cell)
        self.assertNotIn(3065, policy_maps("FiveManMap"))
        self.assertNotIn(3065, policy_maps("RaidTacticsMap"))

    def test_kind_row_is_qualified_as_five_man_and_raid_kinds_stay_listed(self):
        text = BOSS_TACTICS_DOC.read_text()
        kind_row = next(line for line in text.splitlines() if line.startswith("| `kind` |"))
        for kind in ("interrupt", "kill_first", "behind", "avoid_cast", "dispel_priority"):
            self.assertIn("`%s`" % kind, kind_row)
        self.assertIn("five-man", kind_row.lower())
        self.assertIn("RaidKind", kind_row)
        self.assertIn("The shared raid kinds read the same table:", text)


class ArchaedasRows1163(unittest.TestCase):
    """TBF #1163: the Uldaman Archaedas event's kill order, its east seats and the hold spot beside his spawn.

    The live run lost two of three attempts at the same point. The only kill_first row kept the damage on the Earthen
    Guardians while both Vault Warders woke at 33 % and killed the group, and every healer and ranged seat stood on a
    Guardian statue, 13 yd from the wall line and 18-19 yd from a warder, so a waking add's nearest target was a caster.
    The migration puts the Custodians first, opens a priority-0 burn of Archaedas while a warder is engaged, moves the
    seats east inside the guardian ring and the tank's hold spot beside the boss's own spawn."""

    DECOYS = [(36, 644, "kill_first", 4075, 0, 1), (70, 2748, "kill_first", 7077, 0, 3),
              (70, 2748, "behind", 0, 8374, 0)]
    TACTIC_DDL = ("CREATE TABLE ai_boss_tactic (map INTEGER, boss_entry INTEGER, kind TEXT, target_entry INTEGER, "
                  "spell_id INTEGER NOT NULL DEFAULT 0, priority INTEGER NOT NULL DEFAULT 0, "
                  "param REAL NOT NULL DEFAULT 0, hp_min INTEGER NOT NULL DEFAULT 0, "
                  "hp_max INTEGER NOT NULL DEFAULT 100, comment TEXT NOT NULL DEFAULT '')")
    STAND_DDL = ("CREATE TABLE ai_boss_stand (map INTEGER, boss_entry INTEGER, anchor INTEGER, anchor_x REAL, "
                 "anchor_y REAL, anchor_r REAL, role TEXT, side INTEGER, seq INTEGER, x REAL, y REAL, z REAL, "
                 "slots INTEGER, comment TEXT)")

    STEP_DDL = ("CREATE TABLE ai_dungeon_step (plan TEXT, leg INTEGER, seq INTEGER, kind TEXT, entry INTEGER, "
                "x REAL, y REAL, z REAL, radius REAL, item INTEGER, param INTEGER, flags INTEGER, timeout_s INTEGER, "
                "entries TEXT, comment TEXT)")

    @classmethod
    def setUpClass(cls):
        cls.text = ARCHAEDAS_SQL.read_text()
        cls.rows = insert_rows(cls.text, "ai_boss_tactic")
        cls.spawns = spawn_list(70)
        cls.holds = hold_steps()
        cls.maps = plan_maps()

    def test_the_migration_names_the_archaedas_rows_and_nothing_else(self):
        want = {(70, 2748, "kill_first", 7309), (70, 2748, "kill_first", 7076), (70, 10120, "kill_first", 2748)}
        self.assertEqual({(int(r[0]), int(r[1]), r[2], int(r[3])) for r in self.rows}, want)
        self.assertEqual([int(r[4]) for r in self.rows], [0, 0, 0], "a kill_first row carries no spell")
        self.assertEqual({int(r[5]) for r in self.rows if int(r[1]) == ARCHAEDAS_ADD}, {1, 2})
        self.assertEqual({int(r[5]) for r in self.rows if int(r[1]) == ARCHAEDAS_WARDER}, {0})
        self.assertEqual({float(r[6]) for r in self.rows}, {0.0}, "no row carries a radius")
        self.assertEqual(
            re.findall(r"\b(DELETE FROM|INSERT INTO|UPDATE|ALTER TABLE|CREATE TABLE)\s+`(\w+)`", self.text),
            [("DELETE FROM", "ai_boss_tactic"), ("INSERT INTO", "ai_boss_tactic"),
             ("DELETE FROM", "ai_boss_stand"), ("INSERT INTO", "ai_boss_stand"), ("UPDATE", "ai_dungeon_step")])

    def _applied(self, times):
        """The (tactics, stands, hold) rows after the shipped five-man file and `times` runs of the migration, with
        decoy rows seeded between them so a statement that reaches past the Archaedas rows shows up."""
        db = sqlite3.connect(":memory:")
        db.execute(self.TACTIC_DDL)
        db.execute(self.STAND_DDL)
        db.execute(self.STEP_DDL)
        db.executescript(NEW_SQL.read_text())
        db.executemany("INSERT INTO ai_boss_tactic (map, boss_entry, kind, target_entry, spell_id, priority) "
                       "VALUES (?,?,?,?,?,?)", self.DECOYS)
        db.executemany("INSERT INTO ai_dungeon_step (plan, leg, seq, kind, entry, x, y, z, radius, item, param, "
                       "flags, timeout_s, entries, comment) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
                       [("uldaman", 13, 4, "hold", 2, 94.0, 267.8, -52.0, 45.0, 0, 3, 40, 600,
                         ARCHAEDAS_ENTRIES, "boss hold: the event's mobs are fought on the spot until DONE"),
                        ("uldaman", 13, 5, "wait_object", 124369, 137.7, 288.1, -52.1, 0.0, 0, 1, 0, 60, "",
                         "wait for object 124369 active")])
        for _ in range(times):
            db.executescript(self.text.replace("START TRANSACTION;", "BEGIN;"))
        tactics = sorted(db.execute("SELECT map, boss_entry, kind, target_entry, spell_id, priority, param, "
                                    "hp_min, hp_max FROM ai_boss_tactic").fetchall())
        stands = sorted(db.execute("SELECT map, boss_entry, role, side, seq, x, y, z, anchor, anchor_x, anchor_y, "
                                   "anchor_r, slots FROM ai_boss_stand").fetchall())
        steps = sorted(db.execute("SELECT plan, leg, seq, kind, entry, x, y, z, radius, param, flags, timeout_s, "
                                  "entries FROM ai_dungeon_step").fetchall())
        db.close()
        return tactics, stands, steps

    def test_applied_rows_are_exact_and_idempotent(self):
        once = self._applied(1)
        self.assertEqual(once, self._applied(2), "a second run writes other rows")
        tactics = once[0]
        for decoy in self.DECOYS:
            self.assertEqual(sum(1 for row in tactics if row[:6] == decoy), 1,
                             "the migration rewrote a row it does not own: %s" % (decoy,))
        decoy_keys = {(decoy[1], decoy[3]) for decoy in self.DECOYS}
        self.assertEqual({(row[1], row[3]): (row[5], row[4], row[6], row[7], row[8]) for row in tactics
                          if row[0] == 70 and row[2] == "kill_first" and row[1] in (ARCHAEDAS_ADD, ARCHAEDAS_WARDER)
                          and (row[1], row[3]) not in decoy_keys},
                         {(ARCHAEDAS_ADD, 7309): (1, 0, 0.0, 0, 100),
                          (ARCHAEDAS_ADD, 7076): (2, 0, 0.0, 0, 100),
                          (ARCHAEDAS_WARDER, ARCHAEDAS_ADD): (0, 0, 0.0, 0, 100)})
        for entry in (6906, 6907, 6908, 7023):
            self.assertTrue(any(row[0] == 70 and row[1] == entry and row[2] == "kill_first" for row in tactics),
                            "the migration dropped the map 70 kill_first rows of %u" % entry)
        seats = [row for row in once[1] if row[0] == 70 and row[1] == ARCHAEDAS_ADD]
        self.assertEqual(len(seats), 3, "the stand set of the boss is not the three east seats")
        for row in seats:
            role, side, seq = row[2], row[3], row[4]
            self.assertIn((role, side, seq), ARCHAEDAS_SEATS, "a stand key outside the seats")
            x, y, z = row[5], row[6], row[7]
            want_x, want_y, want_z = ARCHAEDAS_SEATS[(role, side, seq)]
            self.assertAlmostEqual(x, want_x, delta=0.01)
            self.assertAlmostEqual(y, want_y, delta=0.01)
            self.assertAlmostEqual(z, want_z, delta=0.01)
            self.assertEqual((row[8], row[12]), (1, 1), "anchor 1 and one slot per seat")
            self.assertEqual((row[9], row[10], row[11]),
                             (ARCHAEDAS_SPAWN[0], ARCHAEDAS_SPAWN[1], ARCHAEDAS_ANCHOR_R))
        steps = once[2]
        hold = [row for row in steps if (row[1], row[2]) == ARCHAEDAS_HOLD_KEY]
        self.assertEqual(len(hold), 1)
        self.assertEqual(hold[0][5:8], ARCHAEDAS_HOLD, "the hold spot did not move beside the boss's spawn")
        self.assertEqual(hold[0][8:13], (45.0, 3, 40, 600, ARCHAEDAS_ENTRIES),
                         "the hold row lost its radius, param, flags, timeout or entries")
        self.assertEqual([row for row in steps if (row[1], row[2]) == (13, 5)],
                         [("uldaman", 13, 5, "wait_object", 124369, 137.7, 288.1, -52.1, 0.0, 1, 0, 60, "")],
                         "the migration moved the step after the hold")

    def _hold(self):
        at = re.search(r"UPDATE `ai_dungeon_step` SET `x` = ([-\d.]+), `y` = ([-\d.]+), `z` = ([-\d.]+)", self.text)
        self.assertTrue(at, "the migration has no hold spot UPDATE")
        return tuple(float(v) for v in at.groups())

    def test_seats_clear_the_statues_the_walls_and_both_warders(self):
        seats = [row for key, row in stand_rows().items() if key[0] == 70 and key[1] == ARCHAEDAS_ADD]
        self.assertEqual({(row["role"], row["side"], row["seq"]) for row in seats}, set(ARCHAEDAS_SEATS))
        guardians = [spawn for spawn in self.spawns if spawn[1] == ARCHAEDAS_GUARDIAN]
        walls = [spawn for spawn in self.spawns if spawn[1] in ARCHAEDAS_WALL]
        inner = [spawn for spawn in self.spawns if spawn[1] == ARCHAEDAS_WARDER
                 and math.hypot(spawn[2] - ARCHAEDAS_SPAWN[0], spawn[3] - ARCHAEDAS_SPAWN[1]) <= INNER_WARDER_YD]
        self.assertEqual((len(guardians), len(inner)), (6, 2))
        hold = self._hold()
        self.assertEqual(hold, ARCHAEDAS_HOLD)
        for row in seats:
            where = "%s seat %u/%u" % (row["role"], row["side"], row["seq"])
            near_guardian = min(math.hypot(s[2] - row["x"], s[3] - row["y"]) for s in guardians)
            self.assertGreaterEqual(near_guardian, SEAT_GUARDIAN_YD, "%s stands %.1f yd from a Guardian statue"
                                    % (where, near_guardian))
            near_wall = min(math.hypot(s[2] - row["x"], s[3] - row["y"]) for s in walls)
            self.assertGreaterEqual(near_wall, SEAT_WALL_YD, "%s stands %.1f yd from the wall line" % (where, near_wall))
            for spawn in inner:
                mine = math.hypot(spawn[2] - row["x"], spawn[3] - row["y"])
                tank = math.hypot(spawn[2] - hold[0], spawn[3] - hold[1])
                self.assertGreater(mine, tank, "%s is %.1f yd from warder %u, the tank only %.1f" % (where, mine,
                                    spawn[0], tank))
            self.assertLessEqual(math.hypot(row["x"] - hold[0], row["y"] - hold[1]), SEAT_HOLD_YD)
            self.assertLessEqual(math.hypot(row["x"] - ARCHAEDAS_SPAWN[0], row["y"] - ARCHAEDAS_SPAWN[1]),
                                 SEAT_ANCHOR_YD)
            self.assertEqual((row["anchor_x"], row["anchor_y"], row["anchor_r"]),
                             (ARCHAEDAS_SPAWN[0], ARCHAEDAS_SPAWN[1], ARCHAEDAS_ANCHOR_R), where)
            self.assertEqual(row["slots"], 1, where)
        boss = next(spawn for spawn in self.spawns if spawn[1] == ARCHAEDAS_ADD)
        self.assertLessEqual(math.hypot(boss[2] - hold[0], boss[3] - hold[1]), 3.0,
                             "the hold spot is not beside the boss's spawn")
        self.assertLessEqual(math.hypot(hold[0] - ARCHAEDAS_SPAWN[0], hold[1] - ARCHAEDAS_SPAWN[1]),
                             ARCHAEDAS_ANCHOR_R, "the hold spot left the stand set's anchor circle")
        warder_yd = [math.hypot(spawn[2] - hold[0], spawn[3] - hold[1]) for spawn in inner]
        self.assertGreaterEqual(min(warder_yd), 30.0, "the hold spot is inside a Vault Warder's reach")
        self.assertLessEqual(max(warder_yd) - min(warder_yd), 3.0, "the hold spot favours one Vault Warder")

    def test_no_seat_stands_on_a_hold_entrys_spawn(self):
        after = seats_on_a_hold_entry(stand_rows(), self.holds, self.maps)
        self.assertEqual(after, [], "a stand seat stands on a spawn its boss's own hold step lists")
        before = seats_on_a_hold_entry(stand_rows(skip=(ARCHAEDAS_SQL.name,)), self.holds, self.maps)
        uldaman = [hit for hit in before if hit[0] == "uldaman"]
        self.assertGreaterEqual(len(uldaman), len(ARCHAEDAS_SEATS), "the lint does not find the shipped seats")
        self.assertTrue(any((hit[1], hit[2]) == ARCHAEDAS_HOLD_KEY and hit[3] == ARCHAEDAS_GUARDIAN
                            for hit in uldaman), "the lint does not find a seat on a Guardian statue")


class HallOfThanesTacticRows1227(unittest.TestCase):
    """Map 3065 ships four boss tactic rows, but the map is in neither boss-tactics map list, so they never run.

    The guide must say so and must not claim the rows interrupt or put the Summoner first."""

    GUIDE = ROOT / "docs/play/dungeons/hall-of-thanes.md"

    def _maps(self, function):
        policy = (ROOT / "ai/playerbot/BossTacticsFiveManPolicy.h").read_text()
        source = policy[policy.index("inline bool %s(uint32_t map)" % function):]
        source = source[:source.index("\n}\n")]
        return {int(v) for v in re.findall(r"case\s+(\d+)\s*:", source)}

    def test_map_3065_is_in_neither_tactic_map_list(self):
        five_man = self._maps("FiveManMap")
        raids = self._maps("RaidTacticsMap")
        self.assertIn(289, five_man)
        self.assertIn(70, five_man)
        self.assertIn(531, raids)
        self.assertIn(533, raids)
        self.assertNotIn(3065, five_man)
        self.assertNotIn(3065, raids)

    def test_the_four_map_3065_sql_rows_still_ship(self):
        rows = [(int(r["map"]), int(r["boss_entry"]), r["kind"], int(r["target_entry"]), int(r["spell_id"]))
                for path in sorted(SQL_DIR.glob("*.sql"))
                for r in named_rows(path.read_text(), "ai_boss_tactic") if int(r["map"]) == 3065]
        self.assertEqual(rows, [
            (3065, 261316, "kill_first", 263438, 0),
            (3065, 261316, "interrupt", 0, 1293228),
            (3065, 263438, "interrupt", 0, 1291218),
            (3065, 263438, "interrupt", 0, 20793),
        ])

    def test_guide_says_the_map_3065_rows_never_run(self):
        text = " ".join(self.GUIDE.read_text().split())
        self.assertIn("do not run on map 3065 (the map is not in the boss-tactics map lists)", text)
        self.assertIn("the map 3065 tactic rows never run", text)
        self.assertIn("none runs, because map 3065 is absent from", text)
        self.assertNotIn("tactic rows interrupt", text)
        self.assertNotIn("They interrupt", text)
        self.assertNotIn("first on the kill-first list", text)
        self.assertNotIn("has tactic rows only for", text)
        self.assertNotIn("Only Magmatus has boss tactic rows", text)


if __name__ == "__main__":
    unittest.main()
