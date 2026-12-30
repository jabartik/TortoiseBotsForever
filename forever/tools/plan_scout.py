#!/usr/bin/env python3
"""Offline pre-run scout for TBF dungeon plans.

Checks:
  C1 one-to-one spawn match parity with TbPlanMatch.h (missing, near, contested);
  C2 point floor, path, liquid and held hostile (mesh checks need --console and --character);
  C3 rest/stand reach of a not-dead hostile (storey skip needs line of sight);
  C4 patrol lanes from waypoint paths, landmarks and formations;
  C5 stand-pull shot: line of sight, shot range and dead zone;
  C6 a pull/boss target within the assist radius of another uncleared pack;
  C7 floor changes between consecutive points (path detour or no path);
  C8 RANGE: stand-pull stand to every listed unit home (hit over 28.5 yd, warn over 27; offline);
  C9 WALK: the straight walk to a stand passes within 20 yd of a living pack that is not the row's (offline);
  C10 WANDER: a pull row whose standing pack also names a creature that walks far (waypoints, a follower of a walking
      leader, or random movement), outside the row's radius and more than 25 yd from the pack's middle or radius + 15 from
      the row point. The run can try a pull or mop up a lone survivor before it pauses. Hit: a walker spawned in the
      row's radius and the walkers together may exhaust the patrol wait. Warn: a long walk without that estimated risk.
      Info: the walker is in the standing pack's formation. Time in the default pack-clear band is excluded from the wait.
  C11: info for pull unit rows with no fixed spawn and for targets with neither a fixed spawn nor a unit row that the
      pull could miss. A door or event condition alone gives no evidence that the target appears.
  C12 FIGHT PLACE: living hostiles near a boss fight's tank point or configured seats on the same storey (offline).
      Boss rows only. Scripted groups are covered by a small list of known summons.
      No line of sight is checked, so a wall may be between the fight place and the hostile.
  C13 pack units outside the default clear band around a pull row's point, including stand pulls (offline).

Which checks earned their place (live stops of 2026-12-21/22) and which are noise:
  proven useful: C6, C1 (ranked first), C8 RANGE (BRD leg 1 seq 247: a unit 33-36 yd from its stand), C9 WALK
                 (Scholomance 573 and 608), C3 rest/stand reach, and the mesh checks C2/C5/C7 when --console is given
                 (BRD 321/377/487/564/620, LBRS 2/58/100/409, Scholomance 559: points off the floor or without sight).
  noise: C4 patrol lanes flag about 22 % of all steps, so they are OFF by default (--c4 turns them on, reported as info).

Inputs: the box's world DB via `--mysql`, or the committed
forever/data/plans/{spawns,paths,formations}-mapN.tsv (`--tsv DIR` overrides),
and plan rows from the migrations (replayed with test_plan_rows_forever.final_plan)
or from `--mysql` / `--dump-plan`.

C10 also reads a movement file (`--movement FILE`): creature formations, wander distances, walk speeds, path move types
and node delays, which the committed lists do not carry. `--export-movement FILE --mysql CMD` writes it from a world DB
(SELECT only). `--wanderers` runs C10 alone, over every shipped plan (or `--plan`), into DIR/wanderers.{tsv,md}.
C10 does not read movement driven by scripts, such as escorts or scripted waypoints.

Output per plan: DIR/<plan>-scout.tsv and DIR/<plan>-scout.txt (summary).
Thresholds are flags; assist defaults to CreatureFamilyAssistanceRadius from
`--conf` (10) plus a 0.5 yd margin.

Stdlib Python only; no hosts, accounts or passwords in code or output.
"""
import argparse
import collections
from contextlib import closing
from functools import lru_cache
import glob
import math
import os
import re
import shlex
import sqlite3
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HERE)
import plan_rows_forever as P  # noqa: E402

ROOT = os.path.dirname(HERE)  # .../forever
DATA = os.path.join(ROOT, 'data', 'plans')

# TbPlanMatch.h constants
MATCH_YD = 5.0
NEAR_YD = 15.0

# DungeonPlanPolicy.h flags
FLAG_ALLIANCE = 2
FLAG_HORDE = 4
FLAG_DONE_DATA = 8
FLAG_DONE_OBJECT = 16
FLAG_STAND_PULL = 8192
FLAG_DEAD_GOSSIP_OK = 32768
FLAG_WADE = 131072
FLAG_SWIM = 524288
FLAG_DONE_ATTACKABLE = 1073741824

# Unit flags from the core (Unit.h)
UNIT_FLAG_IMMUNE_TO_PC = 0x00000100
UNIT_FLAG_NOT_SELECTABLE = 0x02000000

MOVE_KINDS = ('move', 'move_direct', 'move_hop_exact')
STAND_POINT_KINDS = ('rest', 'hold')
POINT_KINDS = MOVE_KINDS + STAND_POINT_KINDS + ('portal',)

# Output ranking: C6 and C1 first, then the mesh checks and the rest.
CHECK_RANK = {check: rank for rank, check in enumerate(
    ('C6', 'C1', 'C12', 'C13', 'C10', 'C8', 'C9', 'C2', 'C5', 'C7', 'C3', 'C4', 'C11'))}

# C10: the run's own reads (runtime/DungeonRunPolicy.h kPatrolSeeYd, kSpawnPatrolSeeYd, kStandPullSeeYd, kSpawnOwnTolYd,
# kPatrolWaitMs) and the report's own limits.
WANDER_PACK_YD = 25.0        # farther than this from the standing pack's middle ...
WANDER_EDGE_YD = 15.0        # ... or than the row's radius + this from the row point
STILL_WANDER_YD = 10.0       # a random mover that strays no farther stands with its pack
PATROL_SEE_YD = 30.0         # a walker is read this far outside the radius
STAND_PATROL_SEE_YD = 60.0   # ... on a stand-pull row this far
SPAWN_PATROL_SEE_YD = 60.0   # ... and one that spawned inside the radius this far
PACK_CLEAR_MARGIN_YD = 10.0  # Shipped AiPlayerbot.DungeonRunPackClearMarginYd
PACK_RESIDUE_Z_YD = 10.0     # DungeonRunPolicy.h kPackResidueZYd
SPAWN_OWN_TOL_YD = 1.0       # a spawn this close to the radius belongs to the row (its wait ends in a pause)
PATROL_WAIT_S = 60.0         # TortoiseBots.Run.PatrolWaitSec default (a row's patrol_wait_s overrides it)
WALK_YPS, RUN_YPS = 2.5, 7.0  # the core's base speeds, times creature_template speed_walk / speed_run
# GroupAIFlags (CreatureGroups.h): members assist (1), leader assists (2), idle in formation (0x200: members follow)
FORMATION_LINK = 0x1 | 0x2 | 0x200
FORMATION_FOLLOW = 0x200
SEVERITIES = ('hit', 'info', 'warn', 'unproved', 'pooled')

# Default thresholds (spec): the brief's flags.
DEFAULTS = dict(
    shot_yd=30.0,
    aggro_yd=20.0,
    spread_yd=4.0,
    held_yd=10.0,
    floor_yd=2.0,
    end_gap_yd=5.0,
    storey_yd=8.0,
    dead_zone_yd=0.0,
    floor_gap_yd=8.0,
    detour_x=3.0,
    eye_z=1.5,
    faction='horde',
    assist_margin_yd=0.5,
    range_hit_yd=28.5,
    range_warn_yd=27.0,
    walk_yd=20.0,
    fight_tank_yd=20.0,
    fight_seat_yd=15.0,
    fight_warn_yd=8.0,
    c4=False,
)

Finding = collections.namedtuple(
    'Finding',
    'plan leg seq step kind check severity value_yd z_gap_yd detail units spawns margin')


# ------------------------------------------------------------------------------------------------------------- inputs

def parse_float(text, default=0.0):
    try:
        return float(text)
    except (TypeError, ValueError):
        return default


def parse_int(text, default=0):
    try:
        return int(float(text))
    except (TypeError, ValueError):
        return default


def read_spawns_tsv(directory, mp):
    """Creature spawns from spawns-map<mp>.tsv (objects ignored). Optional 9th column: wander_distance."""
    spawns = []
    path = os.path.join(directory, f'spawns-map{mp}.tsv')
    if not os.path.exists(path):
        raise SystemExit(f'missing spawn list: {os.path.basename(path)}')
    with open(path, encoding='utf-8') as f:
        metadata = {}
        for line in f:
            if 'Columns:' in line and line.startswith('#'):
                names = line.split('Columns:', 1)[1].split()
                metadata = {name: names.index(name) for name in ('rank', 'caster') if name in names}
            if line.startswith('#') or not line.strip():
                continue
            cols = line.rstrip('\n').split('\t')
            if len(cols) < 8:
                continue
            guid, entry, x, y, z, mt, kind, pid = cols[:8]
            if kind != 'creature':
                continue
            wander = parse_float(cols[8], None) if len(cols) > 8 and 8 not in metadata.values() else None
            spawns.append(dict(guid=parse_int(guid), entry=parse_int(entry), x=parse_float(x),
                               y=parse_float(y), z=parse_float(z), move=parse_int(mt),
                               kind=kind, path=parse_int(pid), wander=wander or 0.0, wander_recorded=wander is not None,
                               npcflag=0, unit_flags=0, pooled=False,
                               **{name: cols[i] for name, i in metadata.items() if i < len(cols)}))
    return spawns


def read_paths_tsv(directory, mp):
    """{path_id: [(node, x, y, z)]} from paths-map<mp>.tsv, nodes sorted."""
    paths = collections.defaultdict(list)
    path = os.path.join(directory, f'paths-map{mp}.tsv')
    if not os.path.exists(path):
        return {}
    with open(path, encoding='utf-8') as f:
        for line in f:
            if line.startswith('#') or not line.strip():
                continue
            cols = line.rstrip('\n').split('\t')
            if len(cols) < 5:
                continue
            pid, node, x, y, z = cols[:5]
            paths[parse_int(pid)].append((parse_int(node), parse_float(x), parse_float(y), parse_float(z)))
    for pid in paths:
        paths[pid].sort(key=lambda n: n[0])
    return dict(paths)


def read_formations_tsv(directory, mp):
    """[(leader, member, group_ai)] from formations-map<mp>.tsv (empty when the file is absent)."""
    edges = []
    path = os.path.join(directory, f'formations-map{mp}.tsv')
    if not os.path.exists(path):
        return edges
    with open(path, encoding='utf-8') as f:
        for line in f:
            if line.startswith('#') or not line.strip():
                continue
            cols = line.rstrip('\n').split('\t')
            if len(cols) < 3:
                continue
            edges.append((parse_int(cols[0]), parse_int(cols[1]), parse_int(cols[2])))
    return edges


def _mysql_query(command, query):
    args = shlex.split(command) + ['-B', '-N', '-e', query]
    proc = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if proc.returncode != 0:
        raise SystemExit('mysql query failed (exit %d)' % proc.returncode)
    rows = []
    for line in proc.stdout.splitlines():
        rows.append(line.split('\t'))
    return rows


def _mysql_columns(command, table):
    cols = set()
    for row in _mysql_query(command, f'SHOW COLUMNS FROM `{table}`'):
        if row:
            cols.add(row[0])
    return cols


def load_plan_mysql(command, plan):
    """Plan rows from the box world DB. Every required column is checked explicitly."""
    step_cols = ['plan', 'leg', 'seq', 'kind', 'entry', 'x', 'y', 'z', 'radius', 'param', 'flags']
    unit_cols = ['plan', 'leg', 'seq', 'idx', 'entry', 'x', 'y', 'z', 'role']
    have_step = _mysql_columns(command, 'ai_dungeon_step')
    for col in step_cols:
        if col not in have_step:
            raise SystemExit(f'ai_dungeon_step is missing column: {col}')
    have_unit = _mysql_columns(command, 'ai_dungeon_step_unit')
    for col in unit_cols:
        if col not in have_unit:
            raise SystemExit(f'ai_dungeon_step_unit is missing column: {col}')
    if not re.fullmatch(r'[A-Za-z0-9_]+', plan):
        raise SystemExit('plan name has unexpected characters')
    def q(cols, table, order):
        sql = f"SELECT {', '.join('`%s`' % c for c in cols)} FROM `{table}` WHERE `plan` = '{plan}' ORDER BY {order}"
        return [dict(zip(cols, row)) for row in _mysql_query(command, sql)]
    optional = [c for c in ('entries', 'patrol_wait_s') if c in have_step]
    step_rows = q(step_cols + optional, 'ai_dungeon_step', 'leg, seq')
    unit_rows = q(unit_cols, 'ai_dungeon_step_unit', 'leg, seq, idx')
    map_rows = _mysql_query(command, f"SELECT `map` FROM `ai_dungeon_plan` WHERE `plan` = '{plan}'")
    map_id = parse_int(map_rows[0][0], 0) if map_rows else 0
    steps = {}
    for r in step_rows:
        r = dict(r)
        for c in ('leg', 'seq', 'entry', 'param', 'flags'):
            r[c] = parse_int(r[c])
        for c in ('x', 'y', 'z', 'radius'):
            r[c] = parse_float(r[c])
        steps[(r['leg'], r['seq'])] = r
    units = []
    for r in unit_rows:
        r = dict(r)
        for c in ('leg', 'seq', 'idx', 'entry'):
            r[c] = parse_int(r[c])
        for c in ('x', 'y', 'z'):
            r[c] = parse_float(r[c])
        units.append(r)
    return plan, map_id, steps, units


def load_plan_dump(path, plan=None):
    text = open(path, encoding='utf-8').read()
    table = P.parse_sql(text)
    steps = {}
    for r in table.get('ai_dungeon_step', (None, []))[1]:
        r = dict(r)
        for c in ('leg', 'seq', 'entry', 'item', 'param', 'flags', 'timeout_s'):
            if c in r:
                r[c] = parse_int(r[c])
        for c in ('x', 'y', 'z', 'radius'):
            if c in r:
                r[c] = parse_float(r[c])
        steps[(r['leg'], r['seq'])] = r
    units = []
    for r in table.get('ai_dungeon_step_unit', (None, []))[1]:
        r = dict(r)
        for c in ('leg', 'seq', 'idx', 'entry'):
            r[c] = parse_int(r[c])
        for c in ('x', 'y', 'z'):
            r[c] = parse_float(r[c])
        units.append(r)
    plan_rows = table.get('ai_dungeon_plan', (None, []))[1]
    map_id = 0
    if plan_rows:
        map_id = parse_int(plan_rows[0].get('map'), 0)
        if not plan:
            plan = str(plan_rows[0].get('plan', ''))
    if not plan:
        plan = os.path.splitext(os.path.basename(path))[0]
    return plan, map_id, steps, units


