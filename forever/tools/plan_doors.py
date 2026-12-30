#!/usr/bin/env python3
"""Offline door scout for TBF dungeon plans.

For every plan row walk (the run's own straight pieces between consecutive
party points: moves, sneaks, plain pulls and bosses; a stand pull stays put),
crosses the walked line with every shut door (gameobject_template.type 0) of
the plan's map.  A crossing is a HIT unless an earlier row opens it (open /
use_on row for that entry, a Door leg_need row, or a script opener whose
earlier kill row triggers it).  The straight pieces miss a way round a corner;
pass --points FILE with a hop file (leg/seq rows of walked corners) or a trace
of walked `x y z` lines to test the walked route instead.

Per hit the verdict is one of:
  OPENED BY SCRIPT (kill entry and earlier row)
  KEY NEEDED (key item, its lockpicking value, loot-table droppers and whether
              the dropper is killed earlier in the plan)
  NO WAY FOUND (no key, no script opener or plan opener)
  UNSURE (why: e.g. a script trigger not met earlier, or a type-0 object that
          is not a door)

Use --opening-gaps to list only walks whose destination is across a shut door
and whose previous standing point is over 25 yd from the door. Add --start
X Y Z to also check the first step of one plan from a known starting position.

Data inputs:
  plans     the newest plan file and every later migration of --root (default:
            this repository), replayed by its test_plan_rows_forever.final_plan
  doors     --mysql COMMAND (world DB, SELECT only; same shape as
            plan_scout.py) or --doors-tsv FILE from a scratch export
            (--mysql queries gameobject/gameobject_template/
            gameobject_template_addon, loot tables and script-name entries)
  locks     --lock-dbc FILE (Lock.dbc: key item and Lockpicking skill per lock)
  boxes     --display-boxes FILE (display_id, source, six GeoBox floats from
            the client DB2/VMO data); without a box the door is a 6 yd wide
            line across the opening, centered on the spawn, along local Y
  points    --points FILE (repeatable): a hop file in the committed
            <plan>-hops.tsv shape (leg, seq and space-separated x,y,z corners)
            or lines `x y z` from a trace.  Hop rows test those corners in
            place of the row's straight piece; trace lines test the walked
            path against every shut door (the plan's open rows cannot be
            timed against a trace and are only noted).
  scripts   --core DIR (ForeverCore scripts: instance script and map scripts
            are grepped for the door entry or its symbolic name; kill
            triggers are mapped through creature_template.ScriptName)
  item names --item-names FILE (TSV "id<TAB>name" or a 1.12 item_template SQL
            dump); without names the item id is printed

Test: forever/tools/test_plan_doors.py.  Pure python; no hosts or secrets.
"""
import argparse
import collections
import csv
import math
import os
import re
import shlex
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_ROOT = os.path.dirname(os.path.dirname(HERE))
DOOR_HALF_YD = 3.0            # fallback 6 yd wide line when no display box
DOOR_CENTRE_SCAN_YD = 6.0     # kDoorPassYd also covers models whose origin is beside the walk
DOOR_HEIGHT_YD = 3.0          # crossing must be within 3 yd of the door spawn
SAME_FLOOR_YD = 8.0           # a walk between floors is not a straight walk
MOVE_KINDS = ('move', 'move_direct', 'move_hop_exact')
STAND_PULL_FLAG = 8192
DOOR_OPEN_RANGE_YD = 25.0


# ----------------------------------------------------------------------------------------------------------- geometry

def quat_matrix(door):
    """3x3 rotation of the spawn: quaternion when valid, else the Z orientation."""
    x, y, z, w = door.get('q', (0.0, 0.0, 0.0, 1.0))
    n = math.sqrt(x * x + y * y + z * z + w * w)
    ori = float(door.get('orient', 0.0))
    if n < 0.5 or (abs(w) > 0.9999 and abs(ori) > 0.01):
        x = y = 0.0
        z = math.sin(ori / 2.0)
        w = math.cos(ori / 2.0)
        n = 1.0
    x, y, z, w = x / n, y / n, z / n, w / n
    return (1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w),
            2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
            2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y))


def door_line(door, box=None):
    """The door's width line (world xy), from the model box when known else 6 yd across local Y."""
    scale = float(door.get('size') or 1.0)
    if box:
        minx, miny, _minz, maxx, maxy, _maxz = box
        if (maxx - minx) >= (maxy - miny):
            cy = (miny + maxy) / 2.0
            p1, p2 = (minx * scale, cy * scale), (maxx * scale, cy * scale)
        else:
            cx = (minx + maxx) / 2.0
            p1, p2 = (cx * scale, miny * scale), (cx * scale, maxy * scale)
    else:
        p1, p2 = (0.0, -DOOR_HALF_YD), (0.0, DOOR_HALF_YD)
    r = quat_matrix(door)
    x, y, z = door['x'], door['y'], door['z']
    a = (x + r[0] * p1[0] + r[1] * p1[1], y + r[3] * p1[0] + r[4] * p1[1], z)
    b = (x + r[0] * p2[0] + r[1] * p2[1], y + r[3] * p2[0] + r[4] * p2[1], z)
    return a, b


def seg_cross(a, b, c, d):
    """(t, u): walk a->b crosses door line c->d at a+t(b-a)=c+u(d-c), both in 0..1."""
    ax, ay = a[0], a[1]
    bx, by = b[0], b[1]
    cx, cy = c[0], c[1]
    dx, dy = d[0], d[1]
    rx, ry = bx - ax, by - ay
    sx, sy = dx - cx, dy - cy
    den = rx * sy - ry * sx
    if abs(den) < 1e-9:
        return None
    t = ((cx - ax) * sy - (cy - ay) * sx) / den
    u = ((cx - ax) * ry - (cy - ay) * rx) / den
    if -1e-9 <= t <= 1 + 1e-9 and -1e-9 <= u <= 1 + 1e-9:
        return max(0.0, min(1.0, t)), max(0.0, min(1.0, u))
    return None


def centre_cross(a, b, door):
    """Estimate a crossing when the spawn export has no door orientation or box."""
    dx, dy = b[0] - a[0], b[1] - a[1]
    x, y = door['x'] - a[0], door['y'] - a[1]
    span = dx * dx + dy * dy
    t = (x * dx + y * dy) / span
    if 0 < t < 1 and math.hypot(x - t * dx, y - t * dy) <= DOOR_CENTRE_SCAN_YD:
        return t, None
    return None


def opposite_sides(a, b, line):
    c, d = line
    dx, dy = d[0] - c[0], d[1] - c[1]
    side_a = dx * (a[1] - c[1]) - dy * (a[0] - c[0])
    side_b = dx * (b[1] - c[1]) - dy * (b[0] - c[0])
    return side_a * side_b < 0.0


# ----------------------------------------------------------------------------------------------------------- inputs

def parse_int(text, default=0):
    try:
        return int(float(text))
    except (TypeError, ValueError):
        return default


def parse_float(text, default=0.0):
    try:
        return float(text)
    except (TypeError, ValueError):
        return default


def parse_lock_dbc(path):
    """{lock id: dict(key_item, key_items, pick, quick)} from a WotLK-style Lock.dbc."""
    data = open(path, 'rb').read()
    if data[:4] != b'WDBC':
        raise SystemExit(f'not a WDBC file: {path}')
    recs, fields, recsize, _strsize = struct.unpack('<IIII', data[4:20])
    if fields < 25:
        raise SystemExit(f'unexpected Lock.dbc field count {fields}')
    out = {}
    for i in range(recs):
        rec = struct.unpack('<%di' % fields, data[20 + i * recsize:20 + (i + 1) * recsize])
        lid = rec[0]
        types = rec[1:9]
        indices = rec[9:17]
        skills = rec[17:25]
        keys = [indices[j] for j in range(8) if types[j] == 1 and indices[j]]
        picks = [skills[j] for j in range(8) if types[j] == 2 and skills[j]]
        quick = any(types[j] == 2 and not skills[j] and indices[j] for j in range(8))
        out[lid] = dict(key_item=keys[0] if keys else 0, key_items=keys,
                        pick=max(picks) if picks else 0, quick=quick)
    return out


