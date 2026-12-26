#!/usr/bin/env python3
"""Report party gathering points at doors that close during boss fights."""
import argparse
from collections import Counter, defaultdict
import csv
from dataclasses import dataclass
import math
from pathlib import Path
import re
import sys

sys.dont_write_bytecode = True
import plan_doors as D
import plan_scout as S
from plan_rows_forever import read_objects
from test_plan_rows_forever import shipped


ROOT = Path(D.DEFAULT_ROOT)
CLOSING = 'EncounterDoorBehavior::OpenWhenNotInProgress'
HANDLE = re.compile(r'\bHandleGameObject\s*\(')
INSTANCE = re.compile(r'\bInstanceMapScript\s*\([^,()]*,\s*(\w+)\s*\)')
STATE = r'(?:Get(?:BossState|Data)\s*\(\s*\w+\s*\)|\w+)'
IN_PROGRESS = r'(?:EncounterState\s*::\s*)?IN_PROGRESS'
COMPARISON = re.compile(rf'({STATE})\s*(!=|==)\s*{IN_PROGRESS}|{IN_PROGRESS}\s*(!=|==)\s*({STATE})')
FIELDS = (
    'plan', 'map', 'faction', 'boss_row', 'boss_entry', 'boss_point', 'door_entry', 'door_point',
    'party_row', 'party_kind', 'party_point', 'side', 'door_yd', 'verdict', 'suggestion', 'suggestion_source',
    'suggestion_door_yd', 'suggestion_boss_yd', 'source', 'detail',
)


@dataclass
class Closure:
    entry: int | None
    boss: int | None
    source: str
    reason: str = ''


def script_text(text):
    return re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"', lambda m: re.sub(r'[^\n]', ' ', m[0]),
                  text, flags=re.S)


def number(token, constants):
    if re.fullmatch(r'0x[\da-fA-F]+|\d+', token):
        return int(token, 16 if token.startswith('0x') else 10)
    return constants.get(token)


def constants_in(text):
    constants = {}
    definitions = re.findall(r'\b([A-Z][A-Z\d_]+)\s*=\s*(\w+)\s*(?=[,;}])', text)
    definitions += re.findall(r'^\s*#define\s+([A-Z][A-Z\d_]+)\s+(\w+)\s*$', text, re.M)
    for _ in range(4):
        for token, value in definitions:
            resolved = number(value, constants)
            if resolved is not None:
                constants[token] = resolved
    return constants


def closing_at(text, start, left='(', right=')'):
    depth = 0
    for i in range(start, len(text)):
        if text[i] == left:
            depth += 1
        elif text[i] == right:
            depth -= 1
            if depth == 0:
                return i
    return len(text)


def arguments(text, start, end):
    fields = []
    i = start
    while i < end:
        if text[i] == '(':
            i = closing_at(text, i)
        elif text[i] == ',':
            fields.append(text[start:i].strip())
            start = i + 1
        i += 1
    return fields + [text[start:end].strip()]


def boss_case(text, offset, state):
    for method in re.finditer(r'\bSetBossState\s*\(\s*\w+\s+(\w+)\s*,\s*EncounterState\s+(\w+)\s*\)[^{;]*\{',
                              text[:offset]):
        if method[2] != state or closing_at(text, method.end() - 1, '{', '}') < offset:
            continue
        switch = re.search(rf'\bswitch\s*\(\s*{method[1]}\s*\)\s*\{{', text[method.end():offset])
        if switch:
            start = method.end() + switch.end()
            if offset < closing_at(text, start - 1, '{', '}'):
                labels = re.findall(r'\b(?:case\s+(\w+)|default)\s*:', text[start:offset])
                return labels[-1] if labels else ''
    return ''