def load_plan_migrations(plan, *, upto=None):
    """Replay the shipped plan file and later migrations through the given file, or through the latest file."""
    import test_plan_rows_forever as T  # lazy: only for the committed SQL replay
    if plan not in T.shipped():
        raise SystemExit(f'unknown plan in shipped migrations: {plan}')
    _path, map_id = T.shipped()[plan]
    rows, units = T.final_plan(plan, upto=upto)
    steps = {}
    for key, r in rows.items():
        r = dict(r)
        for c in ('leg', 'seq', 'entry', 'item', 'param', 'flags', 'timeout_s'):
            if c in r:
                r[c] = parse_int(r[c])
        for c in ('x', 'y', 'z', 'radius'):
            if c in r:
                r[c] = parse_float(r[c])
        steps[(int(key[0]), int(key[1]))] = r
    clean_units = []
    for u in units:
        u = dict(u)
        for c in ('leg', 'seq', 'idx', 'entry'):
            u[c] = parse_int(u[c])
        for c in ('x', 'y', 'z'):
            u[c] = parse_float(u[c])
        clean_units.append(u)
    return plan, map_id, steps, clean_units


@lru_cache(maxsize=1)
def load_boss_seats():
    """Replay the committed stand table and return {(map, boss entry): [(seat name, point)]}."""
    import test_plan_rows_forever as T

    seats = collections.defaultdict(dict)
    table_stmt = re.compile(
        r'^(CREATE TABLE(?: IF NOT EXISTS)?|INSERT(?: IGNORE)? INTO|DELETE FROM|UPDATE|REPLACE INTO)'
        r'\s+`?ai_boss_stand\b', re.I)
    with closing(sqlite3.connect(':memory:')) as db:
        db.execute('CREATE TABLE DUAL (dummy)')
        db.execute('INSERT INTO DUAL VALUES (1)')
        for path in sorted(glob.glob(os.path.join(ROOT, 'sql', 'world', '*.sql'))):
            if os.path.basename(path) in T.ROUTE_BACKUP_MIGRATIONS:
                continue
            with open(path, encoding='utf-8', errors='replace') as f:
                sql = f.read()
            if 'ai_boss_stand' not in sql:
                continue
            statements = T._split_sql_statements(sql)
            # The guard expectations describe the shipped route state used by the offline replay.
            guards = {m[1]: 1 for stmt in statements
                      if (m := re.fullmatch(r'SELECT\s+@(\w+)\s+AS\s+guard_expect_1', stmt, re.I))}
            for stmt in statements:
                if not table_stmt.match(stmt):
                    continue
                stmt = re.sub(r'\s+ENGINE\s*=.*$', '', stmt, flags=re.I | re.S)
                stmt = re.sub(r'^INSERT IGNORE\b', 'INSERT OR IGNORE', stmt, flags=re.I)
                db.execute(stmt, guards)
        for mp, boss, role, x, y, z, dx, dy, ax, ay, slots in db.execute(
                "SELECT map, boss_entry, role, x, y, z, dx, dy, anchor_x, anchor_y, slots FROM ai_boss_stand "
                "WHERE role IN ('tank', 'melee', 'ranged', 'healer') AND slots BETWEEN 1 AND 8 "
                "ORDER BY map, boss_entry, anchor, role, window_spell, side, seq"):
            # BossStandPolicy.h SlotPosition uses 9 yd spacing and falls back to the direction from the anchor.
            if math.hypot(dx, dy) <= 0.0001:
                dx, dy = x - ax, y - ay
            length = math.hypot(dx, dy)
            if length <= 0.0001:
                dx, dy, length = 1.0, 0.0, 1.0
            for slot in range(slots):
                offset = 9.0 * slot / length
                seats[mp, boss][(f'{role} seat', (x + dx * offset, y + dy * offset, z))] = None
    return {key: tuple(places) for key, places in seats.items()}


def read_conf_assist_radius(path):
    """CreatureFamilyAssistanceRadius from a worldserver.conf; default 10."""
    if not path:
        return 10.0
    try:
        text = open(path, encoding='utf-8').read()
    except OSError:
        raise SystemExit(f'cannot read conf: {path}')
    m = re.search(r'^\s*CreatureFamilyAssistanceRadius\s*=\s*([0-9.]+)', text, re.M)
    return parse_float(m.group(1), 10.0) if m else 10.0


def _require_columns(command, table, cols):
    have = _mysql_columns(command, table)
    for col in cols:
        if col not in have:
            raise SystemExit(f'{table} is missing column: {col}')


def load_spawns_mysql(command, map_id, difficulty=1):
    """Spawns, waypoint paths, formations and pools from the box world DB (map and difficulty filtered)."""
    if not re.fullmatch(r'[0-9]+', str(difficulty)):
        raise SystemExit(f'bad difficulty: {difficulty}')
    diff = int(difficulty)
    _require_columns(command, 'creature', ['guid', 'id', 'map', 'position_x', 'position_y', 'position_z',
                                           'MovementType', 'wander_distance', 'spawnDifficulties', 'npcflag',
                                           'unit_flags'])
    _require_columns(command, 'creature_template', ['entry', 'npcflag', 'unit_flags'])
    _require_columns(command, 'creature_addon', ['guid', 'PathId'])
    _require_columns(command, 'creature_template_addon', ['entry', 'PathId'])
    _require_columns(command, 'waypoint_path_node', ['PathId', 'NodeId', 'PositionX', 'PositionY', 'PositionZ'])
    _require_columns(command, 'creature_formations', ['leaderGUID', 'memberGUID', 'groupAI'])
    _require_columns(command, 'pool_members', ['type', 'spawnId', 'poolSpawnId'])

    normal = f"FIND_IN_SET('{diff}', REPLACE(c.spawnDifficulties, ' ', '')) > 0"
    rows = _mysql_query(command,
        "SELECT c.guid, c.id, c.position_x, c.position_y, c.position_z, c.MovementType, c.wander_distance, "
        "COALESCE(c.npcflag, t.npcflag, 0), COALESCE(c.unit_flags, t.unit_flags, 0) "
        "FROM `creature` c LEFT JOIN `creature_template` t ON t.entry = c.id "
        f"WHERE c.map = {int(map_id)} AND {normal} ORDER BY c.guid")
    spawns = []
    spawn_by_guid = {}
    for row in rows:
        if len(row) < 9:
            continue
        s = dict(guid=parse_int(row[0]), entry=parse_int(row[1]), x=parse_float(row[2]),
                 y=parse_float(row[3]), z=parse_float(row[4]), move=parse_int(row[5]),
                 wander=parse_float(row[6], 0.0), kind='creature', path=0,
                 npcflag=parse_int(row[7]), unit_flags=parse_int(row[8]), pooled=False)
        spawns.append(s)
        spawn_by_guid[s['guid']] = s

    path_rows = _mysql_query(command,
        "SELECT c.guid, CASE WHEN a.guid IS NOT NULL THEN COALESCE(a.PathId, 0) ELSE COALESCE(ta.PathId, 0) END "
        "FROM `creature` c "
        "LEFT JOIN `creature_addon` a ON a.guid = c.guid "
        "LEFT JOIN `creature_template_addon` ta ON ta.entry = c.id "
        f"WHERE c.map = {int(map_id)} AND {normal} ORDER BY c.guid")
    path_ids = set()
    for row in path_rows:
        if len(row) < 2:
            continue
        guid = parse_int(row[0])
        pid = parse_int(row[1])
        if guid in spawn_by_guid:
            spawn_by_guid[guid]['path'] = pid
        if pid:
            path_ids.add(pid)
    paths = collections.defaultdict(list)
    if path_ids:
        ids = ','.join(str(p) for p in sorted(path_ids))
        node_rows = _mysql_query(command,
            "SELECT n.PathId, n.NodeId, n.PositionX, n.PositionY, n.PositionZ FROM `waypoint_path_node` n "
            f"WHERE n.PathId IN ({ids}) ORDER BY n.PathId, n.NodeId")
        for row in node_rows:
            if len(row) < 5:
                continue
            paths[parse_int(row[0])].append((parse_int(row[1]), parse_float(row[2]),
                                             parse_float(row[3]), parse_float(row[4])))
    for pid in paths:
        paths[pid].sort(key=lambda n: n[0])

    formation_rows = _mysql_query(command,
        "SELECT f.leaderGUID, f.memberGUID, f.groupAI FROM `creature_formations` f "
        "JOIN `creature` c ON c.guid = f.memberGUID "
        f"WHERE c.map = {int(map_id)} AND {normal} ORDER BY f.leaderGUID, f.memberGUID")
    formations = []
    for row in formation_rows:
        if len(row) < 3:
            continue
        formations.append((parse_int(row[0]), parse_int(row[1]), parse_int(row[2])))

    pool_rows = _mysql_query(command,
        "SELECT DISTINCT p.spawnId FROM `pool_members` p "
        "JOIN `creature` c ON c.guid = p.spawnId "
        f"WHERE p.type = 0 AND c.map = {int(map_id)} AND {normal} ORDER BY p.spawnId")
    for row in pool_rows:
        if row:
            guid = parse_int(row[0])
            if guid in spawn_by_guid:
                spawn_by_guid[guid]['pooled'] = True
    return spawns, dict(paths), formations


class Console:
    """One box console helper: sends one `.tb` line (with a #token) and reads its reply line."""

    def __init__(self, command, character, map_id, interval=0.25, timeout=15.0):
        self.argv = shlex.split(command)
        self.character = character
        self.map_id = int(map_id)
        self.interval = max(0.0, float(interval))
        self.timeout = float(timeout)
        self._last = 0.0
        self._seq = 0
        self._cache = {}

    @staticmethod
    def _parse_reply(output, token, kind):
        found = None
        for raw in (output or '').splitlines():
            line = raw.strip()
            if token not in line:
                continue
            idx = line.find(f'{kind} ')
            if idx < 0:
                continue
            body = line[idx:].strip()
            if body.endswith(token):
                body = body[:-len(token)].rstrip()
            found = body
        if found is None:
            return None
        reply = {'_line': found}
        for word in found.split():
            if '=' in word:
                key, value = word.split('=', 1)
                reply[key] = value
        return reply

    def _query(self, line):
        if line in self._cache:
            return self._cache[line]
        if self._last:
            wait = self.interval - (time.monotonic() - self._last)
            if wait > 0:
                time.sleep(wait)
        self._seq += 1
        token = f'#sc{self._seq}'
        try:
            proc = subprocess.run(self.argv + [f'{line} {token}'], stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, text=True, timeout=self.timeout)
            output = proc.stdout
        except (OSError, subprocess.TimeoutExpired):
            output = ''
        self._last = time.monotonic()
        reply = self._parse_reply(output, token, line.split()[1])
        self._cache[line] = reply
        return reply

    @staticmethod
    def _coord(point):
        return '%.2f,%.2f,%.2f' % (float(point[0]), float(point[1]), float(point[2]))

    def probe(self, a, b=None):
        words = ['.tb', 'probe', self.character, self._coord(a)]
        if b is not None:
            words.append(self._coord(b))
        return self._query(' '.join(words))

    def los(self, a, b):
        return self._query(f'.tb los {self._coord(a)} {self._coord(b)} map={self.map_id}')


# ------------------------------------------------------------------------------------------------------------- C1 match

def _dist(a, b):
    return math.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2)


def _spawn_xyz(s):
    return (float(s['x']), float(s['y']), float(s['z']))


def match_plan_units(rows, spawns_by_entry):
    """Exact port of TbPlanMatch.h MatchPlanUnits. Returns (units, tally).

    units are ordered as rows (which are sorted by (leg, seq, idx)). Each unit:
    dict(leg, seq, idx, entry, role, x, y, z, result, yd, spawn_id, optional)."""
    rows = sorted(rows, key=lambda r: (int(r['leg']), int(r['seq']), int(r['idx'])))
    check_units = []
    for r in rows:
        entry = int(r['entry'])
        check_units.append(dict(leg=int(r['leg']), seq=int(r['seq']), idx=int(r['idx']), entry=entry,
                                role=str(r.get('role', 'pack')), x=float(r['x']), y=float(r['y']), z=float(r['z']),
                                result='missing', yd=0.0, spawn_id=None,
                                optional=not bool(spawns_by_entry.get(entry))))

    def spawns_for(entry):
        return spawns_by_entry.get(entry) or None

    row_used = [False] * len(rows)
    spawn_used = set()

    def run_pass(patrol_rows):
        pairs = []
        for i, r in enumerate(rows):
            if (str(r.get('role', 'pack')) == 'patrol') != patrol_rows or row_used[i]:
                continue
            lst = spawns_for(int(r['entry']))
            if not lst:
                continue
            rp = _spawn_xyz(r)
            for s in lst:
                yd = _dist(rp, _spawn_xyz(s))
                if yd <= NEAR_YD:
                    pairs.append((yd, i, int(s['guid'])))
        pairs.sort(key=lambda p: (p[0], p[1], p[2]))
        for yd, i, sid in pairs:
            if row_used[i] or sid in spawn_used:
                continue
            row_used[i] = True
            spawn_used.add(sid)
            unit = check_units[i]
            unit['result'] = 'matched' if yd <= MATCH_YD else 'near'
            unit['yd'] = yd
            unit['spawn_id'] = sid

    run_pass(False)
    run_pass(True)

    for i, r in enumerate(rows):
        if row_used[i] or str(r.get('role', 'pack')) != 'patrol':
            continue
        lst = spawns_for(int(r['entry']))
        if not lst:
            continue
        link = None
        link_yd = 0.0
        rp = _spawn_xyz(r)
        for j, r2 in enumerate(rows):
            if j == i or str(r2.get('role', 'pack')) == 'patrol':
                continue
            if (int(r2['leg']), int(r2['seq']), int(r2['entry'])) != (int(r['leg']), int(r['seq']), int(r['entry'])):
                continue
            yd = _dist(rp, _spawn_xyz(r2))
            if link is None or yd < link_yd:
                link = j
                link_yd = yd
        if link is None or check_units[link]['result'] == 'missing':
            continue
        linked_sid = check_units[link]['spawn_id']
        for s in lst:
            if int(s['guid']) != linked_sid:
                continue
            yd = _dist(rp, _spawn_xyz(s))
            if yd <= NEAR_YD:
                unit = check_units[i]
                unit['result'] = 'matched' if yd <= MATCH_YD else 'near'
                unit['yd'] = yd
                unit['spawn_id'] = linked_sid
            break

    tally = dict(matched=0, near=0, missing=0, optional=0, steps=0, steps_ok=0, steps_short=0)
    step_tally = collections.defaultdict(lambda: dict(found=False, short=False))
    for u in check_units:
        t = step_tally[(u['leg'], u['seq'])]
        if u['result'] == 'matched':
            tally['matched'] += 1
            t['found'] = True
        elif u['result'] == 'near':
            tally['near'] += 1
            t['found'] = True
        else:
            tally['missing'] += 1
            if u['optional']:
                tally['optional'] += 1
            else:
                t['short'] = True
    for t in step_tally.values():
        tally['steps'] += 1
        if t['found'] and not t['short']:
            tally['steps_ok'] += 1
        else:
            tally['steps_short'] += 1
    return check_units, tally