def read_display_boxes(path):
    """{display id: (minx,miny,minz,maxx,maxy,maxz)} from a display-boxes TSV."""
    boxes = {}
    if not path:
        return boxes
    with open(path, encoding='utf-8') as f:
        for line in f:
            if not line.strip() or line.startswith('#') or line.startswith('display_id'):
                continue
            cols = line.rstrip('\n').split('\t')
            if len(cols) < 9 or cols[2] in ('MISSING', 'source'):
                continue
            try:
                boxes[int(cols[0])] = tuple(float(c) for c in cols[3:9])
            except ValueError:
                continue
    return boxes


def read_item_names(path):
    """{item id: name} from a TSV (id<TAB>name) or an item_template SQL dump."""
    names = {}
    if not path:
        return names
    with open(path, encoding='utf-8', errors='replace') as f:
        text = f.read()
    if path.endswith('.sql') or 'item_template' in text[:2000]:
        for m in re.finditer(r"\((\d+),\d+,\d+,'((?:[^'\\]|\\.)*)'", text):
            names[int(m.group(1))] = m.group(2).replace("\\'", "'").replace('\\\\', '\\')
    else:
        for line in text.splitlines():
            if not line.strip() or line.startswith('#'):
                continue
            cols = line.rstrip('\n').split('\t')
            if len(cols) >= 2 and cols[0].isdigit():
                names[int(cols[0])] = cols[1]
    return names


def _mysql_query(command, query):
    args = shlex.split(command) + ['-B', '-N', '-e', query]
    proc = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if proc.returncode != 0:
        raise SystemExit(f'mysql query failed (exit {proc.returncode}): {proc.stderr.strip()[:300]}')
    return [line.split('\t') for line in proc.stdout.splitlines()]


def load_doors_mysql(command, map_ids):
    """Doors/buttons of the plan maps from the world DB (read-only SELECTs)."""
    maps = ','.join(str(int(m)) for m in sorted(set(map_ids)))
    rows = _mysql_query(command,
        "SELECT g.guid,g.map,g.id,g.position_x,g.position_y,g.position_z,g.orientation,"
        "g.rotation0,g.rotation1,g.rotation2,g.rotation3,g.state,COALESCE(g.spawnDifficulties,''),"
        "COALESCE(g.ScriptName,''),t.type,REPLACE(t.name,CHAR(9),' '),t.displayId,t.size,"
        "t.Data0,t.Data1,COALESCE(a.flags,0),COALESCE(t.ScriptName,'') "
        "FROM gameobject g JOIN gameobject_template t ON t.entry=g.id "
        "LEFT JOIN gameobject_template_addon a ON a.entry=t.entry "
        f"WHERE g.map IN ({maps}) AND t.type IN (0,1) ORDER BY g.map,g.guid")
    doors = collections.defaultdict(list)
    for c in rows:
        if len(c) < 22:
            continue
        d = dict(guid=parse_int(c[0]), map=parse_int(c[1]), entry=parse_int(c[2]),
                 x=parse_float(c[3]), y=parse_float(c[4]), z=parse_float(c[5]),
                 orient=parse_float(c[6]),
                 q=(parse_float(c[7]), parse_float(c[8]), parse_float(c[9]), parse_float(c[10])),
                 state=parse_int(c[11]), difficulty=c[12], gscript=c[13], type=parse_int(c[14]),
                 name=c[15], display=parse_int(c[16]), size=parse_float(c[17], 1.0),
                 data0=parse_int(c[18]), lock=parse_int(c[19]), flags=parse_int(c[20]),
                 script=c[21])
        doors[d['map']].append(d)
    return doors


def load_doors_tsv(path):
    """Doors from a scratch TSV with the column order of go_rows.tsv used by the scout."""
    doors = collections.defaultdict(list)
    with open(path, encoding='utf-8') as f:
        for line in f:
            if not line.strip() or line.startswith('#'):
                continue
            c = line.rstrip('\n').split('\t')
            if len(c) < 33 or not c[0].isdigit():
                continue
            d = dict(guid=parse_int(c[0]), map=parse_int(c[1]), entry=parse_int(c[2]),
                     x=parse_float(c[3]), y=parse_float(c[4]), z=parse_float(c[5]),
                     orient=parse_float(c[6]),
                     q=(parse_float(c[7]), parse_float(c[8]), parse_float(c[9]), parse_float(c[10])),
                     state=parse_int(c[11]), difficulty=c[12], gscript=c[15], type=parse_int(c[16]),
                     name=c[17], display=parse_int(c[18]), size=parse_float(c[19], 1.0),
                     data0=parse_int(c[20]), lock=parse_int(c[21]), script=c[31], flags=parse_int(c[32]))
            doors[d['map']].append(d)
    return doors


def load_loot_mysql(command, item_ids):
    """{item id: [{kind, entry, name, chance, quest}]} from creature and gameobject loot tables."""
    if not item_ids:
        return {}
    ids = ','.join(str(int(i)) for i in sorted(set(item_ids)))
    rows = _mysql_query(command,
        "SELECT 'creature',clt.Entry,COALESCE(ct.name,''),clt.Item,clt.Chance,clt.QuestRequired "
        "FROM creature_loot_template clt LEFT JOIN creature_template ct ON ct.entry=clt.Entry "
        f"WHERE clt.Item IN ({ids}) UNION ALL "
        "SELECT 'gameobject',glt.Entry,COALESCE(gt.name,''),glt.Item,glt.Chance,glt.QuestRequired "
        "FROM gameobject_loot_template glt "
        "LEFT JOIN gameobject_template gt ON gt.Data1=glt.Entry AND gt.type=3 "
        f"WHERE glt.Item IN ({ids})")
    out = collections.defaultdict(list)
    for c in rows:
        if len(c) < 6:
            continue
        item = parse_int(c[3])
        out[item].append(dict(kind=c[0], entry=parse_int(c[1]), name=c[2], chance=parse_float(c[4]),
                              quest=parse_int(c[5])))
    return out


def load_script_entries_mysql(command):
    """({ScriptName: [(entry, name, kind)]} for creature_template and gameobject_template)."""
    out = collections.defaultdict(list)
    try:
        rows = _mysql_query(command,
            "SELECT 'creature',entry,COALESCE(name,''),ScriptName FROM creature_template WHERE ScriptName<>'' "
            "UNION ALL SELECT 'gameobject',entry,COALESCE(name,''),ScriptName FROM gameobject_template WHERE ScriptName<>''")
    except SystemExit:
        return out
    for c in rows:
        if len(c) < 4 or not c[3]:
            continue
        out[c[3]].append((parse_int(c[1]), c[2], c[0]))
    return out


def load_leg_needs(root, plan):
    """Door rows of ai_dungeon_leg_need (mode 2) for `plan`, replayed in file order."""
    needs = []
    sql_dir = os.path.join(root, 'forever', 'sql', 'world')
    for path in sorted(os.listdir(sql_dir)) if os.path.isdir(sql_dir) else []:
        if not path.endswith('.sql'):
            continue
        try:
            with open(os.path.join(sql_dir, path), encoding='utf-8', errors='replace') as source:
                text = source.read()
        except OSError:
            continue
        if 'ai_dungeon_leg_need' not in text or plan not in text:
            continue
        if re.search(r"DELETE\s+FROM\s+`ai_dungeon_leg_need`[^;]*['\"]" + re.escape(plan) + r"['\"]", text, re.I | re.S):
            needs = []
        for m in re.finditer(r"INSERT\s+INTO\s+`ai_dungeon_leg_need`(.*?);", text, re.I | re.S):
            stmt = m.group(1)
            if plan not in stmt:
                continue
            vals = _parse_leg_need_stmt(stmt, plan)
            needs.extend(vals)
        for update in re.finditer(r"UPDATE `ai_dungeon_leg_need` SET `how` = CONCAT\(`how`, ' \| doors: ([\d, ]+)'\)"
                                  r"[^;]*`plan` = '([^']+)' AND `leg` = (\d+) AND `item` = (\d+)"
                                  r" AND `object` = (\d+)", text):
            extra, owner, leg, item, obj = update.groups()
            if owner != plan:
                continue
            for need in list(needs):
                if (need['leg'], need['item'], need['object']) == (int(leg), int(item), int(obj)):
                    needs.extend(dict(need, object=int(entry)) for entry in extra.split(','))
    return needs


