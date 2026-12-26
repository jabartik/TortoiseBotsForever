#!/usr/bin/env python3
"""Report rest points in shipped dungeon plans. Uses straight lines and no sight checks."""
import argparse
import collections
import csv
import math
import sys

import plan_scout as S
from plan_clearance import MAP_OPTIONS

REST_MIN_YD = 5.0   # DungeonRunPolicy.h kRestWalkMinYd
REST_MAX_YD = 45.0  # DungeonRunPolicy.h kRestWalkMaxYd
HOSTILE_MARGIN_YD = 8.0  # DungeonRunApi.h kLiveHostileMarginYd
EXACT = 64  # DungeonPlanPolicy.h kPlanFlagExact
STOREY_YD = S.DEFAULTS['storey_yd']
NEAR_YD = S.DEFAULTS['aggro_yd'] + HOSTILE_MARGIN_YD
ASSIST_YD = 10.0 + S.DEFAULTS['assist_margin_yd']  # plan scout's default assist radius and margin
WAVE_BLOCK_YD = 25.0
WAVE_NEAR_YD = 40.0
WAVE_HEIGHT_YD = 10.0

BLOCKING = ('far', 'pack-at-point', 'pack-on-way', 'wave')
LOCATION_FIELDS = ('yd', 'spawn', 'entry', 'kill_row')
COLUMNS = ('plan', 'leg', 'seq', 'walks_already', 'verdict', 'from_yd', 'next_yd') + tuple(
    f'{place}_{field}' for place in ('point', 'way') for field in LOCATION_FIELDS)
SUMMON_HEADER = ('map', 'summoner', 'group', 'entry', 'x', 'y', 'z')
WAVE_COLUMNS = ('wave_yd', 'wave_entry', 'wave_group', 'wave_summoner', 'wave_summoner_row', 'wave_proposal')
Summon = collections.namedtuple('Summon', 'summoner group entry point map_wide')


def summons_query(map_ids):
    maps = ', '.join(map(str, sorted(set(map_ids)))) or 'NULL'
    return f"""SELECT c.map AS `map`, CONCAT('creature:', s.summonerId) AS `summoner`, s.groupId AS `group`,
       s.entry AS `entry`, s.position_x AS `x`, s.position_y AS `y`, s.position_z AS `z`
FROM creature_summon_groups s
JOIN creature c ON c.id = s.summonerId
WHERE s.summonerType = 0 AND c.map IN ({maps})
UNION
SELECT s.summonerId, CONCAT('map:', s.summonerId), s.groupId, s.entry, s.position_x, s.position_y, s.position_z
FROM creature_summon_groups s
WHERE s.summonerType = 2 AND s.summonerId IN ({maps})
ORDER BY `map`, `summoner`, `group`, `entry`, `x`, `y`, `z`;"""


def read_summons(path):
    by_map = collections.defaultdict(list)
    with open(path, encoding='utf-8', newline='') as file:
        reader = csv.reader(file, delimiter='\t', strict=True)
        if tuple(next(reader, ())) != SUMMON_HEADER:
            raise ValueError(f"expected TSV header {' '.join(SUMMON_HEADER)}")
        for fields in reader:
            if not fields:
                continue
            try:
                map_text, summoner_text, group_text, entry_text = fields[:4]
                map_id, group, entry = map(int, (map_text, group_text, entry_text))
                tag, _, summoner_id = summoner_text.partition(':')
                summoner = int(summoner_id)
                if tag not in ('creature', 'map') or (tag == 'map' and summoner != map_id):
                    raise ValueError
                point = tuple(map(float, fields[4:]))
                if len(point) != 3 or min(map_id, summoner, group) < 0 or entry <= 0 or not all(map(math.isfinite, point)):
                    raise ValueError
            except ValueError:
                raise ValueError(f'line {reader.line_num} needs valid IDs, a creature:ID or map:ID summoner, '
                                 'and three finite coordinates') from None
            by_map[map_id].append(Summon(summoner, group, entry, point, tag == 'map'))
    return by_map


def row_point(row):
    point = S._spawn_xyz(row)
    if any(point) or row['kind'] in S.MOVE_KINDS:
        return point
    return None


def way_distance(hostile, start, end):
    # Only the part of a sloping line close enough in height can meet this hostile.
    dz = end[2] - start[2]
    z_gap = hostile[2] - start[2]
    if not dz:
        return S._point_seg_dist3(hostile, start, end) if abs(z_gap) <= STOREY_YD else None
    low, high = sorted(((z_gap - STOREY_YD) / dz, (z_gap + STOREY_YD) / dz))
    low, high = max(0.0, low), min(1.0, high)
    if low > high:
        return None
    ends = [tuple(a + t * (b - a) for a, b in zip(start, end)) for t in (low, high)]
    return S._point_seg_dist3(hostile, *ends)