def _fmt_units(unit_rows):
    return ','.join(f"{u['idx']}:{u['entry']}" for u in sorted(unit_rows, key=lambda u: int(u['idx'])))


def _fmt_spawns(items):
    return ','.join(f"{s['guid']}:{s['entry']}@{d:.1f}" for s, d in items)


def check_c1(plan, steps, units, match_units, spawns_by_entry, spawn_by_guid, step_index):
    findings = []
    by_step_units = collections.defaultdict(list)
    for u in units:
        by_step_units[(int(u['leg']), int(u['seq']))].append(u)
    unit_by_key = {(u['leg'], u['seq'], u['idx']): u for u in match_units}

    # spawn owner from the one-to-one result
    spawn_owner = {}
    for i, u in enumerate(match_units):
        if u['result'] in ('matched', 'near') and u['spawn_id'] is not None:
            spawn_owner.setdefault(u['spawn_id'], i)

    for u in match_units:
        key = (u['leg'], u['seq'])
        st = steps.get(key, {})
        step_idx = step_index.get(key, 0)
        us = _fmt_units(by_step_units.get(key, []))
        if u['result'] == 'near':
            detail = f"entry {u['entry']} matched {u['yd']:.1f} yd from spawn {u['spawn_id']} (5-15 yd near)"
            findings.append(Finding(plan, u['leg'], u['seq'], step_idx, st.get('kind', ''), 'C1', 'warn',
                                    u['yd'], '', detail, us,
                                    f"{u['spawn_id']}:{u['entry']}@{u['yd']:.1f}", NEAR_YD - u['yd']))
        elif u['result'] == 'missing' and not u['optional']:
            lst = spawns_by_entry.get(u['entry']) or []
            best = None
            for s in lst:
                d = _dist((u['x'], u['y'], u['z']), _spawn_xyz(s))
                if best is None or (d, int(s['guid'])) < (best[0], int(best[1]['guid'])):
                    best = (d, s)
            if best:
                detail = f"entry {u['entry']} missing: nearest spawn {best[1]['guid']} at {best[0]:.1f} yd"
                sp = f"{best[1]['guid']}:{u['entry']}@{best[0]:.1f}"
                margin = max(0.0, best[0] - NEAR_YD)
            else:
                detail = f"entry {u['entry']} missing: no spawn on map"
                sp = ''
                margin = 0.0
            findings.append(Finding(plan, u['leg'], u['seq'], step_idx, st.get('kind', ''), 'C1', 'hit',
                                    best[0] if best else '', '', detail, us, sp, margin))

    # contested: another row took this row's nearest spawn
    seen_contested = set()
    for i, u in enumerate(match_units):
        lst = spawns_by_entry.get(u['entry']) or []
        if not lst:
            continue
        rp = (u['x'], u['y'], u['z'])
        best = None
        for s in lst:
            d = _dist(rp, _spawn_xyz(s))
            if best is None or (d, int(s['guid'])) < (best[0], int(best[1]['guid'])):
                best = (d, s)
        if best is None or best[0] > NEAR_YD:
            continue
        d1, sp = best
        if u['spawn_id'] == int(sp['guid']):
            continue  # this row took that spawn too (the exporter's pack + patrol duplicate, pass 3)
        owner_i = spawn_owner.get(int(sp['guid']))
        if owner_i is None or owner_i == i:
            continue
        owner_u = match_units[owner_i]
        sig = (i, owner_i, int(sp['guid']))
        if sig in seen_contested:
            continue
        seen_contested.add(sig)
        share = (u['leg'], u['seq']) == (owner_u['leg'], owner_u['seq'])
        key = (u['leg'], u['seq'])
        st = steps.get(key, {})
        step_idx = step_index.get(key, 0)
        d2 = owner_u['yd']
        detail = (f"entry {u['entry']} nearest spawn {sp['guid']} taken by leg {owner_u['leg']} seq {owner_u['seq']} "
                  f"idx {owner_u['idx']} ({d1:.1f} vs {d2:.1f} yd, same_step={'yes' if share else 'no'})")
        sev = 'pooled' if spawn_by_guid.get(int(sp['guid']), {}).get('pooled') else 'warn'
        findings.append(Finding(plan, u['leg'], u['seq'], step_idx, st.get('kind', ''), 'C1', sev,
                                d1, '', detail, _fmt_units(by_step_units.get(key, [])),
                                f"{sp['guid']}:{sp['entry']}@{d1:.1f},{sp['guid']}:{sp['entry']}@{d2:.1f}",
                                max(0.0, NEAR_YD - d1)))
    return findings


# ------------------------------------------------------------------------------------------------------------- simulation

def _formation_closure(guids, formations):
    if not guids or not formations:
        return set(guids)
    adj = collections.defaultdict(set)
    for leader, member, group_ai in formations:
        if group_ai and group_ai != 3:
            continue
        adj[leader].add(member)
        adj[member].add(leader)
    out = set(guids)
    queue = list(guids)
    while queue:
        cur = queue.pop()
        for nxt in adj.get(cur, ()):
            if nxt not in out:
                out.add(nxt)
                queue.append(nxt)
    return out


def is_hostile(spawn, ignore_entries):
    if spawn.get('kind') not in (None, '', 'creature'):
        return False
    if int(spawn.get('npcflag') or 0) != 0:
        return False
    flags = int(spawn.get('unit_flags') or 0)
    if flags & (UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_IMMUNE_TO_PC):
        return False
    if int(spawn['entry']) in ignore_entries:
        return False
    return True


def row_allowed(row, faction):
    flags = int(row.get('flags') or 0)
    if flags & FLAG_ALLIANCE and faction != 'alliance':
        return False
    if flags & FLAG_HORDE and faction != 'horde':
        return False
    return True


def listed_entries(row):
    return {parse_int(e) for e in str(row.get('entries') or '').split(',')} - {0}


def simulate_plan(steps, spawns, formations, match_units, assist_eff, faction,
                  radius_kills=False, ignore_entries=frozenset()):
    """Walk the steps and return (dead_before, kill_step, matched_by_step).

    dead_before[(leg, seq)] = frozenset of spawn guids dead before that step.
    kill_step[guid] = (step_key, step_index) of the first step that killed it.
    matched_by_step[(leg, seq)] = set of spawn guids C1 matched exactly to that step."""
    order = sorted(steps)
    step_index = {k: i for i, k in enumerate(order)}
    spawn_by_guid = {int(s['guid']): s for s in spawns}
    matched_by_step = collections.defaultdict(set)
    unit_by_step = collections.defaultdict(list)
    for u in match_units:
        unit_by_step[(u['leg'], u['seq'])].append(u)
    for key, us in unit_by_step.items():
        for u in us:
            if u['result'] == 'matched' and u['spawn_id'] is not None:
                matched_by_step[key].add(u['spawn_id'])

    dead = set()
    dead_before = {}
    kill_step = {}
    for key in order:
        dead_before[key] = frozenset(dead)
        row = steps[key]
        if row.get('kind') not in ('pull', 'boss'):
            continue
        if not row_allowed(row, faction):
            continue
        killed = set(matched_by_step.get(key, set()))
        killed |= _formation_closure(killed, formations)
        seeds = set(killed)
        ring = set()
        if seeds:
            for s in spawns:
                guid = int(s['guid'])
                if guid in killed:
                    continue
                sp = _spawn_xyz(s)
                for seed_guid in seeds:
                    seed = spawn_by_guid.get(seed_guid)
                    if seed and _dist(sp, _spawn_xyz(seed)) <= assist_eff:
                        ring.add(guid)
                        break
        killed |= ring
        if radius_kills:
            r = float(row.get('radius') or 0.0)
            if r > 0:
                rp = (float(row['x']), float(row['y']), float(row['z']))
                for s in spawns:
                    if _dist(_spawn_xyz(s), rp) <= r:
                        killed.add(int(s['guid']))
        for guid in killed:
            if guid not in dead:
                dead.add(guid)
                kill_step[guid] = (key, step_index[key])
    return dead_before, kill_step, matched_by_step, step_index, order


# ------------------------------------------------------------------------------------------------------------- C3

def _assist_ring(hostile, spawns, alive_guids, assist_eff, ignore_entries):
    out = []
    hp = _spawn_xyz(hostile)
    for s in spawns:
        if int(s['guid']) == int(hostile['guid']) or int(s['guid']) not in alive_guids:
            continue
        if not is_hostile(s, ignore_entries):
            continue
        d = _dist(hp, _spawn_xyz(s))
        if d <= assist_eff:
            out.append((s, d))
    return out


def stand_point_for(steps, key):
    """Where a stand-pull row's stand is. The live rule (runtime StandPullStand) takes the plain `move`
    immediately before the flagged row in the same leg; when there is no such row, the flagged row's own point
    is the stand (the plan-scout spec form). None when the row is not a stand-pull row."""
    leg, seq = key
    row = steps[key]
    if row.get('kind') not in ('pull', 'boss') or not (int(row.get('flags') or 0) & FLAG_STAND_PULL):
        return None
    prev = steps.get((leg, seq - 1))
    if prev is not None and prev.get('kind') == 'move':
        return (float(prev['x']), float(prev['y']), float(prev['z']))
    return (float(row['x']), float(row['y']), float(row['z']))


def _same_storey(a, b, storey_yd):
    return abs(a[2] - b[2]) <= storey_yd


def check_c3(plan, steps, units, spawns, dead_before, step_index, t, ignore_entries):
    findings = []
    aggro = t['aggro_yd']
    spread = t['spread_yd']
    hit_limit = aggro + spread
    warn_limit = aggro + t['assist_eff']
    console = t.get('console')
    eye_z = t['eye_z']
    by_step_units = collections.defaultdict(list)
    for u in units:
        by_step_units[(int(u['leg']), int(u['seq']))].append(u)
    for key in sorted(steps):
        row = steps[key]
        if not row_allowed(row, t['faction']):
            continue
        kind = row.get('kind')
        flags = int(row.get('flags') or 0)
        is_stand = kind in ('pull', 'boss') and (flags & FLAG_STAND_PULL)
        if kind not in STAND_POINT_KINDS and not is_stand:
            continue
        point = stand_point_for(steps, key) if is_stand else (float(row['x']), float(row['y']), float(row['z']))
        alive = set(int(s['guid']) for s in spawns if int(s['guid']) not in dead_before.get(key, frozenset()))
        alive_hostiles = [s for s in spawns if int(s['guid']) in alive and is_hostile(s, ignore_entries)]
        us = _fmt_units(by_step_units.get(key, []))
        for h in alive_hostiles:
            hp = _spawn_xyz(h)
            if not _same_storey(point, hp, t['storey_yd']) and console is not None:
                sight = console.los((point[0], point[1], point[2] + eye_z),
                                    (hp[0], hp[1], hp[2] + eye_z))
                if sight and not sight.get('reason') and sight.get('los') == '0':
                    continue
            d = _dist(point, hp)
            if d <= hit_limit:
                sev = 'hit'
                margin = hit_limit - d
            elif d <= warn_limit:
                sev = 'warn'
                margin = warn_limit - d
            else:
                continue
            if h.get('pooled'):
                sev = 'pooled'
            ring = _assist_ring(h, spawns, alive, t['assist_eff'], ignore_entries)
            ring_txt = ';'.join(f"{s['guid']}:{s['entry']}@{rd:.1f}" for s, rd in ring) or 'none'
            detail = (f"{'stand' if is_stand else kind} at ({point[0]:.1f},{point[1]:.1f},{point[2]:.1f}) "
                      f"hostile {h['guid']}:{h['entry']} d={d:.1f} limit={hit_limit if sev != 'warn' else warn_limit:.1f} "
                      f"ring=[{ring_txt}]")
            sp_items = [(h, d)] + ring
            findings.append(Finding(plan, key[0], key[1], step_index[key], kind, 'C3', sev,
                                    d, abs(point[2] - float(h['z'])), detail, us,
                                    _fmt_spawns(sp_items), margin))
    return findings


# ------------------------------------------------------------------------------------------------------------- C4