def _parse_leg_need_stmt(stmt, plan):
    """Rows (dict) of one INSERT INTO ai_dungeon_leg_need statement for `plan`."""
    rows = []
    # (plan, leg, item, mode, pick, object, name, how, comment)
    def add_tuple(vals):
        if len(vals) < 9:
            return
        if str(vals[0]).strip("'\"") != plan:
            return
        leg, item, mode, pick = parse_int(vals[1]), parse_int(vals[2]), parse_int(vals[3]), parse_int(vals[4])
        first = parse_int(vals[5])
        rows.append(dict(plan=plan, leg=leg, item=item, mode=mode, pick=pick, object=first))
        how = str(vals[7]).strip("'\"")
        m = re.search(r'\|\s*doors:\s*([0-9,\s]+)', how)
        if m:
            for extra in m.group(1).split(','):
                extra = extra.strip()
                if extra:
                    rows.append(dict(plan=plan, leg=leg, item=item, mode=mode, pick=pick, object=parse_int(extra)))
    if 'VALUES' in stmt.upper():
        body = stmt.split('VALUES', 1)[1]
        for m in re.finditer(r'\(([^()]*)\)', body):
            vals = [v.strip() for v in _split_sql_tuple(m.group(1))]
            add_tuple(vals)
    elif 'SELECT' in stmt.upper():
        body = stmt.split('SELECT', 1)[1]
        body = re.split(r'\bFROM\b', body, maxsplit=1, flags=re.I)[0]
        vals = [v.strip() for v in _split_sql_tuple(body)]
        add_tuple(vals)
    return rows


def _split_sql_tuple(text):
    out, cur, quote = [], [], None
    i = 0
    while i < len(text):
        ch = text[i]
        if quote:
            if ch == '\\' and i + 1 < len(text):
                cur.append(ch)
                cur.append(text[i + 1])
                i += 2
                continue
            if ch == quote:
                quote = None
            cur.append(ch)
        elif ch in ("'", '"'):
            quote = ch
            cur.append(ch)
        elif ch == ',':
            out.append(''.join(cur).strip())
            cur = []
        else:
            cur.append(ch)
        i += 1
    out.append(''.join(cur).strip())
    return out


# ----------------------------------------------------------------------------------------------------------- core scripts