def nearest_hostiles(hostiles, dead, start, point):
    at_point, along_way = None, None
    if point is None:
        return at_point, along_way
    for guid, entry, home in hostiles:
        if guid in dead:
            continue
        if abs(home[2] - point[2]) <= STOREY_YD:
            candidate = S._dist(home, point), guid, entry
            at_point = min(at_point, candidate) if at_point else candidate
        if start is not None:
            yd = way_distance(home, start, point)
            if yd is not None:
                candidate = yd, guid, entry
                along_way = min(along_way, candidate) if along_way else candidate
    return at_point, along_way


def verdict(distance, at_point, along_way):
    if distance is not None:
        if distance <= REST_MIN_YD:
            return 'here'
        if distance > REST_MAX_YD:
            return 'far'
    if at_point and at_point[0] < NEAR_YD:
        return 'pack-at-point'
    if along_way and along_way[0] < NEAR_YD:
        return 'pack-on-way'
    return 'good' if distance is not None else 'no-point'


def row_label(key):
    return f'{key[0]}/{key[1]}'


def hostile_columns(place, nearest, kill_step):
    values = (None,) * len(LOCATION_FIELDS)
    if nearest is not None:
        yd, guid, entry = nearest
        kill_row = row_label(kill_step[guid][0]) if guid in kill_step else None
        values = yd, guid, entry, kill_row
    return {f'{place}_{field}': value for field, value in zip(LOCATION_FIELDS, values)}


def encounter_rows(steps, route, units):
    unit_entries = collections.defaultdict(set)
    for unit in units:
        unit_entries[int(unit['leg']), int(unit['seq'])].add(int(unit['entry']))
    found = collections.defaultdict(list)
    for key in route:
        row = steps[key]
        listed = S.listed_entries(row)
        if row['kind'] in ('pull', 'boss'):
            entries = listed | unit_entries[key] | {int(row.get('entry') or 0)}
        elif row['kind'] == 'hold':
            entries = listed
            entry = int(row.get('entry') or 0)
            if S.waits_for_targets(row, {entry}):
                entries.add(entry)
        else:
            continue
        for entry in entries - {0}:
            found[entry].append(key)
    return found


def flat_distance(a, b):
    return math.hypot(a[0] - b[0], a[1] - b[1])


def nearby_waves(point, waves):
    if point is not None:
        for wave in waves:
            if abs(point[2] - wave.point[2]) <= WAVE_HEIGHT_YD:
                yd = flat_distance(point, wave.point)
                if yd <= WAVE_NEAR_YD:
                    yield yd, wave


def wave_proposal(earlier, point, wave, active, hostiles, dead, previous):
    group = [s for s in active if (s.map_wide, s.summoner, s.group) == (wave.map_wide, wave.summoner, wave.group)]
    for key, candidate in sorted(reversed(earlier), key=lambda item: S._dist(point, item[1])):
        if any(flat_distance(candidate, s.point) <= WAVE_NEAR_YD for s in group):
            continue
        if next(nearby_waves(candidate, active), None) is not None:
            continue
        distance = S._dist(previous, candidate) if previous is not None else None
        at_point, along_way = nearest_hostiles(hostiles, dead, previous, candidate)
        if at_point and at_point[0] < NEAR_YD:
            continue
        if verdict(distance, at_point, along_way) not in BLOCKING:
            return row_label(key)
    return 'none'