def _densify_nodes(nodes, spacing=2.0):
    """Dense closed loop from [(node, x, y, z)]; returns [(x, y, z, node_id)]."""
    if not nodes:
        return []
    if len(nodes) == 1:
        n = nodes[0]
        return [(n[1], n[2], n[3], n[0])]
    segs = []
    for i in range(len(nodes)):
        a = nodes[i]
        b = nodes[(i + 1) % len(nodes)]
        segs.append((a, b))
    out = []
    for a, b in segs:
        ax, ay, az = a[1], a[2], a[3]
        bx, by, bz = b[1], b[2], b[3]
        length = _dist((ax, ay, az), (bx, by, bz))
        steps = max(1, int(math.ceil(length / spacing)))
        for k in range(steps + 1):
            u = k / steps
            out.append((ax + (bx - ax) * u, ay + (by - ay) * u, az + (bz - az) * u, a[0]))
    return out


def _point_seg_dist(p, a, b):
    dx, dy, dz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
    len2 = dx * dx + dy * dy + dz * dz
    if len2 <= 0:
        return _dist(p, a)
    t = ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy + (p[2] - a[2]) * dz) / len2
    t = max(0.0, min(1.0, t))
    return _dist(p, (a[0] + t * dx, a[1] + t * dy, a[2] + t * dz))


def _move_segments(order, steps):
    """{(leg, seq): (a, b, prev_key)} for move rows, segment from the previous row in the same leg."""
    prev_in_leg = {}
    out = {}
    for key in order:
        row = steps[key]
        leg, seq = key
        kind = row.get('kind')
        here = (float(row['x']), float(row['y']), float(row['z']))
        if kind in MOVE_KINDS and leg in prev_in_leg:
            prev = prev_in_leg[leg]
            if _dist(prev, here) > 0.5:
                out[key] = (prev, here)
        if kind in MOVE_KINDS or kind in STAND_POINT_KINDS:
            prev_in_leg[leg] = here
        elif kind in ('pull', 'boss'):
            prev_in_leg[leg] = here
    return out


def check_c4(plan, steps, units, spawns, paths, formations, dead_before, kill_step,
             step_index, order, t, ignore_entries):
    findings = []
    limit = t['aggro_yd'] + t['spread_yd']
    spawn_by_guid = {int(s['guid']): s for s in spawns}
    # formation groups
    adj = collections.defaultdict(set)
    for leader, member, group_ai in formations:
        if group_ai and group_ai != 3:
            continue
        adj[leader].add(member)
        adj[member].add(leader)
    def comp(guid):
        out = {guid}
        q = [guid]
        while q:
            x = q.pop()
            for y in adj.get(x, ()):
                if y not in out:
                    out.add(y)
                    q.append(y)
        return out

    lanes = []  # dict(kind, path, spawns, dense/spawn/radius, primary_guid)
    seen_lane = set()
    for s in spawns:
        guid = int(s['guid'])
        pid = int(s.get('path') or 0)
        is_path_patroller = pid in paths and (s.get('path') or 0)
        is_move_patroller = int(s.get('move') or 0) == 2 and pid in paths
        if is_path_patroller or is_move_patroller:
            if (pid, guid) in seen_lane:
                continue
            seen_lane.add((pid, guid))
            members = [guid]
            for other in comp(guid):
                if other != guid and other in spawn_by_guid:
                    os_ = spawn_by_guid[other]
                    if not int(os_.get('path') or 0) and int(os_.get('move') or 0) != 2:
                        members.append(other)
            lanes.append(dict(kind='path', path=pid, dense=_densify_nodes(paths.get(pid, [])),
                              spawns=[spawn_by_guid[g] for g in members if g in spawn_by_guid],
                              primary_guid=guid))
    for s in spawns:
        wander = float(s.get('wander') or 0.0)
        guid = int(s['guid'])
        pid = int(s.get('path') or 0)
        if wander > 0 and not (pid in paths and (s.get('path') or 0)) and int(s.get('move') or 0) != 2:
            lanes.append(dict(kind='circle', path=0, spawn=s, radius=wander,
                              spawns=[s], primary_guid=guid))

    if not lanes:
        return findings

    def target_for(key):
        row = steps[key]
        kind = row.get('kind')
        flags = int(row.get('flags') or 0)
        is_stand = kind in ('pull', 'boss') and (flags & FLAG_STAND_PULL)
        here = (float(row['x']), float(row['y']), float(row['z']))
        if is_stand:
            return ('point', stand_point_for(steps, key), 'stand point')
        if kind in STAND_POINT_KINDS:
            return ('point', here, f"{kind} point")
        if key in move_segments:
            a, b = move_segments[key]
            return ('segment', (a, b), f"move segment from ({a[0]:.1f},{a[1]:.1f},{a[2]:.1f}) to ({b[0]:.1f},{b[1]:.1f},{b[2]:.1f})")
        return None

    move_segments = _move_segments(order, steps)
    by_step_units = collections.defaultdict(list)
    for u in units:
        by_step_units[(int(u['leg']), int(u['seq']))].append(u)

    for lane in lanes:
        primary = int(lane['primary_guid'])
        kill_info = kill_step.get(primary)
        kill_idx = kill_info[1] if kill_info else None
        kill_txt = f"{kill_info[0][0]}:{kill_info[0][1]}" if kill_info else 'never'
        is_pooled = any(sp.get('pooled') for sp in lane['spawns'])
        for key in order:
            if not row_allowed(steps[key], t['faction']):
                continue
            if kill_idx is not None and step_index[key] >= kill_idx:
                continue
            tgt = target_for(key)
            if tgt is None:
                continue
            tkind, data, tdesc = tgt
            best = None  # (d, dz, node, pass_point)
            if lane['kind'] == 'path':
                for (px, py, pz, node) in lane['dense']:
                    dp = (px, py, pz)
                    if tkind == 'point':
                        d = _dist(dp, data)
                        dz = abs(pz - data[2])
                    else:
                        a, b = data
                        d = _point_seg_dist(dp, a, b)
                        dz = abs(pz - ((a[2] + b[2]) / 2.0))
                    if best is None or d < best[0]:
                        best = (d, dz, node, dp)
            else:
                c = _spawn_xyz(lane['spawn'])
                if tkind == 'point':
                    raw = _dist(c, data)
                    d = max(0.0, raw - lane['radius'])
                    dz = abs(c[2] - data[2])
                else:
                    a, b = data
                    raw = _point_seg_dist(c, a, b)
                    d = max(0.0, raw - lane['radius'])
                    dz = abs(c[2] - (a[2] + b[2]) / 2.0)
                best = (d, dz, 0, c)
            if best is None or best[0] > limit:
                continue
            d, dz, node, pass_pt = best
            detail = (f"{tdesc}; path={lane['path']} node={node} kill_step={kill_txt} "
                      f"patrollers={','.join(str(sp['guid']) for sp in lane['spawns'])}")
            if lane['kind'] == 'circle':
                detail = (f"{tdesc}; wander={lane['spawn']['guid']} radius={lane['radius']:.1f} node=0 "
                          f"kill_step={kill_txt}")
            sp_items = []
            for sp in lane['spawns']:
                if tkind == 'point':
                    sd = _dist(_spawn_xyz(sp), data)
                else:
                    sd = _point_seg_dist(_spawn_xyz(sp), data[0], data[1])
                sp_items.append((sp, sd))
            sev = 'pooled' if is_pooled else 'info'
            findings.append(Finding(plan, key[0], key[1], step_index[key], steps[key].get('kind', ''),
                                    'C4', sev, d, dz, detail, _fmt_units(by_step_units.get(key, [])),
                                    _fmt_spawns(sp_items), max(0.0, limit - d)))
    return findings


# ------------------------------------------------------------------------------------------------------------- C6

def check_c6(plan, steps, units, spawns, formations, dead_before, matched_by_step,
             step_index, t, ignore_entries):
    findings = []
    assist = t['assist_eff']
    spawn_by_guid = {int(s['guid']): s for s in spawns}
    by_step_units = collections.defaultdict(list)
    for u in units:
        by_step_units[(int(u['leg']), int(u['seq']))].append(u)
    match_unit_by_key = {}
    for key, us in by_step_units.items():
        pass
    for key in sorted(steps):
        row = steps[key]
        if row.get('kind') not in ('pull', 'boss') or not row_allowed(row, t['faction']):
            continue
        matched = set(matched_by_step.get(key, set()))
        if not matched:
            continue
        own = _formation_closure(matched, formations)
        own_spawns = [spawn_by_guid[g] for g in own if g in spawn_by_guid]
        if not own_spawns:
            continue
        dead = dead_before.get(key, frozenset())
        for s in spawns:
            sg = int(s['guid'])
            if sg in own or sg in dead:
                continue
            if not is_hostile(s, ignore_entries):
                continue
            best = None
            for o in own_spawns:
                d = _dist(_spawn_xyz(o), _spawn_xyz(s))
                if best is None or d < best[0]:
                    best = (d, o)
            if best is None or best[0] > assist:
                continue
            d, o = best
            sev = 'pooled' if (s.get('pooled') or o.get('pooled')) else 'hit'
            us = _fmt_units([u for u in by_step_units.get(key, [])
                             if int(u['entry']) == int(o['entry'])])
            detail = (f"pull target {o['guid']}:{o['entry']} within assist={assist:.1f} of uncleared "
                      f"{s['guid']}:{s['entry']} at {d:.1f} yd")
            sp_items = [(o, 0.0), (s, d)]
            findings.append(Finding(plan, key[0], key[1], step_index[key], row.get('kind', ''), 'C6',
                                    sev, d, abs(float(o['z']) - float(s['z'])), detail, us,
                                    _fmt_spawns(sp_items), max(0.0, assist - d)))
    return findings


# ------------------------------------------------------------------------------------------------------------- C12

# (map, boss entry): groups released after the fight, with approximate home positions and no spawn IDs.
FIGHT_SUMMONS = {
    (329, 10439): (dict(entry=10394, name='Black Guard Sentry', x=4033.0, y=-3396.0, z=116.6),),
}


def check_c12(plan, map_id, steps, spawns, formations, dead_before, kill_step, matched_by_step, step_index,
              order, t, ignore_entries):
    if not any(row.get('kind') == 'boss' for row in steps.values()):
        return []
    boss_seats = load_boss_seats()
    findings = []
    later_owners = {}
    hostiles = [s for s in spawns if is_hostile(s, ignore_entries)]
    for key in reversed(order):
        row = steps[key]
        kind = row.get('kind')
        if kind not in ('pull', 'boss') or not row_allowed(row, t['faction']):
            continue
        own = _formation_closure(matched_by_step.get(key, ()), formations)
        later_owners.update(dict.fromkeys(own, key))
        if kind != 'boss':
            continue
        stand = stand_point_for(steps, key)
        point = stand if stand is not None else _spawn_xyz(row)
        tank_name = 'tank stand' if stand is not None else 'tank row point'
        places = [(tank_name, point, t['fight_tank_yd'])]
        encounter = (map_id, int(row.get('entry') or 0))
        for name, seat in boss_seats.get(encounter, ()):
            places.append((name, seat, t['fight_seat_yd']))
        summons = [s for s in FIGHT_SUMMONS.get(encounter, ()) if is_hostile(s, ignore_entries)]
        dead = dead_before[key]
        for s in hostiles + summons:
            guid = int(s['guid']) if 'guid' in s else None
            if guid in dead or guid in own:
                continue
            home = _spawn_xyz(s)
            for name, point, hit in places:
                if not _same_storey(point, home, t['storey_yd']):
                    continue
                distance = _dist(point, home)
                warn = hit + t['fight_warn_yd']
                if distance > warn:
                    continue
                severity = 'hit' if distance < hit else 'warn'
                margin = (hit if severity == 'hit' else warn) - distance
                if s.get('pooled'):
                    severity = 'pooled'
                if guid is None:
                    later = next((k for k in order[step_index[key] + 1:] if steps[k]['kind'] == 'pull'
                                  and row_allowed(steps[k], t['faction']) and s['entry'] in listed_entries(steps[k])
                                  and _dist(home, _spawn_xyz(steps[k])) <= float(steps[k].get('radius') or 0)), None)
                    target = f"{s['name']} entry {s['entry']}"
                    kill_text = 'summoned after this fight'
                    kill_text += f', planned pull at leg {later[0]} seq {later[1]}' if later else ', no later pull found'
                    spawn_text = ''
                else:
                    killed = kill_step.get(guid)
                    # The home assist ring may count this spawn dead here even when a later pull owns it.
                    later = killed[0] if killed and killed[0] > key else later_owners.get(guid)
                    if later:
                        kill_text = f'killed later at leg {later[0]} seq {later[1]}'
                    elif killed and killed[0] == key:
                        if severity != 'pooled':
                            severity = 'info'
                        estimate = 'kill' if t.get('radius_kills') else 'assist'
                        kill_text = f'joins this fight by the {estimate} estimate'
                    else:
                        kill_text = 'never killed later'
                    target = f"spawn {guid} entry {s['entry']}"
                    spawn_text = _fmt_spawns([(s, distance)])
                detail = (f"{name} ({point[0]:.1f},{point[1]:.1f},{point[2]:.1f}) "
                          f"{distance:.1f} yd from {target} ({kill_text})")
                findings.append(Finding(plan, *key, step_index[key], kind, 'C12', severity, distance,
                                        abs(point[2] - home[2]), detail, '', spawn_text, margin))
    return findings


# ------------------------------------------------------------------------------------------------------------- C2 / C5 / C7

def point_rows(steps, order, faction):
    """The point-check rows in plan order: move/rest/hold/portal rows and a stand-pull stand not already a plain move."""
    out = []
    prev_by_leg = {}
    for key in order:
        row = steps[key]
        if not row_allowed(row, faction):
            continue
        kind = row.get('kind')
        flags = int(row.get('flags') or 0)
        is_stand = kind in ('pull', 'boss') and (flags & FLAG_STAND_PULL)
        if kind not in POINT_KINDS and not is_stand:
            continue
        point = (float(row['x']), float(row['y']), float(row['z']))
        if is_stand:
            prev_row = steps.get((key[0], key[1] - 1))
            if prev_row is not None and prev_row.get('kind') == 'move':
                continue  # the stand is that plain move row, checked in its own right
            stand = stand_point_for(steps, key)
            if stand is not None:
                point = stand
        out.append(dict(key=key, row=row, kind=kind, flags=flags, is_stand=is_stand,
                        point=point, prev=prev_by_leg.get(key[0])))
        prev_by_leg[key[0]] = point
    return out