class CoreScripts:
    """Read-only grep of ForeverCore's classic instance scripts for door openers."""

    def __init__(self, core_dir, script_entries=None):
        self.core = core_dir
        self.script_entries = script_entries or {}
        self._map_dirs = None
        self._cache = {}

    def _index(self):
        if self._map_dirs is not None:
            return
        self._map_dirs = collections.defaultdict(set)
        base = os.path.join(self.core, 'src', 'server', 'scripts', 'Custom', 'Classic', 'instances')
        if not os.path.isdir(base):
            base = os.path.join(self.core, 'src', 'server', 'scripts')
        files = []
        for root, _dirs, names in os.walk(base):
            for n in names:
                if n.endswith(('.cpp', '.h')):
                    files.append(os.path.join(root, n))
        self._files = files
        for p in files:
            try:
                text = open(p, encoding='utf-8', errors='replace').read()
            except OSError:
                continue
            local = {}
            for cm in re.finditer(r'(?:\b(?:MapId|MAP_ID)\s*=\s*(\d+))|(?:#define\s+\w+MAP\w*\s+(\d+))', text):
                val = cm.group(1) or cm.group(2)
                if val:
                    local[cm.group(0)] = int(val)
            consts = {m.group(1): int(m.group(2), 0) for m in re.finditer(r'\b([A-Z][A-Z0-9_]{2,})\s*=\s*(0x[0-9A-Fa-f]+|\d+)\b', text)}
            consts.update({m.group(1): int(m.group(2), 0) for m in re.finditer(r'#define\s+([A-Z][A-Z0-9_]{2,})\s+(0x[0-9A-Fa-f]+|\d+)\b', text)})
            for m in re.finditer(r'InstanceMapScript\s*\([^,]+,\s*(\w+)\s*\)', text):
                tok = m.group(1)
                val = int(tok) if tok.isdigit() else consts.get(tok)
                if val is None:
                    # header constants in the same folder
                    for other in os.listdir(os.path.dirname(p)):
                        if other.endswith(('.h', '.cpp')):
                            ot = open(os.path.join(os.path.dirname(p), other), encoding='utf-8', errors='replace').read()
                            for cm in re.finditer(r'(?:\b' + re.escape(tok) + r'\s*=\s*|#define\s+' + re.escape(tok) + r'\s+)(0x[0-9A-Fa-f]+|\d+)\b', ot):
                                val = int(cm.group(1), 0)
                                break
                            if val is not None:
                                break
                if val is not None:
                    self._map_dirs[int(val)].add(os.path.dirname(p))
            for m in re.finditer(r'\bMapId\s*=\s*(\d+)', text):
                self._map_dirs[int(m.group(1))].add(os.path.dirname(p))

    def files_for_map(self, map_id):
        self._index()
        dirs = self._map_dirs.get(int(map_id), set())
        files = []
        for d in sorted(dirs):
            try:
                names = sorted(os.listdir(d))
            except OSError:
                continue
            files.extend(os.path.join(d, n) for n in names if n.endswith(('.cpp', '.h')))
        return files

    def openers(self, map_id, door_entries):
        """{entry: dict(kind, kills, tokens, raw)} from the map's core scripts."""
        key = (int(map_id), tuple(sorted(set(int(e) for e in door_entries))))
        if key in self._cache:
            return self._cache[key]
        files = self.files_for_map(map_id)
        out = {}
        if not files:
            self._cache[key] = out
            return out
        texts = {}
        for p in files:
            try:
                texts[p] = open(p, encoding='utf-8', errors='replace').read()
            except OSError:
                continue
        constants = {}
        for text in texts.values():
            for m in re.finditer(r'\b([A-Z][A-Z0-9_]{2,})\s*=\s*(0x[0-9A-Fa-f]+|\d+)\b', text):
                try:
                    constants[m.group(1)] = int(m.group(2), 0)
                except ValueError:
                    pass
            for m in re.finditer(r'#define\s+([A-Z][A-Z0-9_]{2,})\s+(0x[0-9A-Fa-f]+|\d+)\b', text):
                constants[m.group(1)] = int(m.group(2), 0)
        # enum aliases (NAME = OTHERNAME)
        for _ in range(4):
            for text in texts.values():
                for m in re.finditer(r'\b([A-Z][A-Z0-9_]{2,})\s*=\s*([A-Z][A-Z0-9_]{2,})\b', text):
                    if m.group(1) not in constants and m.group(2) in constants:
                        constants[m.group(1)] = constants[m.group(2)]
        by_value = collections.defaultdict(set)
        for name, val in constants.items():
            by_value[val].add(name)
        triggers = collections.defaultdict(list)   # trigger token -> [(entry, name, source)]

        def add_trigger(tok, entry, name, source, kind='creature'):
            if not tok or not entry:
                return
            item = (int(entry), name or '', source, kind)
            if item not in triggers[tok]:
                triggers[tok].append(item)

        # ClassicDungeonBossEntry tables: { ENC_TOKEN, creature entry } (the DungeonEncounterData arrays hold
        # DB2 encounter ids, not creature entries, and are intentionally not read here)
        for text in texts.values():
            for arr in re.finditer(r'ClassicDungeonBossEntry\s+\w+\s*\[\s*\]\s*=\s*\{(.*?)\};', text, re.S):
                for line in arr.group(1).splitlines():
                    m = re.search(r'\{\s*([A-Z][A-Z0-9_]+)\s*,\s*(\d+)\s*\}', line)
                    if not m:
                        continue
                    cm = re.search(r'//\s*(.+)$', line)
                    add_trigger(m.group(1), int(m.group(2)), cm.group(1).strip() if cm else '', 'CoreDungeonBossEntry', 'creature')
        enc_index_type = {}
        for text in texts.values():
            for m in re.finditer(r'case\s+(\w+):(?:(?!case\s+\w+\s*:).){0,220}?SetEnc\s*\(\s*(\d+)\s*,', text, re.S):
                enc_index_type[int(m.group(2))] = m.group(1)
        # registered AI classes: a SetData / SetBossState DONE inside the class body is a trigger of that class
        def class_bodies(text):
            bodies = {}
            for cm in re.finditer(r'(?:struct|class)\s+(\w+)[^;{]*\{', text):
                depth = 0
                for j in range(cm.end() - 1, len(text)):
                    if text[j] == '{':
                        depth += 1
                    elif text[j] == '}':
                        depth -= 1
                        if depth == 0:
                            bodies[cm.group(1)] = text[cm.end():j]
                            break
            return bodies

        for text in texts.values():
            bodies = class_bodies(text)
            script_classes = re.findall(r'Register(?:Creature|GameObject)AI\s*\(\s*(\w+)\s*\)', text)
            for cls in script_classes:
                body = bodies.get(cls)
                if body is None:
                    continue
                sources = self.script_entries.get(cls, [])
                if not sources:
                    continue
                for m in re.finditer(r'(?:SetData|SetBossState)\s*\(\s*(\w+)\s*,\s*(?:DONE|EncounterState\(DONE\)|EncounterState::DONE)\s*\)', body):
                    for ent, nm, kind in sources:
                        add_trigger(m.group(1), ent, nm, 'script:' + cls, kind)
        # direct OnUnitDeath cases that set an encounter done
        for text in texts.values():
            for fm in re.finditer(r'void\s+OnUnitDeath\s*\([^)]*\)\s*(?:override\s*)?\{', text):
                depth, j = 0, fm.end() - 1
                for j in range(fm.end() - 1, len(text)):
                    if text[j] == '{':
                        depth += 1
                    elif text[j] == '}':
                        depth -= 1
                        if depth == 0:
                            break
                body = text[fm.end():j]
                for cm in re.finditer(r'case\s+(\w+)\s*:', body):
                    npc = constants.get(cm.group(1))
                    block_end = body.find('break;', cm.end())
                    block = body[cm.end():block_end if block_end >= 0 else len(body)]
                    if npc:
                        for sm in re.finditer(r'(?:SetData|SetBossState)\s*\(\s*(\w+)\s*,\s*DONE\s*\)', block):
                            add_trigger(sm.group(1), npc, cm.group(1), 'OnUnitDeath', 'creature')
        # TYPE_X -> NPC_X constants (old scripts driven by creature_ai_scripts)
        for tok in constants:
            if '_TYPE_' in tok:
                suffix = tok.rsplit('_TYPE_', 1)[1]
                cands = [n for n in constants if ('_NPC_' in n or n.startswith('NPC_')) and n.endswith('_' + suffix)]
                for cn in cands:
                    add_trigger(tok, constants[cn], cn, 'NPC constant', 'creature')
        # comments naming the creature_ai_scripts / smart_scripts entry that sets an encounter type DONE
        for text in texts.values():
            for m in re.finditer(r'(TYPE_[A-Z0-9_]+)[^\n]*?(?:creature_ai_scripts|smart_scripts)\s*(\d+)', text):
                add_trigger(m.group(1), int(m.group(2)), '', 'smart_scripts comment', 'creature')

        def resolve(tok):
            """Trigger entries for a condition token, including a unique suffix match."""
            if tok in triggers:
                return list(triggers[tok])
            if tok.isdigit():
                return [(int(tok), '', 'number', 'creature')]
            tail = tok.rsplit('_', 1)[-1]
            if len(tail) >= 4:
                for k, vals in triggers.items():
                    if k.endswith('_' + tail) and len(k) > len(tail):
                        return list(vals)
            return []

        all_entries = [int(e) for e in door_entries]
        opener_words = ('UseDoorOrButton', 'DoUseDoorOrButton', 'SetGoState(GO_STATE_ACTIVE',
                        'DoOpenDoor', 'OpenDoorIfClosed', 'UpdateGoState', 'UpdateBossGate',
                        'UpdateAutomaticBossEntranceDoor', 'EncounterDoorBehavior::OpenWhenDone')
        for entry in all_entries:
            aliases = sorted(by_value.get(entry, set()))
            tokens = set(aliases) | {str(entry)}
            raw, says = [], []
            for p, text in texts.items():
                lines = text.splitlines()
                # GUID variables bound to this door (only inside its own case / entry branch)
                variables = set()
                for i, line in enumerate(lines):
                    if not any(tok in line for tok in tokens):
                        continue
                    if re.search(r'\bcase\s+(?:' + '|'.join(re.escape(t) for t in tokens) + r')\s*:', line):
                        bound = []
                        for j in range(i + 1, min(len(lines), i + 16)):
                            if re.search(r'\bcase\b.*:', lines[j]) or 'break;' in lines[j]:
                                break
                            bound.append(lines[j])
                        for vm in re.finditer(r'\b(m_[A-Za-z0-9_]*GUID|_?[A-Za-z][A-Za-z0-9_]*GUID)\s*=', '\n'.join(bound), re.I):
                            variables.add(vm.group(1))
                    elif 'GetEntry' in line and '==' in line:
                        bound = []
                        saw_brace = False
                        for j in range(i + 1, min(len(lines), i + 8)):
                            nxt = lines[j]
                            if 'break;' in nxt or re.search(r'\bcase\b.*:', nxt):
                                break
                            if bound and ('GetEntry' in nxt or nxt.strip().startswith('if ') or
                                          nxt.strip().startswith('if(')):
                                break
                            if '{' in nxt:
                                saw_brace = True
                            bound.append(nxt)
                            if saw_brace and '}' in nxt:
                                break
                        for vm in re.finditer(r'\b(m_[A-Za-z0-9_]*GUID|_?[A-Za-z][A-Za-z0-9_]*GUID)\s*=', '\n'.join(bound), re.I):
                            variables.add(vm.group(1))
                    pat_var = re.search(r'GameObject\s*\*\s*(\w+)\s*=\s*[^;]*(?:' + '|'.join(map(re.escape, tokens)) + ')', line)
                    if pat_var and pat_var.group(1) not in ('pGo', 'pGob'):
                        variables.add(pat_var.group(1))
                search_tokens = tokens | variables
                pat_line = re.compile(r'(?<![A-Za-z0-9_])(' + '|'.join(re.escape(t) for t in search_tokens) + r')(?![A-Za-z0-9_])')
                # OnUnitDeath function spans (character offsets)
                death_bodies = []
                for fm in re.finditer(r'void\s+OnUnitDeath\s*\([^)]*\)\s*(?:override\s*)?\{', text):
                    depth = 0
                    for j in range(fm.end() - 1, len(text)):
                        if text[j] == '{':
                            depth += 1
                        elif text[j] == '}':
                            depth -= 1
                            if depth == 0:
                                death_bodies.append((fm.start(), j))
                                break
                line_offsets = [0]
                for l in lines:
                    line_offsets.append(line_offsets[-1] + len(l) + 1)
                for i, line in enumerate(lines):
                    if not pat_line.search(line) or line.strip().startswith('//'):
                        continue
                    # same switch/function block around this line
                    bstart = i
                    while bstart > 0 and i - bstart < 16:
                        prev = lines[bstart - 1]
                        if re.search(r'\bcase\b.*:', prev):
                            bstart -= 1
                            break
                        if 'break;' in prev or 'void ' in prev:
                            break
                        bstart -= 1
                    bend = i + 1
                    # if this is a case label, include its block up to break/next case
                    if re.search(r'\bcase\b.*:', line):
                        while bend < len(lines) and bend - i < 25:
                            nxt = lines[bend]
                            if 'break;' in nxt or re.search(r'\bcase\b.*:', nxt):
                                break
                            bend += 1
                    block_lines = lines[bstart:bend]
                    block_text = '\n'.join(block_lines)
                    if not any(w in block_text for w in opener_words):
                        continue
                    # table line with this door + EncounterDoorBehavior
                    found = set()
                    case_is_this_door = bool(re.search(r'\bcase\s+(' + '|'.join(re.escape(t) for t in tokens) + r')\s*:', line))
                    if not (any(w in line for w in opener_words) or case_is_this_door or
                            ('EncounterDoorBehavior' in line and 'OpenWhenDone' in line)):
                        continue
                    if 'EncounterDoorBehavior' in line:
                        tm = re.search(r'\{\s*([^,{}]+),\s*([A-Z][A-Z0-9_]+)\s*,\s*EncounterDoorBehavior', line)
                        if tm and (tm.group(1).strip() in tokens or tm.group(1).strip() in variables):
                            found.add(tm.group(2))
                    direct_use = any(w in line for w in opener_words) and bool(pat_line.search(line))
                    if not found and not direct_use and not case_is_this_door:
                        continue
                    # only calls involving this door contribute
                    call_lines_text = '\n'.join(l for l in block_lines if pat_line.search(l)) + '\n' + line
                    if not found and not any(w in call_lines_text for w in opener_words) and not case_is_this_door:
                        continue
                    raw.append(f'{os.path.basename(p)}:{i + 1}: {line.strip()[:180]}')
                    for tm in re.finditer(r'Get(?:Data|BossState)\s*\(\s*([A-Z][A-Z0-9_]+)\s*\)\s*==\s*DONE', block_text):
                        found.add(tm.group(1))
                    for tm in re.finditer(r'(?:SetData|SetBossState)\s*\(\s*([A-Z][A-Z0-9_]+)\s*,\s*DONE\s*\)', block_text):
                        found.add(tm.group(1))
                    for tm in re.finditer(r'Enc\s*\(\s*(\d+)\s*\)\s*==\s*DONE', block_text):
                        tok = enc_index_type.get(int(tm.group(1)))
                        if tok:
                            found.add(tok)
                    for tm in re.finditer(r'Enc\s*\(\s*([A-Z][A-Z0-9_]+)\s*\)\s*==\s*DONE', block_text):
                        found.add(tm.group(1))
                    for tm in re.finditer(r'(?:UpdateBossGate|UpdateManualDoor|UpdateAutomaticBossEntranceDoor|DoOpenDoor|DoUseDoorOrButton|UseDoorOrButton|OpenDoorIfClosed|UpdateGoState)\s*\(([^;\n]*)', block_text):
                        call = tm.group(1)
                        # this door's own call line (or any opener call when the block is this door's case)
                        if pat_line.search(call) or pat_line.search(tm.group(0)) or case_is_this_door:
                            for cm in re.finditer(r'\b([A-Z][A-Z0-9_]+)\b', call):
                                tok = cm.group(1)
                                if tok in constants or tok.startswith(('TYPE_', 'CLASSIC_BWL_TYPE_', 'CHOT_ENC_', 'CBFD_TYPE_', 'CSFK_TYPE_', 'ULDAMAN_ENCOUNTER_')):
                                    if constants.get(tok) not in all_entries:
                                        found.add(tok)
                    # opening condition directly in block / nearest case token
                    pos = line_offsets[i]
                    in_death = any(a <= pos <= b for a, b in death_bodies)
                    case_m = re.search(r'\bcase\s+([A-Z][A-Z0-9_]+)\s*:', block_text)
                    if case_m:
                        last = case_m.group(1)
                        if in_death:
                            val = constants.get(last)
                            if val is not None and val not in all_entries:
                                found.add(str(val))
                        elif last.startswith(('TYPE_', 'CHOT_ENC_', 'CBFD_TYPE_', 'CSFK_TYPE_', 'CLASSIC_BWL_TYPE_',
                                               'ULDAMAN_ENCOUNTER_')) or (last in constants and not last.startswith('GO_')
                                                                          and not last.endswith('_GUID')):
                            if not (last.startswith('GO_') or last.endswith('_GUID')):
                                found.add(last)
                    for tok in list(found):
                        if tok in constants and constants[tok] in all_entries:
                            found.discard(tok)
                    if found:
                        says.append(dict(file=os.path.basename(p), line=i + 1, text=line.strip()[:180],
                                         tokens=sorted(found)))
            all_tokens = set()
            kills = []
            objects = []
            for s in says:
                all_tokens.update(s['tokens'])
            for tok in sorted(all_tokens):
                for ent, nm, src, kind in resolve(tok):
                    if ent and ent not in all_entries:
                        item = (ent, nm, src if src else tok)
                        target = objects if kind == 'gameobject' else kills
                        if item not in target:
                            target.append(item)
                            raw.append(f'  trigger {tok} -> {kind} {ent} {nm} ({src or tok})')
            if says:
                if kills:
                    out[entry] = dict(kind='kill', kills=sorted(kills), objects=sorted(objects),
                                      tokens=sorted(all_tokens), raw=raw[:8])
                elif objects:
                    out[entry] = dict(kind='object', objects=sorted(objects), tokens=sorted(all_tokens), raw=raw[:8])
                elif all_tokens:
                    out[entry] = dict(kind='event', tokens=sorted(all_tokens), raw=raw[:8])
                else:
                    out[entry] = dict(kind='unknown_script', raw=raw[:8])

        self._cache[key] = out
        return out