def rest_rows(plan, steps, units, spawns, formations, faction=S.DEFAULTS['faction'], *, ignore_entries=(), summons=None):
    by_entry = collections.defaultdict(list)
    for spawn in spawns:
        by_entry[int(spawn['entry'])].append(spawn)
    matched, _ = S.match_plan_units(units, by_entry)
    dead_before, kill_step, _, _, order = S.simulate_plan(
        steps, spawns, formations, matched, ASSIST_YD, faction, ignore_entries=ignore_entries)
    hostiles = [(int(s['guid']), int(s['entry']), S._spawn_xyz(s)) for s in spawns if S.is_hostile(s, ignore_entries)]
    route = [key for key in order if S.row_allowed(steps[key], faction)]
    named = encounter_rows(steps, route, matched) if summons else {}
    wave_steps = {}
    for wave in summons or ():
        wave_rows = named.get(wave.entry, ())
        meet = next(iter(wave_rows if wave.map_wide else named.get(wave.summoner, ())), None)
        clear = next((key for key in wave_rows if key > meet), None) if meet and not wave.map_wide else None
        wave_steps[wave] = meet, clear
    earlier = []
    previous = None
    for key, next_key in zip(route, route[1:] + [None]):
        row = steps[key]
        kind = row['kind']
        point = row_point(row)
        next_row = steps.get(next_key, {})
        check_hold = summons is not None and kind == 'hold'
        walks_already = kind == 'rest' and bool(row['flags'] & EXACT)
        result = None
        if kind == 'rest' or check_hold:
            next_point = row_point(next_row) if next_row else None
            distance = S._dist(previous, point) if previous is not None and point is not None else None
            next_distance = S._dist(point, next_point) if point is not None and next_point is not None else None
            dead = dead_before[key]
            at_point, along_way = nearest_hostiles(hostiles, dead, previous, point)
            result = verdict(distance, at_point, along_way)
            report = dict(plan=plan, leg=key[0], seq=key[1], walks_already=int(walks_already), verdict=result,
                          from_yd=distance, next_yd=next_distance, **hostile_columns('point', at_point, kill_step),
                          **hostile_columns('way', along_way, kill_step))
            if summons is not None:
                active = [wave for wave, (_, clear) in wave_steps.items() if clear is None or clear >= key]
                before = [wave for wave in active if wave_steps[wave][0] is None or wave_steps[wave][0] >= key]
                before_hit = min(nearby_waves(point, before), default=None)
                active_hit = before_hit or min(nearby_waves(point, active), default=None)
                hit = active_hit or min(nearby_waves(point, wave_steps), default=None)
                values = (None,) * len(WAVE_COLUMNS)
                if hit is not None:
                    yd, wave = hit
                    meet, _ = wave_steps[wave]
                    proposal = None
                    if active_hit is not None:
                        if before_hit is not None and yd < WAVE_BLOCK_YD:
                            report['verdict'] = 'wave'
                        elif result not in BLOCKING:
                            report['verdict'] = 'wave near' if before_hit is not None else 'wave after'
                        proposal = wave_proposal(earlier, point, wave, active, hostiles, dead, previous)
                    tag = 'map' if wave.map_wide else 'creature'
                    meet_label = row_label(meet) if meet and not wave.map_wide else None
                    values = yd, wave.entry, wave.group, f'{tag}:{wave.summoner}', meet_label, proposal
                report.update(zip(WAVE_COLUMNS, values))
            yield report
        stand = S._live_stand(steps, key) if point is not None else None
        if point is not None and kind != 'rest' and (kind in S.POINT_KINDS or kind in ('pull', 'boss')):
            previous = stand or point
        elif walks_already and result == 'good':
            previous = point
        if summons is not None and point is not None and (stand is not None or kind in S.MOVE_KINDS + ('rest', 'hold')):
            earlier.append((key, stand or point))


def summary(plan, rows, *, steps=None):
    blockers = []
    for row in rows:
        key = row['leg'], row['seq']
        result = row['verdict']
        if result == 'wave' or (result in BLOCKING and (steps is None or steps[key]['kind'] == 'rest')):
            blockers.append(f'{row_label(key)} {result}')
    status = ', '.join(blockers) if blockers else 'ready to switch on'
    kinds = 'rest/hold' if steps is not None else 'rest'
    return f'{plan}\t{len(rows)} {kinds} rows\t{status}'


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--plan', help='check one shipped plan by name')
    parser.add_argument('--faction', choices=('horde', 'alliance'), default=S.DEFAULTS['faction'],
                        help='apply faction-specific route rows (default: %(default)s)')
    parser.add_argument('--ignore-entries', default='', help='comma-separated entries to ignore in addition to map defaults')
    summons_options = parser.add_mutually_exclusive_group()
    summons_options.add_argument('--summons', metavar='FILE',
                                 help=f"check waves from a TSV with header {' '.join(SUMMON_HEADER)} "
                                      'and summoners tagged creature:ID or map:ID')
    summons_options.add_argument('--summons-query', action='store_true',
                                 help='print read-only export SQL for shipped maps. Check that your world database uses '
                                      'summonerType 0 for creature entries and 2 for map IDs before running it')
    args = parser.parse_args(argv)
    from test_plan_rows_forever import shipped

    if args.summons_query:
        print(summons_query(map_id for _, map_id in shipped().values()))
        return 0
    summons = None
    if args.summons is not None:
        try:
            summons = read_summons(args.summons)
        except (OSError, ValueError, csv.Error) as exc:
            parser.error(f'--summons {args.summons}: {exc}')
    try:
        extra_ignores = {int(entry) for entry in args.ignore_entries.split(',') if entry.strip()}
    except ValueError:
        parser.error('--ignore-entries expects comma-separated integers')
    plans = [args.plan] if args.plan else sorted(shipped())
    print(f'Straight lines and no sight checks. Route faction: {args.faction}.', file=sys.stderr)
    columns = COLUMNS + WAVE_COLUMNS if summons is not None else COLUMNS
    writer = csv.DictWriter(sys.stdout, columns, delimiter='\t', lineterminator='\n')
    writer.writeheader()
    for name in plans:
        plan, map_id, steps, units = S.load_plan_migrations(name)
        spawns = S.read_spawns_tsv(S.DATA, map_id)
        formations = S.read_formations_tsv(S.DATA, map_id)
        ignore_entries = extra_ignores.union(MAP_OPTIONS.get(map_id, {}).get('neutral', ()))
        waves = summons.get(map_id, ()) if summons is not None else None
        rows = list(rest_rows(plan, steps, units, spawns, formations, args.faction, ignore_entries=ignore_entries,
                              summons=waves))
        for row in rows:
            writer.writerow({key: f'{value:.1f}' if isinstance(value, float) else value for key, value in row.items()})
        print(summary(plan, rows, steps=steps if summons is not None else None), file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.exit(main())
