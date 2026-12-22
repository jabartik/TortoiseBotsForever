#!/usr/bin/env python3
"""Offline pre-run scout for TBF dungeon plans (phase 1: MySQL / data only).

Checks that need no map data are implemented here:
  C1 one-to-one spawn match parity with TbPlanMatch.h (missing, near, contested);
  C3 rest/stand reach of a not-dead hostile (straight line, no storey skip);
  C4 patrol lanes from waypoint paths, landmarks and formations;
  C6 a pull/boss target within the assist radius of another uncleared pack.

C2, C5 and C7 need the map mesh / line of sight and print `skipped: phase 2`.

Inputs: committed forever/data/plans/{spawns,paths,formations}-mapN.tsv
(`--tsv DIR` overrides the directory), and plan rows from the migrations
(replayed with test_plan_rows_forever.final_plan) or from `--mysql` / `--dump-plan`.

Output per plan: DIR/<plan>-scout.tsv and DIR/<plan>-scout.txt (summary).
Thresholds are flags; assist defaults to CreatureFamilyAssistanceRadius from
`--conf` (10) plus a 0.5 yd margin.

Stdlib Python only; no hosts, accounts or passwords in code or output.
"""
import argparse
import collections
import glob
import math
import os
import re
import shlex
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import plan_rows_forever as P  # noqa: E402

ROOT = os.path.dirname(HERE)  # .../forever
DATA = os.path.join(ROOT, 'data', 'plans')

# TbPlanMatch.h constants
MATCH_YD = 5.0
NEAR_YD = 15.0

# DungeonPlanPolicy.h flags
FLAG_ALLIANCE = 2
FLAG_HORDE = 4
FLAG_STAND_PULL = 8192
FLAG_WADE = 131072
FLAG_SWIM = 524288

# Unit flags from the core (Unit.h)
UNIT_FLAG_IMMUNE_TO_PC = 0x00000100
UNIT_FLAG_NOT_SELECTABLE = 0x02000000

MOVE_KINDS = ('move', 'move_direct', 'move_hop_exact')
STAND_POINT_KINDS = ('rest', 'hold')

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
        for line in f:
            if line.startswith('#') or not line.strip():
                continue
            cols = line.rstrip('\n').split('\t')
            if len(cols) < 8:
                continue
            guid, entry, x, y, z, mt, kind, pid = cols[:8]
            if kind != 'creature':
                continue
            wander = parse_float(cols[8], 0.0) if len(cols) > 8 and cols[8].strip() else 0.0
            spawns.append(dict(guid=parse_int(guid), entry=parse_int(entry), x=parse_float(x),
                               y=parse_float(y), z=parse_float(z), move=parse_int(mt),
                               kind=kind, path=parse_int(pid), wander=wander,
                               npcflag=0, unit_flags=0, pooled=False))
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
        raise SystemExit('mysql query failed (exit %d): %s' % (proc.returncode, proc.stderr.strip()[:300]))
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
    step_rows = q(step_cols, 'ai_dungeon_step', 'leg, seq')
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


def load_plan_migrations(plan):
    """Replay the shipped plan file and every later migration (as test_plan_rows_forever.final_plan does)."""
    import test_plan_rows_forever as T  # lazy: only for the committed SQL replay
    if plan not in T.shipped():
        raise SystemExit(f'unknown plan in shipped migrations: {plan}')
    _path, map_id = T.shipped()[plan]
    rows, units = T.final_plan(plan)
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


def check_c3(plan, steps, units, spawns, dead_before, step_index, t, ignore_entries):
    findings = []
    aggro = t['aggro_yd']
    spread = t['spread_yd']
    hit_limit = aggro + spread
    warn_limit = aggro + t['assist_eff']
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
            d = _dist(point, _spawn_xyz(h))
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
            sev = 'pooled' if is_pooled else 'hit'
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
    dead_before, kill_step, matched_by_step, step_index, order = simulate_plan(
        steps, spawns, formations, match_units, t['assist_eff'], t['faction'],
        radius_kills=bool(t.get('radius_kills')), ignore_entries=ignore)
    findings += check_c3(plan, steps, units, spawns, dead_before, step_index, t, ignore)
    findings += check_c4(plan, steps, units, spawns, paths, formations, dead_before, kill_step,
                         step_index, order, t, ignore)
    findings += check_c6(plan, steps, units, spawns, formations, dead_before, matched_by_step,
                         step_index, t, ignore)
    findings.sort(key=lambda f: (f.step, f.check, f.seq, f.severity, f.value_yd if isinstance(f.value_yd, (int, float)) else 0))
    return findings, dict(t, matched=tally['matched'], near=tally['near'], missing=tally['missing'],
                          optional=tally['optional'], step_count=len(steps), match_tally=tally)