# ----------------------------------------------------------------------------------------------------------- evaluation

def earlier_kills(rows, units):
    """{(leg, seq): {entry: (row index 1-based, leg, seq, kind, comment)}} for kills before each row."""
    unit_by_key = collections.defaultdict(list)
    for u in units or ():
        unit_by_key[(parse_int(u.get('leg')), parse_int(u.get('seq')))].append(parse_int(u.get('entry')))
    killed = {}
    out = {}
    for idx, (key, row) in enumerate(rows, 1):
        out[key] = dict(killed)
        if row.get('kind') in ('pull', 'boss'):
            entries = set()
            if parse_int(row.get('entry')):
                entries.add(parse_int(row.get('entry')))
            for e in str(row.get('entries') or '').split(','):
                if e.strip().isdigit():
                    entries.add(int(e.strip()))
            entries.update(unit_by_key.get(key, ()))
            for e in entries:
                if e and e not in killed:
                    killed[e] = (idx, key[0], key[1], row.get('kind'), str(row.get('comment') or '')[:60])
    return out


def verdict_for_hit(hit, door, locks, script_openers, loot, item_names, kills_before, used_objects=()):
    lock = parse_int(door.get('lock'))
    lock_data = locks.get(lock) if locks else None
    key_item = lock_data['key_item'] if lock_data else 0
    pick = lock_data['pick'] if lock_data else 0
    name = item_names.get(key_item, str(key_item)) if key_item else ''
    opener = (script_openers or {}).get(door['entry'])
    if opener and (opener.get('kind') == 'click' or opener.get('click')):
        if key_item or pick:
            return key_needed_verdict(lock, key_item, name, pick, loot, item_names, kills_before)
        return ('NO WAY FOUND', 'clickable script object' + clicksuffix(door) + '; no lock/key and plan has no open row')
    if opener:
        if opener.get('kind') in ('kill', 'object'):
            for ent, nm, sn in opener.get('kills', ()):
                if ent in kills_before:
                    idx, leg, seq, kind, comment = kills_before[ent]
                    return ('OPENED BY SCRIPT',
                            f'script opens on {ent} {nm or ""} ({sn}); killed earlier row {idx} (leg {leg} seq {seq} {kind})')
            for ent, nm, sn in opener.get('objects', ()):
                if ent in used_objects:
                    return ('OPENED BY SCRIPT', f'script opens when object {ent} {nm or ""} ({sn}) is used earlier')
            if opener.get('objects') and not opener.get('kills'):
                return ('UNSURE', f'script opener needs object {opener["objects"][0][0]} {opener["objects"][0][1] or ""} used earlier')
            if key_item or pick:
                return ('KEY NEEDED', f'lock {lock}: key {key_item} {name}{pick_label(pick)}; script opener on ' +
                        opener_summary(opener) + ' is not earlier in the plan')
            return ('UNSURE', 'script opener ' + opener_summary(opener) + ' has no earlier kill row')
        if opener.get('kind') == 'event':
            return ('UNSURE', 'script opener trigger ' + opener_summary(opener) + ' not mapped to an earlier kill row')
        if opener.get('kind') == 'unknown_script':
            return ('UNSURE', 'core script mentions the door' + clicksuffix(door) + '; opener call not automatic')
    if lock > 0:
        if key_item or pick:
            return key_needed_verdict(lock, key_item, name, pick, loot, item_names, kills_before)
        if lock_data and lock_data.get('quick'):
            return ('NO WAY FOUND', f'lock {lock} is quick-open/click only (no key item, pick 0); plan has no open row')
        return ('NO WAY FOUND', f'lock {lock} has no key item or lockpicking in Lock.dbc; plan has no open row')
    if not looks_like_door(door.get('name', '')):
        return ('UNSURE', f'type-0 object "{door.get("name", "")}" looks like a trap/effect, not a door')
    return ('NO WAY FOUND', 'no lock, no script opener and no plan open row')