def check_c2(plan, steps, units, spawns, dead_before, step_index, order, t, ignore_entries):
    findings = []
    console = t.get('console')
    by_step_units = collections.defaultdict(list)
    for u in units:
        by_step_units[(int(u['leg']), int(u['seq']))].append(u)
    for item in point_rows(steps, order, t['faction']):
        key = item['key']
        row = item['row']
        kind = item['kind']
        flags = item['flags']
        point = item['point']
        us = _fmt_units(by_step_units.get(key, []))
        dead = dead_before.get(key, frozenset())
        for s in spawns:
            if int(s['guid']) in dead or not is_hostile(s, ignore_entries):
                continue
            d = _dist(point, _spawn_xyz(s))
            if d > t['held_yd']:
                continue
            sev = 'pooled' if s.get('pooled') else 'hit'
            detail = (f"{kind} point at ({point[0]:.1f},{point[1]:.1f},{point[2]:.1f}) "
                      f"held: not-dead hostile {s['guid']}:{s['entry']} at {d:.1f} yd "
                      f"(limit {t['held_yd']:g})")
            findings.append(Finding(plan, key[0], key[1], step_index[key], kind, 'C2', sev,
                                    d, abs(point[2] - float(s['z'])), detail, us,
                                    _fmt_spawns([(s, d)]), max(0.0, t['held_yd'] - d)))
        if console is None:
            continue
        rep = console.probe(point)
        if rep is None or rep.get('reason'):
            reason = rep.get('reason') if rep else 'no-reply'
            findings.append(Finding(plan, key[0], key[1], step_index[key], kind, 'C2', 'unproved', '', '',
                                    f"probe at ({point[0]:.1f},{point[1]:.1f},{point[2]:.1f}) refused: {reason}",
                                    us, '', 0.0))
        else:
            floor = rep.get('floor_z', '')
            if floor == '':
                findings.append(Finding(plan, key[0], key[1], step_index[key], kind, 'C2', 'unproved', '', '',
                                        f"point ({point[0]:.1f},{point[1]:.1f},{point[2]:.1f}): floor unknown",
                                        us, '', 0.0))
            elif floor in ('none', None):
                findings.append(Finding(plan, key[0], key[1], step_index[key], kind, 'C2', 'hit', '', '',
                                        f"point ({point[0]:.1f},{point[1]:.1f},{point[2]:.1f}): no floor",
                                        us, '', t['floor_yd']))
            else:
                dz = abs(parse_float(floor, point[2]) - point[2])
                if dz > t['floor_yd']:
                    findings.append(Finding(plan, key[0], key[1], step_index[key], kind, 'C2', 'hit', dz, dz,
                                            f"point ({point[0]:.1f},{point[1]:.1f},{point[2]:.1f}) floor_z={floor} "
                                            f"(limit {t['floor_yd']:g})", us, '', dz - t['floor_yd']))
            liquid = rep.get('liquid', '')
            if liquid not in ('', 'none') and not (flags & (FLAG_WADE | FLAG_SWIM)):
                findings.append(Finding(plan, key[0], key[1], step_index[key], kind, 'C2', 'hit', '', '',
                                        f"point ({point[0]:.1f},{point[1]:.1f},{point[2]:.1f}) liquid={liquid} "
                                        f"without wade/swim flag", us, '', 0.0))
        if item['prev'] is not None:
            prep = console.probe(item['prev'], point)
            if prep is None or prep.get('reason'):
                reason = prep.get('reason') if prep else 'no-reply'
                findings.append(Finding(plan, key[0], key[1], step_index[key], kind, 'C2', 'unproved', '', '',
                                        f"path to ({point[0]:.1f},{point[1]:.1f},{point[2]:.1f}) refused: {reason}",
                                        us, '', 0.0))
            else:
                pk = prep.get('path', '')
                gap = parse_float(prep.get('end_gap'), 0.0)
                if pk in ('nopath', 'incomplete', 'shortcut') or gap > t['end_gap_yd']:
                    findings.append(Finding(plan, key[0], key[1], step_index[key], kind, 'C2', 'hit', gap, '',
                                            f"path from previous point to ({point[0]:.1f},{point[1]:.1f},{point[2]:.1f}) "
                                            f"path={pk} path_len={prep.get('path_len', '')} end_gap={gap:.1f} "
                                            f"(limit {t['end_gap_yd']:g})", us, '',
                                            max(0.0, gap - t['end_gap_yd'])))
    return findings


def check_c5(plan, steps, units, match_units, spawn_by_guid, step_index, t):
    console = t.get('console')
    if console is None:
        return []
    findings = []
    eye = t['eye_z']
    shot_limit = t['shot_yd'] - 5.0
    dead_zone = t['dead_zone_yd']
    by_step_units = collections.defaultdict(list)
    for u in units:
        by_step_units[(int(u['leg']), int(u['seq']))].append(u)
    spawn_of_unit = {(u['leg'], u['seq'], u['idx']): u['spawn_id'] for u in match_units}
    for key in sorted(steps):
        row = steps[key]
        if row.get('kind') not in ('pull', 'boss'):
            continue
        if not row_allowed(row, t['faction']):
            continue
        if not (int(row.get('flags') or 0) & FLAG_STAND_PULL):
            continue
        stand = stand_point_for(steps, key)
        if stand is None:
            stand = (float(row['x']), float(row['y']), float(row['z']))
        stand_eye = (stand[0], stand[1], stand[2] + eye)
        for u in sorted(by_step_units.get(key, []), key=lambda u: int(u['idx'])):
            point = (float(u['x']), float(u['y']), float(u['z']))
            d = _dist(stand, point)
            us = f"{u['idx']}:{u['entry']}"
            sid = spawn_of_unit.get((u['leg'], u['seq'], u['idx']))
            sp = spawn_by_guid.get(sid) if sid is not None else None
            sp_items = [(sp, d)] if sp is not None else []
            sp_text = _fmt_spawns(sp_items)
            rep = console.los(stand_eye, (point[0], point[1], point[2] + eye))
            if rep is None or rep.get('reason'):
                reason = rep.get('reason') if rep else 'no-reply'
                findings.append(Finding(plan, key[0], key[1], step_index[key], row.get('kind', ''), 'C5',
                                        'unproved', d, abs(point[2] - stand[2]),
                                        f"stand-pull LOS to unit {u['idx']}:{u['entry']} refused: {reason}",
                                        us, sp_text, 0.0))
            elif rep.get('los') == '0':
                findings.append(Finding(plan, key[0], key[1], step_index[key], row.get('kind', ''), 'C5',
                                        'hit', d, abs(point[2] - stand[2]),
                                        f"stand-pull unit {u['idx']}:{u['entry']} has no line of sight from stand "
                                        f"({stand[0]:.1f},{stand[1]:.1f},{stand[2]:.1f}) at {d:.1f} yd",
                                        us, sp_text, 0.0))
            if shot_limit > 0 and d > shot_limit:
                findings.append(Finding(plan, key[0], key[1], step_index[key], row.get('kind', ''), 'C5',
                                        'hit', d, abs(point[2] - stand[2]),
                                        f"stand-pull unit {u['idx']}:{u['entry']} at {d:.1f} yd over shot "
                                        f"{t['shot_yd']:g}-5={shot_limit:g}",
                                        us, sp_text, d - shot_limit))
            if dead_zone > 0:
                lower = dead_zone + 5.0
                if d < lower:
                    findings.append(Finding(plan, key[0], key[1], step_index[key], row.get('kind', ''), 'C5',
                                            'hit', d, abs(point[2] - stand[2]),
                                            f"stand-pull unit {u['idx']}:{u['entry']} at {d:.1f} yd under dead zone "
                                            f"{dead_zone:g}+5={lower:g}", us, sp_text, lower - d))
    return findings


# ------------------------------------------------------------------------------------------------------------- C8 / C9

def _point_seg_dist3(p, a, b):
    """Distance from p to the segment a-b in 3D."""
    ab = [b[i] - a[i] for i in range(3)]
    len2 = sum(c * c for c in ab)
    if len2 <= 1e-9:
        return _dist(p, a)
    u = max(0.0, min(1.0, sum((p[i] - a[i]) * ab[i] for i in range(3)) / len2))
    return _dist(p, tuple(a[i] + u * ab[i] for i in range(3)))


def _live_stand(steps, key):
    """The stand as the run takes it (StandPullStand): the plain move right before the flagged pull in the same leg;
    None when there is none (the flag then acts as off, so RANGE and WALK have nothing to say)."""
    row = steps[key]
    if row.get('kind') not in ('pull', 'boss') or not (int(row.get('flags') or 0) & FLAG_STAND_PULL):
        return None
    prev = steps.get((key[0], key[1] - 1))
    if prev is None or prev.get('kind') != 'move':
        return None
    return (float(prev['x']), float(prev['y']), float(prev['z']))


def _is_patroller(sp):
    return sp is not None and (int(sp.get('path') or 0) != 0 or int(sp.get('move') or 0) == 2)


def check_c8(plan, steps, units, match_units, spawn_by_guid, step_index, t):
    """RANGE: for every stand pull, the distance from the stand (the exact move before it) to EVERY listed unit's home
    (the plan row's own point, and the matched spawn's home when that differs). Over range_hit_yd a hit, over range_warn_yd a warn."""
    findings = []
    hit_yd, warn_yd = t['range_hit_yd'], t['range_warn_yd']
    by_step_units = collections.defaultdict(list)
    for u in units:
        by_step_units[(int(u['leg']), int(u['seq']))].append(u)
    spawn_of_unit = {(u['leg'], u['seq'], u['idx']): u['spawn_id'] for u in match_units}
    for key in sorted(steps):
        row = steps[key]
        stand = _live_stand(steps, key)
        if stand is None or not row_allowed(row, t['faction']):
            continue
        for u in sorted(by_step_units.get(key, []), key=lambda u: int(u['idx'])):
            homes = [('row', (float(u['x']), float(u['y']), float(u['z'])), None)]
            sp = spawn_by_guid.get(spawn_of_unit.get((u['leg'], u['seq'], u['idx'])))
            if _is_patroller(sp):
                continue   # a patroller comes to the stand along its lane: it has no home to measure
            if sp is not None:
                homes.append(('spawn', _spawn_xyz(sp), sp))
            worst = max(homes, key=lambda h: _dist(stand, h[1]))
            d = _dist(stand, worst[1])
            if d <= warn_yd:
                continue
            sev = 'hit' if d > hit_yd else 'warn'
            limit = hit_yd if sev == 'hit' else warn_yd
            detail = (f"stand (seq {key[1] - 1}: {stand[0]:.1f},{stand[1]:.1f},{stand[2]:.1f}) to {worst[0]} home of unit "
                      f"{u['idx']}:{u['entry']} {d:.1f} yd (limit {limit:g})")
            sp_items = [(worst[2], d)] if worst[2] is not None else []
            findings.append(Finding(plan, key[0], key[1], step_index[key], row.get('kind', ''), 'C8', sev,
                                    d, abs(worst[1][2] - stand[2]), detail, f"{u['idx']}:{u['entry']}",
                                    _fmt_spawns(sp_items), limit - d))
    return findings


def check_c9(plan, steps, units, spawns, formations, dead_before, matched_by_step, step_index, order, t, ignore_entries):
    """WALK: the straight walk from the previous point to the stand of a stand pull passes within walk_yd of a living
    hostile that is not this row's (its matched spawns and their formation members are the row's own)."""
    findings = []
    walk = t['walk_yd']
    by_key = {}
    prev_by_leg = {}
    for key in order:
        row = steps[key]
        if not row_allowed(row, t['faction']):
            continue
        kind = row.get('kind')
        flags = int(row.get('flags') or 0)
        if kind not in POINT_KINDS and not (kind in ('pull', 'boss') and flags & FLAG_STAND_PULL):
            continue
        point = (float(row['x']), float(row['y']), float(row['z']))
        if kind == 'rest' and not any(point):
            continue
        if kind in ('pull', 'boss'):
            point = _live_stand(steps, key) or point   # a stand pull is fought from its stand, not from the pack
        by_key[key] = dict(point=point, prev=prev_by_leg.get(key[0]))
        prev_by_leg[key[0]] = point
    for key in sorted(steps):
        row = steps[key]
        if not row_allowed(row, t['faction']):
            continue
        stand = _live_stand(steps, key)
        ent = by_key.get((key[0], key[1] - 1))
        if stand is None or ent is None or ent['prev'] is None:
            continue
        a, b = ent['prev'], stand
        own = set(matched_by_step.get(key, set()))
        own |= _formation_closure(own, formations)
        dead = dead_before.get(key, frozenset())
        for s in spawns:
            guid = int(s['guid'])
            if guid in dead or guid in own or not is_hostile(s, ignore_entries):
                continue
            hp = _spawn_xyz(s)
            d = _point_seg_dist3(hp, a, b)
            if d > walk:
                continue
            sev = 'pooled' if s.get('pooled') else 'hit'
            detail = (f"walk ({a[0]:.1f},{a[1]:.1f},{a[2]:.1f}) -> stand ({b[0]:.1f},{b[1]:.1f},{b[2]:.1f}) passes "
                      f"{d:.1f} yd from living {guid}:{s['entry']} (limit {walk:g}; not this row's)")
            findings.append(Finding(plan, key[0], key[1], step_index[key], row.get('kind', ''), 'C9', sev,
                                    d, abs(hp[2] - stand[2]), detail, '', _fmt_spawns([(s, d)]), d - walk))
    return findings