def write_tsv(path, findings):
    cols = ['plan', 'leg', 'seq', 'step', 'kind', 'check', 'severity', 'value_yd', 'z_gap_yd',
            'detail', 'units', 'spawns']
    with open(path, 'w', encoding='utf-8') as f:
        f.write('\t'.join(cols) + '\n')
        for x in findings:
            val = f'{x.value_yd:.1f}' if isinstance(x.value_yd, (int, float)) and x.value_yd != '' else ''
            zg = f'{x.z_gap_yd:.1f}' if isinstance(x.z_gap_yd, (int, float)) and x.z_gap_yd != '' else ''
            row = [x.plan, str(x.leg), str(x.seq), str(x.step), str(x.kind), x.check, x.severity,
                   val, zg, str(x.detail).replace('\t', ' '), str(x.units), str(x.spawns)]
            f.write('\t'.join(row) + '\n')


def summary_text(plan, findings, steps, thresholds, meta=None):
    checks = ['C1', 'C2', 'C3', 'C4', 'C5', 'C6', 'C7']
    counts = collections.Counter(f.check for f in findings)
    L = [f'# Plan scout: {plan}', '']
    if meta:
        L.append(f"map {meta.get('map_id', '')}; steps {meta.get('step_count', 0)}; "
                 f"matched {meta.get('matched', 0)}, near {meta.get('near', 0)}, "
                 f"missing {meta.get('missing', 0)}, optional {meta.get('optional', 0)}")
        L.append('')
    L.append('## Findings per check')
    for c in checks:
        if c in ('C2', 'C5', 'C7'):
            L.append(f'- {c}: skipped: phase 2')
        else:
            L.append(f'- {c}: {counts.get(c, 0)}')
    L.append('')
    L.append('## Thresholds')
    L.append(f"- shot_yd {thresholds['shot_yd']:g}, aggro_yd {thresholds['aggro_yd']:g}, spread_yd {thresholds['spread_yd']:g}, "
             f"held_yd {thresholds['held_yd']:g}, floor_yd {thresholds['floor_yd']:g}, end_gap_yd {thresholds['end_gap_yd']:g}, "
             f"storey_yd {thresholds['storey_yd']:g}, assist_radius {thresholds['assist_radius']:g} "
             f"(+ {thresholds['assist_margin_yd']:g} margin = {thresholds['assist_radius'] + thresholds['assist_margin_yd']:g}), "
             f"assist_eff {thresholds['assist_eff']:g}, radius_kills {bool(thresholds.get('radius_kills'))}, "
             f"faction {thresholds['faction']}, floor_gap_yd {thresholds['floor_gap_yd']:g}, detour_x {thresholds['detour_x']:g}, "
             f"eye_z {thresholds['eye_z']:g}")
    L.append('')
    L.append('## 20 findings with the smallest margin')
    ranked = sorted(findings, key=lambda f: (f.margin, f.step, f.check, f.seq))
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
    for k in ('shot_yd', 'aggro_yd', 'spread_yd', 'held_yd', 'floor_yd', 'end_gap_yd', 'storey_yd',
              'floor_gap_yd', 'detour_x', 'eye_z', 'dead_zone_yd'):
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
    t['ignore_entries'] = tuple(int(x) for x in (args.ignore_entries or '').split(',') if x.strip())
    return t


def make_parser():
    ap = argparse.ArgumentParser(description='TBF plan scout phase 1 (data-only checks C1, C3, C4, C6)')
    ap.add_argument('--plan', required=True)
    ap.add_argument('--mysql', default='', help='the box normal mysql command and world db (run with -B -N -e)')
    ap.add_argument('--dump-plan', default='', help='offline plan SQL dump (ai_dungeon_step / _unit)')
    ap.add_argument('--tsv', default=DATA, help='directory of spawns/paths/formations-mapN.tsv')
    ap.add_argument('--conf', default='', help='worldserver.conf for CreatureFamilyAssistanceRadius')
    ap.add_argument('--console', default='', help='command sending one .tb line (mesh checks skipped in phase 1)')
    ap.add_argument('--out', required=True)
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
    ap.add_argument('--faction', default='horde', choices=('horde', 'alliance'))
    ap.add_argument('--ignore-entries', default='')
    return ap


def main(argv=None):
    ap = make_parser()
    args = ap.parse_args(argv)
    thresholds = thresholds_from_args(args)
    if args.mysql:
        plan, map_id, steps, units = load_plan_mysql(args.mysql, args.plan)
    elif args.dump_plan:
        plan, map_id, steps, units = load_plan_dump(args.dump_plan, args.plan)
    else:
        plan, map_id, steps, units = load_plan_migrations(args.plan)
    if not map_id:
        raise SystemExit('could not determine the plan map id')
    spawns = read_spawns_tsv(args.tsv, map_id)
    paths = read_paths_tsv(args.tsv, map_id)
    formations = read_formations_tsv(args.tsv, map_id)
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