def pick_label(pick):
    return f' (lockpick {pick})' if pick else ''


def clicksuffix(door):
    return f' ({door.get("script")})' if door.get('script') else ''


def opener_summary(opener):
    if opener.get('kind') == 'kill':
        return ', '.join(f'{e} {n or ""} ({s})' for e, n, s in opener.get('kills', ()))
    return ', '.join(opener.get('tokens', ())[:3]) or 'unknown'


def key_needed_verdict(lock, key_item, name, pick, loot, item_names, kills_before):
    parts = [f'lock {lock}']
    if key_item:
        parts.append(f'key item {key_item} {name}')
    if pick:
        parts.append(f'lockpick {pick}')
    droppers = []
    killed_note = []
    sources = sorted((loot or {}).get(key_item, ()) if key_item else (),
                     key=lambda src: (-src['chance'], 0 if src['kind'] == 'gameobject' else 1, src['entry']))
    for src in sources:
        label = f'{src["kind"]} {src["entry"]} {src["name"]} {src["chance"]:g}%'
        if src['kind'] == 'creature':
            k = kills_before.get(src['entry'])
            if k:
                killed_note.append(f'{src["entry"]} killed earlier row {k[0]} (leg {k[1]} seq {k[2]})')
            else:
                killed_note.append(f'{src["entry"]} not killed earlier')
        droppers.append(label)
    if droppers:
        parts.append('drops: ' + '; '.join(droppers[:4]))
    elif key_item:
        parts.append('no loot-table dropper')
    if killed_note:
        parts.append('; '.join(killed_note[:4]))
    return ('KEY NEEDED', '; '.join(parts))


def looks_like_door(name):
    return bool(re.search(r'(?i)door|gate|port|portcullis|ward|seal|lyceum|chamber|vault|bastion|entrance|exit|gateway|lair|throne|tomb|shrine|barrier|lock', name or ''))


def read_hops(root, plan):
    """{(leg, seq): [(x,y,z)...]} from the committed <plan>-hops.tsv navmesh walks, when present."""
    path = os.path.join(root, 'forever', 'data', plan.replace('_', '-') + '-hops.tsv')
    out = {}
    if not os.path.exists(path):
        return out
    try:
        with open(path, encoding='utf-8') as f:
            for line in f:
                if line.startswith('#') or not line.strip():
                    continue
                cols = line.rstrip('\n').split('\t')
                if len(cols) < 6 or not cols[0].isdigit():
                    continue
                pts = []
                for token in cols[5].split():
                    try:
                        parts = token.split(',')
                        if len(parts) == 3:
                            pts.append(tuple(float(x) for x in parts))
                    except ValueError:
                        pass
                if pts:
                    out[(int(cols[0]), int(cols[1]))] = pts
    except OSError:
        return {}
    return out


def read_points(path):
    """('hops', {(leg, seq): [(x, y, z)...]}) or ('trace', [(x, y, z)...]) from one points file.

    A hop file has the committed <plan>-hops.tsv shape (tab-separated, cols 0-1 leg/seq, col 5
    space-separated x,y,z corners).  Anything else is a trace: lines `x y z` (first three fields).
    """
    try:
        fh = open(path, encoding='utf-8', errors='replace')
    except OSError as exc:
        raise SystemExit(f'cannot read points file {path}: {exc}')
    hops, trace = {}, []
    with fh:
        for raw in fh:
            line = raw.strip()
            if not line or line.startswith('#'):
                continue
            cols = raw.rstrip('\n').split('\t')
            if len(cols) >= 6 and cols[0].strip().isdigit() and cols[1].strip().isdigit():
                pts = []
                for token in cols[5].split():
                    parts = token.split(',')
                    if len(parts) != 3:
                        pts = []
                        break
                    try:
                        pts.append(tuple(float(x) for x in parts))
                    except ValueError:
                        pts = []
                        break
                if pts:
                    hops[(int(cols[0]), int(cols[1]))] = pts
                continue
            toks = line.split()
            if len(toks) >= 3:
                try:
                    trace.append((float(toks[0]), float(toks[1]), float(toks[2])))
                    continue
                except ValueError:
                    pass
            raise SystemExit(f'points file {path}: line is neither a hop row nor "x y z": {line[:80]}')
    if hops and trace:
        raise SystemExit(f'points file {path}: mixes hop rows and x y z trace lines')
    if hops:
        return 'hops', hops
    if trace:
        return 'trace', trace
    raise SystemExit(f'points file {path}: no walked points')


def evaluate_points(plan, map_id, points, doors, boxes=None, locks=None, script_openers=None,
                    loot=None, item_names=None, plan_open_entries=()):
    """Walked trace points tested against every shut door of the plan's map.

    Each consecutive pair is one walked piece: same 0.05 yd and 8 yd floor rules as
    evaluate_plan.  A trace has no row timing, so no earlier kill or plan open row is
    applied; the verdict is the door's own lock/script verdict.  A plan open/wait row
    for the door is mentioned in the detail only.
    """
    boxes = boxes or {}
    locks = locks or {}
    script_openers = script_openers or {}
    item_names = item_names or {}
    doors_map = [d for d in doors if int(d.get('type', 0)) == 0 and d.get('state') == 1]
    plan_open_entries = set(plan_open_entries)
    findings = []
    for idx, (a, b) in enumerate(zip(points, points[1:])):
        if math.hypot(b[0] - a[0], b[1] - a[1]) <= 0.05:
            continue
        if abs(b[2] - a[2]) > SAME_FLOOR_YD:
            continue
        for d in doors_map:
            line = door_line(d, boxes.get(d.get('display')))
            cr = seg_cross(a, b, line[0], line[1])
            if not cr:
                continue
            t, u = cr
            zc = a[2] + (b[2] - a[2]) * t
            if abs(zc - d['z']) > DOOR_HEIGHT_YD:
                continue
            verdict, detail = verdict_for_hit(
                None, d, locks, script_openers, loot, item_names, {}, set())
            if int(d.get('entry', 0)) in plan_open_entries:
                detail += '; the plan has an open or wait row for it (timing with the trace not checked)'
            findings.append(dict(
                plan=plan, map=map_id, verdict=verdict, detail=detail, source='points',
                row_from=0, row_to=0, leg=0, seq_from=idx, seq_to=idx + 1,
                point_from=idx + 1, point_to=idx + 2, kind_from='walk', kind_to='walk',
                door_entry=d.get('entry'), door_name=d.get('name', ''), door_guid=d.get('guid'),
                x=d.get('x'), y=d.get('y'), z=d.get('z'), lock=d.get('lock', 0),
                key_item=(locks.get(d.get('lock', 0)) or {}).get('key_item', 0),
                pick=(locks.get(d.get('lock', 0)) or {}).get('pick', 0),
                door_script=d.get('script', ''), u=u, z_cross=zc))
    return findings