def check_c7(plan, steps, step_index, order, t):
    findings = []
    console = t.get('console')
    prev = None
    for item in point_rows(steps, order, t['faction']):
        if prev is not None and prev['key'][0] == item['key'][0]:
            a = prev['point']
            b = item['point']
            zgap = abs(b[2] - a[2])
            if zgap > t['floor_gap_yd']:
                key = item['key']
                row = item['row']
                kind = item['kind']
                straight = _dist(a, b)
                base = (f"floor change {prev['key'][0]}:{prev['key'][1]} "
                        f"({a[0]:.1f},{a[1]:.1f},{a[2]:.1f}) -> {key[0]}:{key[1]} "
                        f"({b[0]:.1f},{b[1]:.1f},{b[2]:.1f}) z_gap={zgap:.1f} straight={straight:.1f}")
                if console is None:
                    findings.append(Finding(plan, key[0], key[1], step_index[key], kind, 'C7', 'unproved', '',
                                            zgap, base + ' (no probe: offline)', '', '',
                                            max(0.0, zgap - t['floor_gap_yd'])))
                else:
                    rep = console.probe(a, b)
                    if rep is None or rep.get('reason'):
                        reason = rep.get('reason') if rep else 'no-reply'
                        findings.append(Finding(plan, key[0], key[1], step_index[key], kind, 'C7', 'unproved', '',
                                                zgap, base + f" (probe refused: {reason})", '', '',
                                                max(0.0, zgap - t['floor_gap_yd'])))
                    else:
                        pk = rep.get('path', '')
                        plen = parse_float(rep.get('path_len'), 0.0)
                        gap = parse_float(rep.get('end_gap'), 0.0)
                        over = straight > 0 and plen > t['detour_x'] * straight
                        if pk in ('nopath', 'incomplete', 'shortcut') or over:
                            margin = max(0.0, plen - t['detour_x'] * straight) if straight > 0 else max(0.0, gap)
                            detail = (f"{base} path={pk} path_len={plen:.1f} end_gap={gap:.1f} "
                                      f"detour_x={t['detour_x']:g}")
                            findings.append(Finding(plan, key[0], key[1], step_index[key], kind, 'C7', 'hit',
                                                    plen, zgap, detail, '', '', margin))
        prev = item
    return findings


# ------------------------------------------------------------------------------------------------------------- C10

NO_MOVEMENT = 'no movement data: C10 is not reliable, see --movement'


def has_movement(movement):
    """Whether any movement data was read: without it C10 has no formations, wander distances or speeds."""
    return any((movement or {}).values())


def read_movement_tsv(path):
    """The movement file export_movement writes: what the committed spawn and path lists do not carry."""
    m = dict(formations=[], wander={}, speeds={}, paths={}, delays={})
    if not path:
        return m
    try:
        f = open(path, encoding='utf-8')
    except OSError:
        raise SystemExit(f'cannot read movement file: {os.path.basename(path)}')
    with f:
        for line in f:
            c = line.rstrip('\n').split('\t')
            if c[0] == 'F' and len(c) >= 4:
                m['formations'].append((parse_int(c[1]), parse_int(c[2]), parse_int(c[3])))
            elif c[0] == 'W' and len(c) >= 3:
                m['wander'][parse_int(c[1])] = parse_float(c[2])
            elif c[0] == 'S' and len(c) >= 4:
                m['speeds'][parse_int(c[1])] = (parse_float(c[2], 1.0), parse_float(c[3], 8.0 / RUN_YPS))
            elif c[0] == 'P' and len(c) >= 5:
                m['paths'][parse_int(c[1])] = (parse_int(c[2]), parse_int(c[3]), parse_float(c[4]))
            elif c[0] == 'D' and len(c) >= 4:
                m['delays'].setdefault(parse_int(c[1]), {})[parse_int(c[2])] = parse_int(c[3])
    return m