def handle_encounter(text, offset, condition):
    condition = condition.strip()
    while condition.startswith('(') and closing_at(condition, 0) == len(condition) - 1:
        condition = condition[1:-1].strip()
    # A guard in a conjunction forces the door shut even with a second encounter prerequisite.
    if '||' in condition or '?' in condition:
        return '', 'cannot read the open condition'
    guards = []
    opens_in_fight = []
    for term in condition.split('&&'):
        term = term.strip()
        inverted = term.startswith('!')
        if inverted:
            term = term[1:].strip()
        if term.startswith('(') and closing_at(term, 0) == len(term) - 1:
            term = term[1:-1].strip()
        match = COMPARISON.fullmatch(term)
        if match:
            state = re.sub(r'\s+', '', match[1] or match[4])
            target = guards if ((match[2] or match[3]) == '!=') != inverted else opens_in_fight
            target.append(state)
    if not guards and opens_in_fight and len(condition.split('&&')) == 1:
        return '', ''  # The door opens during the fight.
    if len(set(guards)) != 1:
        return '', 'cannot read the open condition'
    state = guards[0]
    if re.search(rf'(?:{re.escape(state)}==DONE|DONE=={re.escape(state)})\b', re.sub(r'\s+', '', condition)):
        return '', ''  # The same encounter must already be done.
    getter = re.fullmatch(r'Get(?:BossState|Data)\((\w+)\)', state)
    return (getter[1] if getter else boss_case(text, offset, state)), 'cannot read the encounter'


def boss_entries(text, constants):
    entries = defaultdict(set)
    for table in re.finditer(r'\b(ClassicDungeonBossEntry|ObjectData)\b([^;{}=]*)=\s*\{(.*?)\};', text, re.S):
        classic = table[1] == 'ClassicDungeonBossEntry'
        if classic or re.search(r'creature|boss', table[2], re.I):
            for first, second in re.findall(r'\{\s*(\w+)\s*,\s*(\w+)\s*\}', table[3]):
                token, entry = (first, second) if classic else (second, first)
                if number(entry, constants):
                    entries[token].add(number(entry, constants))
    ai_entries = defaultdict(set)
    for match in re.finditer(r'\b(boss_\w+)\s*\([^;{}]*?\)\s*:\s*BossAI\s*\([^,]+,\s*(\w+)\s*\)', text):
        name = match[1][5:].upper()
        while name:
            if 'NPC_' + name in constants:
                ai_entries[match[2]].add(constants['NPC_' + name])
                break
            name = name.rpartition('_')[0]
    for token, candidates in ai_entries.items():
        entries.setdefault(token, candidates)
    return entries


def closures_in(core, map_id, texts, root, use_openers, map_npcs):
    combined = '\n'.join(texts.values())
    constants = constants_in(combined)
    bosses = boss_entries(combined, constants)
    guids = defaultdict(set)
    for case in re.finditer(r'\bcase\s+(\w+)\s*:(.*?)(?=\bcase\s+\w+\s*:|\bbreak\s*;|$)', combined, re.S):
        for guid in re.findall(r'\b(\w+)\s*=\s*\w+\s*->\s*GetGUID\s*\(\s*\)', case[2]):
            if number(case[1], constants):
                guids[guid].add(number(case[1], constants))

    def resolve(door, encounter, path, offset, detail=''):
        source = f'{path.relative_to(root)}:{texts[path].count(chr(10), 0, offset) + 1}'
        if not door:
            return Closure(None, None, source, detail or 'cannot read the door entry')
        entries = bosses[encounter]
        suffix = re.sub(r'^(?:DATA|BOSS|TYPE)_', '', encounter)
        npc = 'NPC_' + suffix
        if not entries:
            entries = {constants[npc]} if npc in constants else map_npcs.get(npc, set())
        if not entries and use_openers and encounter:
            opener = core.openers(map_id, [door]).get(door, {})
            if opener.get('tokens') == [encounter]:
                entries = {entry for entry, _, _ in opener.get('kills', ())}
        if len(entries) == 1:
            return Closure(door, next(iter(entries)), source)
        return Closure(door, None, source, detail or 'cannot read the boss entry')

    for path, text in texts.items():
        for marker in re.finditer(rf'\b{CLOSING}\b', text):
            start = text.rfind('{', 0, marker.start())
            fields = re.fullmatch(r'\s*(\w+)\s*,\s*(\w+)\s*,\s*', text[start + 1:marker.start()])
            if fields:
                yield resolve(number(fields[1], constants), fields[2], path, start)
            else:
                yield resolve(None, '', path, marker.start(), 'cannot read the DoorData row')
        for call in HANDLE.finditer(text):
            end = closing_at(text, call.end() - 1)
            args = arguments(text, call.end(), end)
            if len(args) < 2 or not re.search(r'\bIN_PROGRESS\b', args[1]):
                continue
            encounter, reason = handle_encounter(text, call.start(), args[1])
            if encounter or reason:
                entries = guids[args[0]]
                door = next(iter(entries)) if len(entries) == 1 else None
                yield resolve(door, encounter, path, call.start(), reason if not encounter else '')