def evaluate_plan(plan, map_id, steps, doors, units=(), boxes=None, locks=None, script_openers=None,
                  leg_needs=(), loot=None, item_names=None, hops=None, *, opening_gaps=False, start=None, audit=False):
    """All shut-door crossing findings for one plan.

    steps is {(leg, seq): row}; doors is the plan map's door list; returns
    list of dict findings (crossed, verdict, detail, ...).
    """
    boxes = boxes or {}
    locks = locks or {}
    item_names = item_names or {}
    rows = sorted(steps.items(), key=lambda kv: (int(kv[0][0]), int(kv[0][1])))
    row_index = {key: i + 1 for i, (key, _row) in enumerate(rows)}
    kills_before = earlier_kills(rows, units)
    # A Door leg-need row opens its door on that leg; key doors have no auto-close, so the same door is
    # covered on every later leg too (no second row is needed for a re-crossing).
    need_from_leg = {}
    need_on_leg = set()
    for n in leg_needs or ():
        if parse_int(n.get('mode')) == 2 and parse_int(n.get('object')):
            obj, leg = parse_int(n.get('object')), parse_int(n.get('leg'))
            need_on_leg.add((leg, obj))
            if obj not in need_from_leg or leg < need_from_leg[obj]:
                need_from_leg[obj] = leg
    doors_map = [d for d in doors if int(d.get('type', 0)) == 0]
    opened = set()
    waited = set()
    used_objects = set()
    findings = []
    pos = start
    pos_key = None
    reported_gaps = set()
    for i, (key, r) in enumerate(rows):
        kind = r.get('kind', '')
        flags = parse_int(r.get('flags'))
        entry = parse_int(r.get('entry'))
        here = (float(r.get('x', 0.0)), float(r.get('y', 0.0)), float(r.get('z', 0.0)))
        if kind in ('open', 'use_on') and entry:
            opened.add(entry)
        if not audit and kind in ('wait_object', 'open_proof') and entry:
            waited.add(entry)
        if kind in ('open', 'use_on', 'ritual', 'loot') and entry:
            used_objects.add(entry)
        is_stand_pull = False
        if kind in ('pull', 'boss') and (flags & STAND_PULL_FLAG) and i > 0:
            pk, pr = rows[i - 1]
            if pk[0] == key[0] and pr.get('kind') == 'move':
                is_stand_pull = True
        moves = False
        if kind in MOVE_KINDS or kind == 'sneak':
            moves = True
        elif kind in ('pull', 'boss') and not is_stand_pull:
            moves = True
        elif kind == 'portal':
            pos, pos_key = here, key
            continue
        if moves and pos is not None and (math.hypot(here[0] - pos[0], here[1] - pos[1]) > 0.5 or
                                           (hops and key in hops)):
            path = None
            if hops and key in hops and kind in MOVE_KINDS:
                hp = hops[key]
                path = []
                if math.dist(hp[0], pos) > 0.5:
                    path.append(pos)
                for p in hp:
                    if not path or math.dist(path[-1], p) > 0.05:
                        path.append(p)
                if math.dist(path[-1], here) > 0.5:
                    path.append(here)
                if len(path) < 2:
                    path = None
            if path is None:
                path = [pos, here]
            for a, b in zip(path, path[1:]):
                if math.hypot(b[0] - a[0], b[1] - a[1]) <= 0.05:
                    continue
                if abs(b[2] - a[2]) > SAME_FLOOR_YD:
                    continue
                for d in doors_map:
                    if d.get('state') != 1:
                        continue
                    if d.get('entry') in opened or d.get('entry') in waited:
                        continue
                    keyed = ((key[0], d['entry']) in need_on_leg if audit else
                             d['entry'] in need_from_leg and key[0] >= need_from_leg[d['entry']])
                    if keyed and not opening_gaps:
                        continue
                    line = door_line(d, boxes.get(d.get('display')))
                    gap_key = (key, d.get('guid'), d.get('entry'))
                    if opening_gaps and (gap_key in reported_gaps or not opposite_sides(pos, here, line)):
                        continue
                    cr = centre_cross(a, b, d) if d.get('centre_only') else seg_cross(a, b, line[0], line[1])
                    if not cr:
                        continue
                    t, u = cr
                    zc = a[2] + (b[2] - a[2]) * t
                    if abs(zc - d['z']) > DOOR_HEIGHT_YD:
                        continue
                    verdict, detail = verdict_for_hit(
                        (key, pos_key, t, u), d, locks, script_openers, loot, item_names,
                        kills_before.get(key, {}), used_objects)
                    gap = {}
                    if opening_gaps:
                        distance = math.dist(pos, (d['x'], d['y'], d['z']))
                        if distance <= DOOR_OPEN_RANGE_YD or verdict == 'OPENED BY SCRIPT':
                            continue
                        verdict = 'OUT OF OPEN RANGE'
                        reported_gaps.add(gap_key)
                        gap = dict(opening_distance=distance, plan_opener=keyed)
                        opener = 'plan key door' if keyed else 'no plan opener'
                        detail = f'{distance:.1f} yd before the walk; {DOOR_OPEN_RANGE_YD:g} yd opening range; {opener}'
                    findings.append(dict(
                        plan=plan, map=map_id, verdict=verdict, detail=detail,
                        row_from=row_index.get(pos_key, 0), row_to=row_index.get(key, 0),
                        leg=key[0], seq_from=pos_key[1] if pos_key else 0, seq_to=key[1],
                        kind_from=rows[row_index.get(pos_key, 1) - 1][1].get('kind', '') if pos_key else '',
                        kind_to=kind, door_entry=d.get('entry'), door_name=d.get('name', ''),
                        door_guid=d.get('guid'), x=d.get('x'), y=d.get('y'), z=d.get('z'),
                        lock=d.get('lock', 0), key_item=(locks.get(d.get('lock', 0)) or {}).get('key_item', 0),
                        pick=(locks.get(d.get('lock', 0)) or {}).get('pick', 0),
                        door_script=d.get('script', ''), u=u, z_cross=zc, **gap))
        if moves and not is_stand_pull:
            pos, pos_key = here, key
    return findings


# ----------------------------------------------------------------------------------------------------------- CLI

VERDICT_ORDER = {'KEY NEEDED': 0, 'NO WAY FOUND': 1, 'UNSURE': 2, 'OPENED BY SCRIPT': 3}
CSV_COLS = ('plan', 'map', 'verdict', 'row_from', 'row_to', 'leg', 'seq_from', 'seq_to',
            'kind_from', 'kind_to', 'door_entry', 'door_name', 'door_guid', 'x', 'y', 'z',
            'lock', 'key_item', 'pick', 'door_script', 'detail')