def export_movement(command, maps, path_ids, out):
    """Write the movement file from a world DB (SELECT only). `command` is the box's mysql command and world db."""
    map_list = ','.join(str(int(x)) for x in sorted(set(maps)))
    path_list = ','.join(str(int(x)) for x in sorted(set(path_ids))) or '0'
    queries = (
        ('F', 'SELECT /*F*/ f.leaderGUID, f.memberGUID, f.groupAI FROM `creature_formations` f '
              f'JOIN `creature` c ON c.guid = f.memberGUID WHERE c.map IN ({map_list}) ORDER BY 1, 2'),
        ('W', 'SELECT /*W*/ guid, wander_distance FROM `creature` '
              f'WHERE map IN ({map_list}) AND MovementType = 1 AND wander_distance > 0 ORDER BY guid'),
        ('S', 'SELECT /*S*/ entry, speed_walk, speed_run FROM `creature_template` '
              f'WHERE entry IN (SELECT id FROM `creature` WHERE map IN ({map_list})) ORDER BY entry'),
        ('P', 'SELECT /*P*/ PathId, MoveType, Flags, COALESCE(Velocity, 0) FROM `waypoint_path` '
              f'WHERE PathId IN ({path_list}) ORDER BY PathId'),
        ('D', 'SELECT /*D*/ PathId, NodeId, Delay FROM `waypoint_path_node` '
              f'WHERE PathId IN ({path_list}) AND Delay > 0 ORDER BY PathId, NodeId'),
    )
    lines = ['# creature movement of the plan maps (plan_scout --export-movement; SELECT only). F leader member groupAI;',
             '# W guid wander_distance; S entry speed_walk speed_run; P path MoveType Flags Velocity; D path node delay_ms']
    for tag, query in queries:
        lines += ['\t'.join([tag] + row) for row in _mysql_query(command, query)]
    with open(out, 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')


def _links(formations):
    """{guid: set(guids)} of creatures that fight or walk together."""
    adj = collections.defaultdict(set)
    for leader, member, group_ai in formations:
        if leader != member and group_ai & FORMATION_LINK:
            adj[leader].add(member)
            adj[member].add(leader)
    return adj


def _group(guid, adj):
    out, queue = {guid}, [guid]
    while queue:
        for nxt in adj.get(queue.pop(), ()):
            if nxt not in out:
                out.add(nxt)
                queue.append(nxt)
    return out


class Walks:
    """How each spawn of a map moves: its own waypoint path, its walking leader's, random movement, or not at all."""

    def __init__(self, spawns, paths, formations, movement):
        self.paths = paths
        self.movement = movement
        self.by_guid = {int(s['guid']): s for s in spawns}
        self.leader = {member: leader for leader, member, group_ai in formations
                       if leader != member and group_ai & FORMATION_FOLLOW}

    def wander(self, s):
        return float(self.movement['wander'].get(int(s['guid']), s.get('wander') or 0.0))

    def walker(self, s):
        """('path'|'follow'|'random', the spawn whose movement it is) or (None, None) when it stands."""
        lead = self.by_guid.get(self.leader.get(int(s['guid'])))
        if lead is not None and self._own(lead):
            return 'follow', lead
        return (self._own(s), s) if self._own(s) else (None, None)

    def _own(self, s):
        if int(s.get('move') or 0) == 2 and len(self.paths.get(int(s.get('path') or 0), ())) > 1:
            return 'path'
        if int(s.get('move') or 0) == 1 and self.wander(s) > STILL_WANDER_YD:
            return 'random'
        return None

    def pieces(self, who):
        """One round of a waypoint walker as [(point, yards, node_delay_s)] in 1 yd pieces."""
        pid = int(who.get('path') or 0)
        nodes = self.paths[pid]
        flags = self.movement['paths'].get(pid, (0, 0, 0.0))[1]
        delays = self.movement['delays'].get(pid, {})
        order = list(nodes)
        order += list(reversed(nodes[1:-1])) if flags & 1 else []   # walks back the same way
        out = []
        for i, a in enumerate(order):
            b = order[(i + 1) % len(order)]
            pa, pb = a[1:4], b[1:4]
            if delays.get(a[0]):
                out.append((pa, 0.0, delays[a[0]] / 1000.0))
            length = _dist(pa, pb)
            n = max(1, int(math.ceil(length)))
            for k in range(n):
                u = (k + 0.5) / n
                out.append((tuple(pa[j] + (pb[j] - pa[j]) * u for j in range(3)), length / n, 0.0))
        return out

    def speed(self, who):
        """yd/s of its path, or None when the movement file has no speed for it."""
        move_type, _flags, velocity = self.movement['paths'].get(int(who.get('path') or 0), (0, 0, 0.0))
        if velocity > 0:
            return velocity
        rates = self.movement['speeds'].get(int(who['entry']))
        if rates is None:
            return None
        yps = RUN_YPS * rates[1] if move_type == 1 else WALK_YPS * rates[0]
        return yps if yps > 0 else None


def _longest(times, flags):
    """The longest unbroken stretch of a closed loop whose pieces are flagged."""
    if all(flags):
        return sum(times)
    longest = current = 0.0
    for t, flag in zip(times + times, flags + flags):      # twice round: a stretch may run over the loop's start
        current = current + t if flag else 0.0
        longest = max(longest, current)
    return longest


def _round_times(pieces, speed, centre, radius, see):
    """Seconds per round, longest stretch outside the radius, and longest stretch in the patrol wait band."""
    if speed is None:
        return None, None, None
    times = [yards / speed + delay for _point, yards, delay in pieces]
    dists = [_dist(point, centre) for point, _yards, _delay in pieces]
    # The default patrol wait treats walkers in the pack-clear band as remaining pack members.
    patrol = []
    for ((x, y, z), _yards, _delay), dist in zip(pieces, dists):
        near = math.hypot(x - centre[0], y - centre[1]) <= radius + PACK_CLEAR_MARGIN_YD
        same_floor = abs(z - centre[2]) <= PACK_RESIDUE_Z_YD
        patrol.append(radius < dist <= radius + see and not (near and same_floor))
    return sum(times), _longest(times, [d > radius for d in dists]), _longest(times, patrol)


def wander_hits(plan, steps, units, match_units, spawns, paths, formations, movement, faction='horde',
                ignore_entries=frozenset()):
    """Every (pull row, far walker spawn) pair; dicts, in step order."""
    movement = movement or read_movement_tsv('')
    formations = sorted(set(formations) | set(movement['formations']))
    walks = Walks(spawns, paths, formations, movement)
    adj = _links(formations)
    by_entry = collections.defaultdict(list)
    for s in spawns:
        by_entry[int(s['entry'])].append(s)
    matched = collections.defaultdict(set)
    unit_entries = collections.defaultdict(set)
    for u in match_units:
        unit_entries[(u['leg'], u['seq'])].add(u['entry'])
        if u['result'] != 'missing' and u['spawn_id'] is not None:
            matched[(u['leg'], u['seq'])].add(u['spawn_id'])

    dead, hits = set(), []
    for index, key in enumerate(sorted(steps)):
        row = steps[key]
        kind = row.get('kind')
        if kind not in ('pull', 'boss') or not row_allowed(row, faction):
            continue
        centre = (float(row['x']), float(row['y']), float(row['z']))
        radius = float(row.get('radius') or 0.0)
        see = STAND_PATROL_SEE_YD if int(row.get('flags') or 0) & FLAG_STAND_PULL else PATROL_SEE_YD
        entries = listed_entries(row)
        entries.add(int(row.get('entry') or 0))
        entries.discard(0)
        named = {g: 'unit' for g in matched.get(key, ()) if g not in dead}
        home_bound = set()
        # an entry with unit rows is bound to their spawns; an entry without is any spawn the run reads at this row
        for entry in sorted(entries - unit_entries.get(key, set())):
            for s in by_entry.get(entry, ()):
                g = int(s['guid'])
                if g in dead or g in named or not is_hostile(s, ignore_entries):
                    continue
                if _dist(_spawn_xyz(s), centre) <= radius + SPAWN_OWN_TOL_YD:
                    named[g] = 'spawn'
                    home_bound.add(g)
                    continue
                how, who = walks.walker(s)
                if how in ('path', 'follow') and int(who.get('move') or 0) == 2 and \
                        min(_dist(p, centre) for p, _y, _d in walks.pieces(who)) <= radius + see:
                    named[g] = 'entry'
        if kind == 'pull':
            hits += _row_hits(plan, key, index, row, named, walks, adj, centre, radius, see)
        for g in set(matched.get(key, ())) | home_bound:
            dead |= _group(g, adj)
    return hits


def _row_hits(plan, key, index, row, named, walks, adj, centre, radius, see):
    movers, still = {}, []
    for g in sorted(named):
        how, who = walks.walker(walks.by_guid[g])
        if how is None:
            still.append(g)
        else:
            movers[g] = (how, who)
    if not still or not movers:
        return []
    mid = tuple(sum(_spawn_xyz(walks.by_guid[g])[i] for g in still) / len(still) for i in range(3))
    wait_s = parse_int(row.get('patrol_wait_s'), 0) or None
    out, pausable = [], False
    for g, (how, who) in sorted(movers.items()):
        spawn = walks.by_guid[g]
        pooled = spawn.get('pooled') or who.get('pooled')
        round_s = away_s = read_s = None
        can_pause = _dist(_spawn_xyz(spawn), centre) <= radius + SPAWN_OWN_TOL_YD      # spawned in the radius
        if int(who.get('move') or 0) == 2:
            pieces = walks.pieces(who)
            points = [p for p, _y, _d in pieces] + [n[1:4] for n in walks.paths[int(who['path'])]]
            far_row = max(_dist(p, centre) for p in points)
            far_mid = max(_dist(p, mid) for p in points)
            round_s, away_s, read_s = _round_times(pieces, walks.speed(who), centre, radius,
                                                   SPAWN_PATROL_SEE_YD if can_pause else see)
        else:
            stray = walks.wander(who)
            far_row = _dist(_spawn_xyz(who), centre) + stray
            far_mid = _dist(_spawn_xyz(who), mid) + stray
        if far_row <= radius or not (far_mid > WANDER_PACK_YD or far_row > radius + WANDER_EDGE_YD):
            continue
        formation = bool(_group(g, adj) & set(still))
        pausable = pausable or (can_pause and not formation and not pooled)
        out.append(dict(plan=plan, leg=key[0], seq=key[1], step=index, entry=int(spawn['entry']), guid=g, how=how,
                        named=named[g], severity='pooled' if pooled else 'info' if formation else 'warn',
                        far_mid=far_mid, far_row=far_row, radius=radius,
                        round_s=round_s, away_s=away_s, read_s=read_s, wait_s=wait_s, formation=formation, still=len(still),
                        stand=bool(int(row.get('flags') or 0) & FLAG_STAND_PULL),
                        z_gap=abs(_spawn_xyz(spawn)[2] - centre[2])))
    # The step has one patrol wait. Add the fixed walkers' stretches; a stretch of unknown length can exhaust that wait.
    reads = [h['read_s'] for h in out if h['severity'] == 'warn']
    total = None if None in reads else sum(reads)
    for h in out:
        h['row_read_s'] = total
        if pausable and h['severity'] == 'warn' and (total is None or total > (wait_s or PATROL_WAIT_S)):
            h['severity'] = 'hit'
    return out


def _secs(value):
    return 'unknown' if value is None else f'{value:.0f}s'


def check_c10(plan, steps, units, match_units, spawns, paths, formations, t, ignore_entries):
    findings = []
    for h in wander_hits(plan, steps, units, match_units, spawns, paths, formations, t.get('movement'),
                         t['faction'], ignore_entries):
        detail = (f"walker {h['guid']}:{h['entry']} ({h['how']}, named={h['named']}) goes {h['far_row']:.1f} yd from the "
                  f"row point (radius {h['radius']:g}), {h['far_mid']:.1f} from the standing pack; "
                  f"round={_secs(h['round_s'])} away={_secs(h['away_s'])} read={_secs(h['read_s'])} "
                  f"row_read={_secs(h['row_read_s'])} "
                  f"patrol_wait={h['wait_s'] or 'none'} "
                  f"formation={'yes' if h['formation'] else 'no'}")
        findings.append(Finding(plan, h['leg'], h['seq'], h['step'], 'pull', 'C10', h['severity'], h['far_row'],
                                h['z_gap'], detail + ('' if has_movement(t.get('movement')) else ' [no movement data]'),
                                f"{h['still']} standing", f"{h['guid']}:{h['entry']}",
                                -h['far_row']))
    return findings


def wander_table(hits):
    """One entry per (plan, row, entry), worst first: hit before warn, rows without a patrol wait first, then the
    most the run can wait on the row (row_read), the longest absence, the farthest."""
    rank = {'hit': 0, 'warn': 1, 'info': 2, 'pooled': 3}

    def order(h):
        return (rank[h['severity']], h['wait_s'] is not None, -(h['row_read_s'] or 0.0), -(h['away_s'] or 0.0),
                -h['far_mid'], h['plan'], h['step'], h['entry'])

    best = {}
    for h in sorted(hits, key=order):
        k = (h['plan'], h['leg'], h['seq'], h['entry'])
        if k not in best:
            best[k] = dict(h, spawns=0)
        best[k]['spawns'] += 1
    return sorted(best.values(), key=order)


def write_wanderers(out, hits, reliable=True):
    table = [dict(h, movement='yes' if reliable else 'none') for h in wander_table(hits)]
    cols = ['plan', 'leg', 'seq', 'step', 'entry', 'guid', 'spawns', 'severity', 'how', 'named', 'far_mid', 'far_row',
            'radius', 'round_s', 'away_s', 'read_s', 'row_read_s', 'wait_s', 'formation', 'stand', 'movement']

    def text(value):
        if value is None:
            return ''
        if isinstance(value, bool):
            return 'yes' if value else 'no'
        return f'{value:.0f}' if isinstance(value, float) else str(value)

    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, 'wanderers.tsv'), 'w', encoding='utf-8') as f:
        f.write('\t'.join(cols) + '\n')
        for h in table:
            f.write('\t'.join(text(h[c]) for c in cols) + '\n')
    L = [] if reliable else [NO_MOVEMENT, '']
    L += ['| # | dungeon | leg/seq | entry (spawns) | from pack / from row (radius) yd | round s | away s |'
         ' row wait s | patrol wait | formation | severity, named by |', '|---|---|---|---|---|---|---|---|---|---|---|']
    for n, h in enumerate(table, 1):
        L.append(f"| {n} | {h['plan']} | {h['leg']}/{h['seq']} | {h['entry']} ({h['spawns']}) | {h['far_mid']:.0f} / "
                 f"{h['far_row']:.0f} ({h['radius']:g}) | {text(h['round_s']) or '?'} | {text(h['away_s']) or '?'} | "
                 f"{text(h['row_read_s']) or '?'} | {h['wait_s'] or 'none'} | {text(h['formation'])} | {h['severity']}, "
                 f"{h['named']}{', stand pull' if h['stand'] else ''}{'' if reliable else ', no movement data'} |")
    with open(os.path.join(out, 'wanderers.md'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(L) + '\n')
    return table


def run_wanderers(args):
    """--wanderers: C10 alone over one plan or every shipped plan."""
    if args.plan and args.dump_plan:
        loaded = [load_plan_dump(args.dump_plan, args.plan)]
    else:
        import test_plan_rows_forever as T
        loaded = [load_plan_migrations(p) for p in ([args.plan] if args.plan else sorted(T.shipped()))]
    movement = read_movement_tsv(args.movement)
    reliable = has_movement(movement)
    if not reliable:
        print(NO_MOVEMENT)
    hits, maps = [], {}
    for plan, map_id, steps, units in loaded:
        if map_id not in maps:
            spawns = read_spawns_tsv(args.tsv, map_id)
            by_entry = collections.defaultdict(list)
            for s in spawns:
                by_entry[s['entry']].append(s)
            maps[map_id] = (spawns, by_entry, read_paths_tsv(args.tsv, map_id), read_formations_tsv(args.tsv, map_id))
        spawns, by_entry, paths, formations = maps[map_id]
        match_units, _tally = match_plan_units(units, by_entry)
        hits += wander_hits(plan, steps, units, match_units, spawns, paths, formations, movement,
                            (args.faction or 'horde').lower())
    table = write_wanderers(args.out, hits, reliable)
    counts = collections.Counter(h['severity'] for h in table)
    print(f"plans {len(loaded)}; rows with a far walker: hit {counts['hit']}, warn {counts['warn']}, "
          f"formation (fine) {counts['info']}, pooled {counts['pooled']}")
    return 0


def run_export_movement(args):
    import test_plan_rows_forever as T
    maps = sorted({m for _path, m in T.shipped().values()})
    path_ids = [pid for mp in maps for pid in read_paths_tsv(args.tsv, mp)]
    export_movement(args.mysql, maps, path_ids, args.export_movement)
    print(f'wrote {args.export_movement}')
    return 0


# ------------------------------------------------------------------------------------------------------------- C11

def units_hold_for(row, entries):
    other_done = FLAG_DONE_DATA | FLAG_DONE_OBJECT | FLAG_DONE_ATTACKABLE | FLAG_DEAD_GOSSIP_OK
    return (row.get('kind') == 'hold' and not (int(row.get('flags') or 0) & other_done)
            and entries <= listed_entries(row))


def waits_for_targets(row, entries):
    if row.get('kind') != 'hold':
        return False
    flags = int(row.get('flags') or 0)
    if flags & FLAG_DONE_ATTACKABLE:
        return entries == {int(row.get('entry') or 0)}
    return units_hold_for(row, entries)


def check_c11(plan, steps, units, spawns_by_entry, step_index, order, faction):
    findings = []
    fixed_entries = {entry for entry, spawns in spawns_by_entry.items() if spawns}
    by_step_units = collections.defaultdict(list)
    for u in units:
        by_step_units[(int(u['leg']), int(u['seq']))].append(u)

    previous = {}
    previous_action = {}
    active_order = [key for key in order if row_allowed(steps[key], faction)]
    for key, next_key in zip(active_order, active_order[1:] + [None]):
        row = steps[key]
        kind = row['kind']
        leg, seq = key
        step = step_index[key]
        if kind == 'pull':
            unit_rows = by_step_units.get(key, [])
            unit_entries = {int(u['entry']) for u in unit_rows}
            missing = unit_entries - fixed_entries
            if missing:
                labels = ', '.join(map(str, sorted(missing)))
                detail = f'unit rows for entries {labels} have no fixed spawn to match on this map'
                findings.append(Finding(plan, leg, seq, step, kind, 'C11', 'info', '', '', detail,
                                        _fmt_units(unit_rows), '', 0.0))
            targets = (listed_entries(row) | {int(row.get('entry') or 0)}) - {0}
            unbound = targets - unit_entries - fixed_entries
            if (unbound and previous.get('kind') != 'loot'
                    and not waits_for_targets(previous_action, unbound)
                    and not units_hold_for(steps.get(next_key, {}), unbound)):
                labels = ', '.join(map(str, sorted(unbound)))
                outcome = ('The pull may finish before these targets appear.' if targets & fixed_entries
                           else 'The pull may pass empty without a wait.')
                detail = f'entries {labels} have no fixed spawn or unit rows. {outcome}'
                findings.append(Finding(plan, leg, seq, step, kind, 'C11', 'info', '', '', detail, '', '', 0.0))
        if kind not in MOVE_KINDS + ('rest',):
            previous_action = row
        previous = row
    return findings


def group_c11_findings(findings):
    findings = list(findings)
    by_finding = collections.defaultdict(list)
    for f in findings:
        if f.check == 'C11':
            by_finding[(f.plan, f.detail)].append(f)
    for f in findings:
        if f.check != 'C11':
            yield f
            continue
        group = by_finding.pop((f.plan, f.detail), ())
        if len(group) == 1:
            yield f
        elif group:
            by_leg = collections.defaultdict(list)
            for member in group:
                by_leg[member.leg].append(str(member.seq))
            locations = '; '.join(f"leg {leg} seq {', '.join(seqs)}" for leg, seqs in by_leg.items())
            yield f._replace(detail=f'{f.detail} ({locations})')


# ------------------------------------------------------------------------------------------------------------- C13

def check_c13(plan, steps, match_units, spawns, paths, formations, dead_before, step_index, t):
    bands = {key: (*_spawn_xyz(row), float(row.get('radius') or 0) + PACK_CLEAR_MARGIN_YD)
             for key, row in sorted(steps.items())
             if row.get('kind') in ('pull', 'boss') and row_allowed(row, t['faction'])}
    movement = t.get('movement') or read_movement_tsv('')
    formations = sorted(set(formations) | set(movement['formations']))
    walks = Walks(spawns, paths, formations, movement)
    links = _links(formations)
    by_step = collections.defaultdict(list)
    for u in match_units:
        by_step[u['leg'], u['seq']].append(u)

    def offsets(u, band):
        x, y, z, _ = band
        return math.hypot(u['x'] - x, u['y'] - y), abs(u['z'] - z)

    def inside(u, band):
        distance, height = offsets(u, band)
        return distance <= band[3] and height <= PACK_RESIDUE_Z_YD

    findings = []
    for key, units in by_step.items():
        if key not in bands or steps[key]['kind'] != 'pull':
            continue
        band = bands[key]
        dead = dead_before[key]
        near = {u['spawn_id'] for u in units if u['spawn_id'] is not None
                and u['spawn_id'] not in dead and inside(u, band)}
        outside = []
        for u in units:
            if u['role'] != 'pack' or inside(u, band):
                continue
            distance, height = offsets(u, band)
            guid = u['spawn_id']
            spawn = walks.by_guid.get(guid)
            cover = next((other for other, other_band in bands.items()
                          if other != key and inside(u, other_band)), None)
            reason = ''
            if cover is not None:
                order = 'earlier' if cover < key else 'later'
                reason = f'covered by {order} row at leg {cover[0]} seq {cover[1]}'
                if name := steps[cover].get('comment'):
                    reason += f' ({name})'
            elif guid in dead:
                reason = 'dead before this row in the simulation'
            elif spawn is not None and _group(guid, links) & near:
                reason = 'formation linked to a unit inside the band'
            elif spawn is not None and walks.walker(spawn)[0]:
                reason = 'walker, see C10'
            outside.append((distance, height, u, spawn, reason))
        if not outside:
            continue
        outside.sort(key=lambda item: item[:2], reverse=True)
        labels = [f"entry {u['entry']} {d:.1f} yd flat, {z:.1f} yd vertically" + (f' ({why})' if why else '')
                  for d, z, u, _, why in outside]
        severity = 'hit' if any(not why for _, _, _, _, why in outside) else 'info'
        detail = f"outside the {band[3]:g} yd band from the row point: " + '; '.join(labels)
        spawns_text = _fmt_spawns([(spawn, d) for d, _, _, spawn, _ in outside if spawn is not None])
        distance, height, *_ = outside[0]
        findings.append(Finding(plan, *key, step_index[key], 'pull', 'C13', severity, distance, height,
                                detail, _fmt_units([u for _, _, u, _, _ in outside]), spawns_text, -distance))
    return findings


# ------------------------------------------------------------------------------------------------------------- run

def scout(plan, map_id, steps, units, spawns, paths, formations, thresholds):
    t = dict(thresholds)
    t['assist_eff'] = t['assist_radius'] + t['assist_margin_yd']
    ignore = set(t.get('ignore_entries') or ())
    order = sorted(steps)
    step_index = {k: i for i, k in enumerate(order)}

    by_entry = collections.defaultdict(list)
    for s in spawns:
        if s.get('kind') in (None, '', 'creature'):
            by_entry[int(s['entry'])].append(s)
    spawn_by_guid = {int(s['guid']): s for s in spawns}
    match_units, tally = match_plan_units(units, by_entry)
    findings = []
    findings += check_c1(plan, steps, units, match_units, by_entry, spawn_by_guid, step_index)
    findings += check_c11(plan, steps, units, by_entry, step_index, order, t['faction'])
    dead_before, kill_step, matched_by_step, step_index, order = simulate_plan(
        steps, spawns, formations, match_units, t['assist_eff'], t['faction'],
        radius_kills=bool(t.get('radius_kills')), ignore_entries=ignore)
    findings += check_c2(plan, steps, units, spawns, dead_before, step_index, order, t, ignore)
    findings += check_c3(plan, steps, units, spawns, dead_before, step_index, t, ignore)
    if t.get('c4'):
        findings += check_c4(plan, steps, units, spawns, paths, formations, dead_before, kill_step,
                             step_index, order, t, ignore)
    findings += check_c8(plan, steps, units, match_units, spawn_by_guid, step_index, t)
    findings += check_c10(plan, steps, units, match_units, spawns, paths, formations, t, ignore)
    findings += check_c9(plan, steps, units, spawns, formations, dead_before, matched_by_step, step_index,
                         order, t, ignore)
    findings += check_c5(plan, steps, units, match_units, spawn_by_guid, step_index, t)
    findings += check_c6(plan, steps, units, spawns, formations, dead_before, matched_by_step,
                         step_index, t, ignore)
    findings += check_c12(plan, map_id, steps, spawns, formations, dead_before, kill_step, matched_by_step,
                          step_index, order, t, ignore)
    findings += check_c13(plan, steps, match_units, spawns, paths, formations, dead_before, step_index, t)
    findings += check_c7(plan, steps, step_index, order, t)
    findings.sort(key=lambda f: (CHECK_RANK.get(f.check, len(CHECK_RANK)), f.step, f.check, f.seq, f.severity,
                                 f.value_yd if isinstance(f.value_yd, (int, float)) and f.value_yd != '' else 0))
    t['console_present'] = t.get('console') is not None
    return findings, dict(t, matched=tally['matched'], near=tally['near'], missing=tally['missing'],
                          optional=tally['optional'], step_count=len(steps), match_tally=tally)


def write_tsv(path, findings):
    cols = ['plan', 'leg', 'seq', 'step', 'kind', 'check', 'severity', 'value_yd', 'z_gap_yd',
            'detail', 'units', 'spawns']
    with open(path, 'w', encoding='utf-8') as f:
        f.write('\t'.join(cols) + '\n')
        for x in group_c11_findings(findings):
            val = f'{x.value_yd:.1f}' if isinstance(x.value_yd, (int, float)) and x.value_yd != '' else ''
            zg = f'{x.z_gap_yd:.1f}' if isinstance(x.z_gap_yd, (int, float)) and x.z_gap_yd != '' else ''
            row = [x.plan, str(x.leg), str(x.seq), str(x.step), str(x.kind), x.check, x.severity,
                   val, zg, str(x.detail).replace('\t', ' '), str(x.units), str(x.spawns)]
            f.write('\t'.join(row) + '\n')


def summary_text(plan, findings, steps, thresholds, meta=None):
    reported = list(group_c11_findings(findings))
    by_check = collections.defaultdict(collections.Counter)
    for f in reported:
        by_check[f.check][f.severity] += 1
    console_present = bool(thresholds.get('console_present',
                                          thresholds.get('console') is not None))
    L = [] if has_movement(thresholds.get('movement')) else [NO_MOVEMENT, '']
    L += [f'# Plan scout: {plan}', '']
    if meta:
        L.append(f"map {meta.get('map_id', '')}; steps {meta.get('step_count', 0)}; "
                 f"matched {meta.get('matched', 0)}, near {meta.get('near', 0)}, "
                 f"missing {meta.get('missing', 0)}, optional {meta.get('optional', 0)}; "
                 f"console {'yes' if console_present else 'no'}")
        L.append('')
    L.append('## Findings per check')
    warn_total = 0
    for c in CHECK_RANK:
        sev = by_check.get(c, collections.Counter())
        total = sum(sev.values())
        warn_total += sev.get('warn', 0)
        note = ''
        if not console_present and c == 'C2':
            note = '; mesh skipped: no console (held checked)'
        elif not console_present and c == 'C5':
            note = '; skipped: no console'
        elif not console_present and c == 'C7':
            note = '; paths unproved: no console'
        elif c == 'C12':
            note = '; FIGHT PLACE, a wall may be between the fight place and the hostile'
        elif c == 'C13':
            note = (f'; pack units beyond the row radius plus {PACK_CLEAR_MARGIN_YD:g} yd '
                    f'or {PACK_RESIDUE_Z_YD:g} yd vertically')
        if c == 'C4' and not thresholds.get('c4'):
            L.append('- C4: off (noise; --c4 turns it on)')
            continue
        L.append(f"- {c}: {total} (hit {sev.get('hit', 0)}, info {sev.get('info', 0)}, "
                 f"warn {sev.get('warn', 0)}, unproved {sev.get('unproved', 0)}, "
                 f"pooled {sev.get('pooled', 0)}){note}")
    L.append(f'- warn total: {warn_total}')
    L.append('')
    L.append('## Thresholds')
    L.append(f"- shot_yd {thresholds['shot_yd']:g} (-5 margin = {thresholds['shot_yd'] - 5.0:g}), "
             f"dead_zone_yd {thresholds['dead_zone_yd']:g} (+5 margin), aggro_yd {thresholds['aggro_yd']:g}, "
             f"spread_yd {thresholds['spread_yd']:g}, held_yd {thresholds['held_yd']:g}, "
             f"floor_yd {thresholds['floor_yd']:g}, end_gap_yd {thresholds['end_gap_yd']:g}, "
             f"storey_yd {thresholds['storey_yd']:g}, assist_radius {thresholds['assist_radius']:g} "
             f"(+ {thresholds['assist_margin_yd']:g} margin = {thresholds['assist_radius'] + thresholds['assist_margin_yd']:g}), "
             f"assist_eff {thresholds['assist_eff']:g}, radius_kills {bool(thresholds.get('radius_kills'))}, "
             f"faction {thresholds['faction']}, floor_gap_yd {thresholds['floor_gap_yd']:g}, detour_x {thresholds['detour_x']:g}, "
             f"eye_z {thresholds['eye_z']:g}, character {thresholds.get('character', '') or '(none)'}")
    L.append(f"- fight_tank_yd {thresholds['fight_tank_yd']:g}, fight_seat_yd {thresholds['fight_seat_yd']:g}, "
             f"fight_warn_yd {thresholds['fight_warn_yd']:g} beyond each hit limit")
    L.append('')
    L.append('## 20 findings ranked (C6 and C1 first, then smallest margin)')
    ranked = sorted(reported, key=lambda f: (CHECK_RANK.get(f.check, len(CHECK_RANK)), f.margin, f.step, f.check, f.seq))
    if not ranked:
        L.append('(none)')
    for f in ranked[:20]:
        val = f'{f.value_yd:.1f}' if isinstance(f.value_yd, (int, float)) and f.value_yd != '' else '-'
        L.append(f"- step {f.step} (leg {f.leg} seq {f.seq}) {f.kind} {f.check} {f.severity} "
                 f"value={val} margin={f.margin:.1f}: {f.detail}")
    L.append('')
    L.append('## Step ranges with no finding')
    by_leg = collections.defaultdict(list)
    finding_steps = set(f.step for f in findings)
    order = sorted(steps)
    step_index = {k: i for i, k in enumerate(order)}
    for k in order:
        by_leg[k[0]].append((k[1], step_index[k]))
    any_range = False
    for leg in sorted(by_leg):
        seqs = [seq for seq, i in by_leg[leg] if i not in finding_steps]
        if not seqs:
            continue
        ranges = []
        start = prev = seqs[0]
        for s in seqs[1:]:
            if s == prev + 1:
                prev = s
            else:
                ranges.append((start, prev))
                start = prev = s
        ranges.append((start, prev))
        any_range = True
        txt = ', '.join(f'{a}' if a == b else f'{a}-{b}' for a, b in ranges)
        L.append(f'- leg {leg}: {txt}')
    if not any_range:
        L.append('(none)')
    L.append('')
    return '\n'.join(L)


def thresholds_from_args(args):
    t = dict(DEFAULTS)
    for k in ('range_hit_yd', 'range_warn_yd', 'walk_yd', 'shot_yd', 'aggro_yd', 'spread_yd', 'held_yd', 'floor_yd',
              'end_gap_yd', 'storey_yd', 'floor_gap_yd', 'detour_x', 'eye_z', 'dead_zone_yd',
              'fight_tank_yd', 'fight_seat_yd', 'fight_warn_yd'):
        setattr_value = getattr(args, k, None)
        if setattr_value is not None:
            t[k] = setattr_value
    assist = args.assist_radius
    if assist is None:
        assist = read_conf_assist_radius(args.conf) if args.conf else 10.0
    t['assist_radius'] = float(assist)
    t['assist_margin_yd'] = DEFAULTS['assist_margin_yd']
    t['faction'] = (args.faction or 'horde').lower()
    t['radius_kills'] = bool(args.radius_kills)
    t['c4'] = bool(args.c4)
    t['ignore_entries'] = tuple(int(x) for x in (args.ignore_entries or '').split(',') if x.strip())
    return t


def make_parser():
    ap = argparse.ArgumentParser(
        description='TBF plan scout (checks C1..C13). C11 checks pulls with no fixed spawn.\n'
                    'C12 FIGHT PLACE checks boss rows only and covers only listed scripted summons.\n'
                    'C13 checks pack units outside the default clear band on pull rows.\n'
                    'It is offline, so a wall may be between the fight place and the hostile.',
        epilog=(__doc__ or '').split('Which checks earned', 1)[-1],
        formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--plan', default='', help='the plan name (required, except with --wanderers or --export-movement)')
    ap.add_argument('--movement', default='', help='C10: the movement file (--export-movement)')
    ap.add_argument('--wanderers', action='store_true', help='C10 alone, over every shipped plan or --plan')
    ap.add_argument('--export-movement', default='', help='write the movement file from --mysql (SELECT only)')
    ap.add_argument('--mysql', default='', help='the box normal mysql command and world db (run with -B -N -e)')
    ap.add_argument('--dump-plan', default='', help='offline plan SQL dump (ai_dungeon_step / _unit)')
    ap.add_argument('--tsv', default=DATA, help='directory of spawns/paths/formations-mapN.tsv (offline input)')
    ap.add_argument('--conf', default='', help='worldserver.conf for CreatureFamilyAssistanceRadius')
    ap.add_argument('--console', default='', help='command sending one .tb line (the full line is its last argument)')
    ap.add_argument('--character', default='', help='a GM character or host bot parked on the plan map (for .tb probe / .tb los)')
    ap.add_argument('--query-interval', type=float, default=0.25,
                    help='seconds between console queries (default 0.25, under the 5/s bucket)')
    ap.add_argument('--difficulty', type=int, default=1, help='creature spawnDifficulties filter for --mysql (default 1)')
    ap.add_argument('--out', default='', help='output directory (required, except with --export-movement)')
    ap.add_argument('--assist-radius', type=float, default=None)
    ap.add_argument('--shot-yd', type=float, default=None)
    ap.add_argument('--aggro-yd', type=float, default=None)
    ap.add_argument('--spread-yd', type=float, default=None)
    ap.add_argument('--held-yd', type=float, default=None)
    ap.add_argument('--floor-yd', type=float, default=None)
    ap.add_argument('--end-gap-yd', type=float, default=None)
    ap.add_argument('--storey-yd', type=float, default=None)
    ap.add_argument('--dead-zone-yd', type=float, default=None)
    ap.add_argument('--floor-gap-yd', type=float, default=None)
    ap.add_argument('--detour-x', type=float, default=None)
    ap.add_argument('--eye-z', type=float, default=None)
    ap.add_argument('--radius-kills', action='store_true')
    ap.add_argument('--c4', action='store_true', help='also run C4 patrol lanes (noise: about 22 %% of steps; off by default)')
    ap.add_argument('--range-hit-yd', type=float, default=None, help='C8 RANGE hit above this stand-to-unit distance (28.5)')
    ap.add_argument('--range-warn-yd', type=float, default=None, help='C8 RANGE warn above this distance (27)')
    ap.add_argument('--walk-yd', type=float, default=None, help='C9 WALK distance to a living foreign pack (20)')
    ap.add_argument('--fight-tank-yd', type=float, help='C12 hit below this distance from the tank place (20)')
    ap.add_argument('--fight-seat-yd', type=float, help='C12 hit below this distance from a configured seat (15)')
    ap.add_argument('--fight-warn-yd', type=float, help='C12 warning distance beyond either hit limit (8)')
    ap.add_argument('--faction', default='horde', choices=('horde', 'alliance'))
    ap.add_argument('--ignore-entries', default='', help='skip creature entries, separated by commas (4075 skips rats)')
    return ap


def main(argv=None):
    ap = make_parser()
    args = ap.parse_args(argv)
    if args.export_movement:
        if not args.mysql:
            ap.error('--export-movement needs --mysql')
        return run_export_movement(args)
    if not args.out:
        ap.error('the following arguments are required: --out')
    if args.wanderers:
        if args.mysql:
            ap.error('--wanderers reads the committed lists and --movement, not --mysql')
        return run_wanderers(args)
    if not args.plan:
        ap.error('the following arguments are required: --plan')
    thresholds = thresholds_from_args(args)
    thresholds['movement'] = read_movement_tsv(args.movement)
    if args.mysql:
        plan, map_id, steps, units = load_plan_mysql(args.mysql, args.plan)
    elif args.dump_plan:
        plan, map_id, steps, units = load_plan_dump(args.dump_plan, args.plan)
    else:
        plan, map_id, steps, units = load_plan_migrations(args.plan)
    if not map_id:
        raise SystemExit('could not determine the plan map id')
    if args.mysql:
        spawns, paths, formations = load_spawns_mysql(args.mysql, map_id, args.difficulty)
    else:
        spawns = read_spawns_tsv(args.tsv, map_id)
        paths = read_paths_tsv(args.tsv, map_id)
        formations = read_formations_tsv(args.tsv, map_id)
    console = None
    if args.console:
        if not args.character:
            print('mesh checks skipped: --console needs --character', file=sys.stderr)
        else:
            console = Console(args.console, args.character, map_id, interval=args.query_interval)
    thresholds['console'] = console
    thresholds['character'] = args.character
    findings, meta = scout(plan, map_id, steps, units, spawns, paths, formations, thresholds)
    os.makedirs(args.out, exist_ok=True)
    tsv_path = os.path.join(args.out, f'{plan}-scout.tsv')
    txt_path = os.path.join(args.out, f'{plan}-scout.txt')
    write_tsv(tsv_path, findings)
    text = summary_text(plan, findings, steps, meta, meta=dict(
        map_id=map_id, step_count=len(steps), matched=meta['matched'], near=meta['near'],
        missing=meta['missing'], optional=meta['optional']))
    with open(txt_path, 'w', encoding='utf-8') as f:
        f.write(text + '\n')
    print(text)
    print(f'wrote {tsv_path}')
    print(f'wrote {txt_path}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