def scan_core(core_dir, maps):
    core = D.CoreScripts(str(core_dir))
    root = core_dir / 'src/server/scripts'
    classic = {map_id: {Path(p).parent for p in core.files_for_map(map_id)} for map_id in maps}
    folders = {map_id: set(paths) for map_id, paths in classic.items()}

    def read_folder(folder):
        return {p: script_text(p.read_text(encoding='utf-8', errors='replace'))
                for p in sorted(folder.iterdir()) if p.suffix in ('.cpp', '.h')}

    # CoreScripts prefers Classic scripts if present. Some maps also have a script in the main tree.
    header_tokens = {}
    classic_folders = set().union(*classic.values())
    for path in sorted(root.rglob('*.cpp')):
        if path.parent in classic_folders:
            continue
        raw = path.read_text(encoding='utf-8', errors='replace')
        if 'InstanceMapScript' not in raw:
            continue
        for token in INSTANCE.findall(script_text(raw)):
            if not token[0].isdigit() and path.parent not in header_tokens:
                header_tokens[path.parent] = constants_in('\n'.join(read_folder(path.parent).values()))
            map_id = number(token, header_tokens.get(path.parent, {}))
            if map_id in folders:
                folders[map_id].add(path.parent)
    result = {}
    for map_id, paths in folders.items():
        if paths:
            result[map_id] = []
            local = {folder: read_folder(folder) for folder in sorted(paths)}
            npcs = defaultdict(set)
            for texts in local.values():
                for token, entry in constants_in('\n'.join(texts.values())).items():
                    if token.startswith('NPC_'):
                        npcs[token].add(entry)
            for folder in sorted(paths):
                result[map_id].extend(
                    closures_in(core, map_id, local[folder], root, folder in classic[map_id], npcs))
    return result


def point(row):
    return tuple(row[axis] for axis in 'xyz')


def point_text(coords):
    return ','.join(f'{value:.3f}' for value in coords)


def door_places(map_id):
    try:
        return {entry: [dict(zip('xyz', p)) for p in points] for entry, points in read_objects(map_id).items()}
    except FileNotFoundError:
        return {}


def mesh_points(plan):
    for key, points in D.read_hops(ROOT, plan).items():
        for p in points:
            yield p, f'mesh hop {key[0]}:{key[1]}'
    prefix = plan.replace('_', '-')
    for path in sorted((ROOT / 'forever/data').glob(f'{prefix}-*-mesh-points.tsv')) + [
            ROOT / 'forever/data' / f'{prefix}-mesh-points.tsv']:
        if not path.is_file():
            continue
        for line in path.read_text(encoding='utf-8').splitlines():
            cols = line.split('\t')
            if len(cols) == 8 and cols[0].isdigit() and float(cols[6]) <= 0.5:
                yield (float(cols[3]), float(cols[4]), float(cols[7])), f'mesh {path.name}:{cols[0]}:{cols[1]}'