def load_plan_module(root):
    tools = os.path.join(root, 'forever', 'tools')
    if tools not in sys.path:
        sys.path.insert(0, tools)
    import test_plan_rows_forever as T
    return T


def make_parser():
    ap = argparse.ArgumentParser(description='TBF plan door scout', epilog=(__doc__ or '').split('Test:')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--plan', default='', help='one plan name')
    ap.add_argument('--all', action='store_true', help='every shipped plan in --root')
    ap.add_argument('--opening-gaps', action='store_true', help='report walks starting outside shut-door opening range')
    ap.add_argument('--start', nargs=3, type=float, metavar='YD', help='first walk origin with --opening-gaps and --plan')
    ap.add_argument('--csv', default='', help='write the findings as CSV to this file')
    ap.add_argument('--root', default=DEFAULT_ROOT, help='repository root (default: this worktree)')
    ap.add_argument('--mysql', default='', help='mysql command for the read-only world database (same shape as plan_scout.py)')
    ap.add_argument('--doors-tsv', default='', help='scratch door rows TSV instead of --mysql (scout export)')
    ap.add_argument('--display-boxes', default='', help='display-boxes TSV (display id and six GeoBox floats)')
    ap.add_argument('--lock-dbc', default='', help='Lock.dbc path')
    ap.add_argument('--points', action='append', default=[], metavar='FILE',
                    help='recorded/offline walked points: hop file rows or lines "x y z" (repeatable; needs --plan)')
    ap.add_argument('--core', default='', help='ForeverCore source tree for instance script openers')
    ap.add_argument('--item-names', default='', help='item names TSV or item_template SQL dump')
    return ap


def main(argv=None):
    args = make_parser().parse_args(argv)
    if not args.plan and not args.all:
        raise SystemExit('name --plan NAME or --all')
    if args.points and (args.all or not args.plan):
        raise SystemExit('--points needs one --plan NAME')
    if args.start and (not args.opening_gaps or args.all or not args.plan):
        raise SystemExit('--start needs --opening-gaps and one --plan NAME')
    T = load_plan_module(args.root)
    shipped = T.shipped()
    names = sorted(shipped) if args.all else [args.plan]
    for n in names:
        if n not in shipped:
            raise SystemExit(f'unknown plan: {n}')
    map_ids = {int(shipped[n][1]) for n in names}
    locks = parse_lock_dbc(args.lock_dbc) if args.lock_dbc else {}
    boxes = read_display_boxes(args.display_boxes)
    item_names = read_item_names(args.item_names)
    script_entries = load_script_entries_mysql(args.mysql) if args.mysql else {}
    core = CoreScripts(args.core, script_entries) if args.core else None
    if args.mysql:
        doors = load_doors_mysql(args.mysql, map_ids)
    elif args.doors_tsv:
        doors = load_doors_tsv(args.doors_tsv)
    else:
        raise SystemExit('world data needs --mysql COMMAND or --doors-tsv FILE')
    point_hops = {}
    point_traces = []
    for ppath in args.points:
        pmode, pdata = read_points(ppath)
        if pmode == 'hops':
            point_hops.update(pdata)
        else:
            point_traces.append((ppath, pdata))
    if (point_hops or point_traces) and len(names) != 1:
        raise SystemExit('--points needs one --plan NAME')
    if args.opening_gaps and point_traces:
        raise SystemExit('--opening-gaps needs plan rows or hop points with row numbers')
    key_ids = set()
    for mp in map_ids:
        for d in doors.get(mp, ()):
            if d.get('type') == 0:
                ld = locks.get(d.get('lock', 0))
                if ld:
                    key_ids.update(ld.get('key_items', ()))
    loot = load_loot_mysql(args.mysql, key_ids) if args.mysql else {}
    findings = []
    plans_with_hits = set()
    for name in names:
        steps, units = T.final_plan(name)
        mp = int(shipped[name][1])
        needs = load_leg_needs(args.root, name)
        openers = core.openers(mp, [d['entry'] for d in doors.get(mp, ()) if d.get('type') == 0]) if core else {}
        # skip script opener for click-only when its GameObjectAI name says click:
        for d in doors.get(mp, ()):
            if core and d.get('type') == 0 and d.get('script') and d['entry'] in openers:
                op = openers[d['entry']]
                if core.files_for_map(mp):
                    # a GameObjectAI script on the door itself is a click opener when it has a gossip/use hook
                    for path in core.files_for_map(mp):
                        try:
                            text = open(path, encoding='utf-8', errors='replace').read()
                        except OSError:
                            continue
                        if d['script'] in text and re.search(r'(OnGossipHello|OnUse|OnGossipSelect)', text):
                            op['click'] = True
                            break
        plugs = read_hops(args.root, name)
        if point_hops:
            plugs.update(point_hops)
        plan_findings = evaluate_plan(name, mp, steps, doors.get(mp, ()), units, boxes, locks, openers,
                                      leg_needs=needs, loot=loot, item_names=item_names, hops=plugs,
                                      opening_gaps=args.opening_gaps, start=args.start)
        if point_traces:
            plan_open_entries = {parse_int(r.get('entry')) for r in steps.values()
                                 if r.get('kind') in ('open', 'use_on', 'wait_object') and parse_int(r.get('entry'))}
            plan_open_entries.update(d['object'] for d in needs if parse_int(d.get('object')))
            for _ppath, pts in point_traces:
                pf = evaluate_points(name, mp, pts, doors.get(mp, ()), boxes, locks, openers,
                                     loot=loot, item_names=item_names, plan_open_entries=plan_open_entries)
                if pf:
                    plans_with_hits.add(name)
                plan_findings.extend(pf)
        if plan_findings:
            plans_with_hits.add(name)
        findings.extend(plan_findings)
    findings.sort(key=lambda f: (VERDICT_ORDER.get(f['verdict'], 9), f['plan'], f['row_from'], f['row_to'], f['door_entry']))
    counts = collections.Counter(f['verdict'] for f in findings)
    if args.csv:
        with open(args.csv, 'w', newline='', encoding='utf-8') as fh:
            w = csv.DictWriter(fh, fieldnames=CSV_COLS, extrasaction='ignore')
            w.writeheader()
            for f in findings:
                w.writerow(f)
    print(f'plans {len(names)}; hits {len(findings)}; plans with hits {len(plans_with_hits)}')
    verdicts = ('OUT OF OPEN RANGE',) if args.opening_gaps else ('KEY NEEDED', 'NO WAY FOUND', 'UNSURE', 'OPENED BY SCRIPT')
    for v in verdicts:
        print(f'  {v}: {counts.get(v, 0)}')
    if args.opening_gaps:
        print(f'door data for {len(map_ids.intersection(doors))} of {len(map_ids)} plan maps')
        if args.start is None:
            print('first steps need a known starting position')
    print('straight lines: a way round a corner is not seen')
    if point_hops or point_traces:
        print(f"points: {sum(len(v) for v in point_hops.values())} hop corners, "
              f"{sum(len(pts) for _p, pts in point_traces)} trace points in {len(args.points)} file(s)")
    for f in findings:
        where = (f"points {f['point_from']}->{f['point_to']}" if f.get('source') == 'points'
                 else f"rows {f['row_from']}->{f['row_to']} (leg {f['leg']} seq {f['seq_from']}->{f['seq_to']})")
        print(f"{f['verdict']:16s} {f['plan']:20s} {where} door {f['door_entry']} {f['door_name']} "
              f"lock {f['lock']} | {f['detail']}")
    hit_plans = sorted({f['plan'] for f in findings})
    checked = {n for n in names if not args.opening_gaps or int(shipped[n][1]) in doors}
    no_hit = sorted(checked - set(hit_plans))
    if no_hit:
        print('plans without a hit: ' + ', '.join(no_hit))
    if missing := sorted(set(names) - checked):
        print('plans without door data: ' + ', '.join(missing))
    return 0


if __name__ == '__main__':
    sys.exit(main())