def door_normal(door, approach):
    if 'orient' in door or 'q' in door:
        a, b = D.door_line(door)
        dx, dy = b[1] - a[1], a[0] - b[0]
        length = math.hypot(dx, dy)
        return (dx / length, dy / length) if length else None
    # The shipped spawn lists omit yaw. At a walk through the door centre, use the walk as the normal.
    x, y, z = point(door)
    nearest = D.DOOR_HALF_YD
    normal = None
    for a, b in zip(approach, approach[1:]):
        dx, dy = b[0] - a[0], b[1] - a[1]
        length = math.hypot(dx, dy)
        if not length:
            continue
        t = ((x - a[0]) * dx + (y - a[1]) * dy) / length**2
        if 0 < t < 1 and abs(z - (a[2] + t * (b[2] - a[2]))) <= D.DOOR_HEIGHT_YD:
            distance = math.hypot(x - (a[0] + t * dx), y - (a[1] + t * dy))
            if distance < nearest:
                nearest, normal = distance, (dx / length, dy / length)
    return normal


def gathering_point(rows, key):
    row = rows[key]
    stand = S.stand_point_for(rows, key)
    if stand is not None:
        return 'stand', stand
    kind = row['kind']
    if kind in D.MOVE_KINDS + ('rest', 'stand', 'fight', 'pull', 'boss', 'portal'):
        return kind, point(row)
    if kind == 'hold' and not (row.get('flags', 0) & S.FLAG_DONE_OBJECT):
        return 'fight', point(row)
    return None


def party_columns(gather):
    key, kind, coords = gather
    return dict(party_row=key, party_kind=kind, party_point=point_text(coords))


def check_door(row, door, approach, boss, candidates):
    if approach:
        row = dict(row, **party_columns(approach[-1]))
    if door is None:
        return dict(row, verdict='unknown', detail='no door place')
    centre = point(door)
    row = dict(row, door_point=point_text(centre))
    normal = door_normal(door, [p for _, _, p in approach] + [boss])
    if normal is None:
        return dict(row, verdict='unknown', detail='no door line or recorded crossing')

    def side(p):
        return (p[0] - centre[0]) * normal[0] + (p[1] - centre[1]) * normal[1]

    boss_side = side(boss)
    if abs(boss_side) < 1e-6 or abs(boss[2] - centre[2]) > D.SAME_FLOOR_YD:
        return dict(row, verdict='unknown', detail='boss at door line or on a different floor')
    if not approach:
        return dict(row, verdict='unknown', detail='no prior party point')

    def inside(p):
        return math.copysign(1, boss_side) * side(p)

    _, kind, party = approach[-1]
    if kind in D.MOVE_KINDS and len(approach) >= 2 and inside(party) > 0 >= inside(approach[-2][2]):
        previous = approach[-2][2]
        cut = inside(previous) / (inside(previous) - inside(party))
        crossing = tuple(a + cut * (b - a) for a, b in zip(previous, party))
        if (math.dist(crossing[:2], centre[:2]) <= D.DOOR_HALF_YD
                and abs(crossing[2] - centre[2]) <= D.DOOR_HEIGHT_YD):
            party = previous
            row.update(party_columns(approach[-2]), detail='the last move crosses the door before the party gathers')
    if abs(party[2] - centre[2]) > D.SAME_FLOOR_YD:
        return dict(row, verdict='unknown', detail='party on a different floor')
    distance = inside(party)
    location = 'line' if abs(distance) < 1e-6 else 'inside' if distance > 0 else 'outside'
    verdict = 'outside' if location != 'inside' else 'margin' if distance < 6 else 'ok'
    row.update(side=location, door_yd=f'{abs(distance):.2f}', verdict=verdict)
    if verdict in ('outside', 'margin'):
        choices = [(p, source) for p, source in candidates if 6 <= inside(p) <= 12
                   and abs(p[2] - centre[2]) <= D.DOOR_HEIGHT_YD]
        if choices:
            p, source = min(choices, key=lambda choice: (math.dist(choice[0], party), choice))
            row.update(suggestion=point_text(p), suggestion_source=source,
                       suggestion_door_yd=f'{inside(p):.2f}', suggestion_boss_yd=f'{math.dist(p, boss):.2f}')
        else:
            row['suggestion_source'] = 'no point known'
    if 'orient' not in door and 'q' not in door:
        row['detail'] = ', '.join(filter(None, (row.get('detail'), 'door line estimated from the approach')))
    return row


def inspect_plan(plan, map_id, steps, units, doors, closures, mesh=()):
    keys = sorted(steps)
    bosses = defaultdict(list)
    for closure in closures or ():
        if not closure.reason:
            bosses[closure.boss].append(closure)
    unit_points = defaultdict(list)
    for u in units:
        unit_points[u['leg'], u['seq'], u['entry']].append(point(u))
    mesh = tuple(mesh)
    variants = any(row.get('flags', 0) & (S.FLAG_ALLIANCE | S.FLAG_HORDE) for row in steps.values())
    found = []
    for faction in ('alliance', 'horde') if variants else ('both',):
        route = dict(plan=plan, map=map_id, faction=faction)
        played = {key: steps[key] for key in keys if S.row_allowed(steps[key], faction)}
        candidates = list(mesh)
        approach = []
        matched = set()
        for key, step in played.items():
            gather = gathering_point(played, key)
            name = f'{key[0]}:{key[1]}'
            if gather:
                candidates.append((gather[1], f'row {name}'))
            entries = ()
            if step['kind'] == 'boss':
                if step.get('entry'):
                    entries = (step['entry'],)
                else:
                    found.append(dict(route, boss_row=name, verdict='not checked', detail='no boss entry on row'))
            elif step['kind'] == 'hold':
                entries = sorted(bosses.keys() & S.listed_entries(step))
            for entry in entries:
                matched.add(entry)
                coords = point(step)
                places = unit_points.get((*key, entry), [coords])
                boss = min(places, key=lambda p: math.dist(coords, p))
                row = dict(route, boss_row=name, boss_entry=entry, boss_point=point_text(boss))
                stand = [(name, *gather)] if gather and gather[0] == 'stand' else []
                points = approach + stand
                if closures is None:
                    party = party_columns(points[-1]) if points else {}
                    found.append(dict(row, **party, verdict='unknown', detail='no script data for map'))
                for closure in bosses.get(entry, ()):
                    base = dict(row, door_entry=closure.entry, source=closure.source)
                    for door in doors.get(closure.entry) or [None]:
                        found.append(check_door(base, door, points, boss, candidates))
            if gather:
                approach.append((name, *gather))
        for entry in sorted(bosses.keys() - matched):
            for closure in bosses[entry]:
                found.append(dict(route, boss_entry=entry, door_entry=closure.entry, source=closure.source,
                                  verdict='not checked', detail='no matching boss or hold row'))
    return found


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--plan', help='one shipped plan (default: all)')
    parser.add_argument('--core', type=Path, default=Path.home() / 'ForeverCore', help='local ForeverCore source tree')
    args = parser.parse_args(argv)
    plans = shipped()
    if args.plan and args.plan not in plans:
        parser.error(f'unknown shipped plan: {args.plan}')
    names = [args.plan] if args.plan else sorted(plans)
    scripts = scan_core(args.core.expanduser(), {plans[name][1] for name in names})
    writer = csv.DictWriter(sys.stdout, FIELDS, delimiter='\t', lineterminator='\n')
    writer.writeheader()
    counts = Counter()

    def write(row):
        writer.writerow(row)
        counts[row['verdict']] += 1

    for map_id, closures in sorted(scripts.items()):
        for closure in closures:
            if closure.reason:
                write(dict(map=map_id, door_entry=closure.entry, boss_entry=closure.boss,
                           source=closure.source, verdict='not read', detail=closure.reason))
    for name in names:
        plan, map_id, steps, units = S.load_plan_migrations(name)
        closures = scripts.get(map_id)
        for row in inspect_plan(plan, map_id, steps, units, door_places(map_id), closures, list(mesh_points(plan))):
            write(row)
    summary = ', '.join(f'{counts[v]} {v}' for v in ('outside', 'margin', 'ok', 'unknown', 'not read', 'not checked'))
    print(f'{len(names)} plans, {summary}', file=sys.stderr)
    return int(bool(counts['outside'] or counts['not checked']))


if __name__ == '__main__':
    sys.exit(main())
