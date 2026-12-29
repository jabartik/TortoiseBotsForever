#!/usr/bin/env python3
"""Judge a player-led dungeon from saved JSONL recordings."""

import argparse
from bisect import bisect_left, bisect_right
from collections import defaultdict, deque
from dataclasses import dataclass, field
from datetime import datetime, timedelta
import gzip
from itertools import chain
import json
import math
from pathlib import Path
import re
import statistics
import sys


CLIENT_STEP = 1500
IDLE_WINDOW = 20_000
RAISE_LIMIT = 360_000
SHORT_SILENCE = 2_500
LONG_SILENCE = 6_000
NON_RAISING_CLASSES = {'hunter', 'mage', 'rogue', 'warlock', 'warrior'}
RESURRECTION_SPELL_IDS = {
    2006, 2010, 10880, 10881, 20770,
    7328, 10322, 10324, 20772, 20773,
    2008, 20609, 20610, 20776, 20777,
    20484, 20739, 20742, 20747, 20748,
}
DEATH_EVENTS = {'death', 'unit_died', 'unit_death', 'party_kill'}
RELEASE_EVENTS = {'release', 'release_spirit', 'spirit_release'}
ITEM_ACTIONS = {
    'anti-venom', 'boss protection potion', 'dark rune', 'drink', 'food', 'free action potion', 'goblin sapper',
    'healing potion', 'healthstone', 'hearthstone', 'mana potion', 'oil of immolation', 'rocket boots',
    'stoneshield potion', 'thistle tea', 'use bandage', 'use consumable', 'use trinket', 'whipper root tuber',
}
ROLE_LABELS = {'tank': 'tank', 'heal': 'healer', 'dps': 'damage bot'}
RULE_NAMES = ['No wipe', 'All bosses', 'Tank', 'Nobody left', 'Raise']
CHAT_ORDER = re.compile(
    r'(?:^|\btortoisebots:\s*)(stay|follow|free|guard)(?:\s+(.+?))?:\s*ok\b', re.IGNORECASE)
ADDON_ORDER = re.compile(r'\btbm:action_ack\|(stay|follow|free|guard)\|([^|]*)\|', re.IGNORECASE)
CAST_WINDOW = 1000
CAST_ROWS = {'spell_start', 'spell_go', 'spell_cast_success'}
HELPER_WINDOW = 8000
TARGET_SAMPLE = 1000
TARGET_HOLD = 4000


def rows(path):
    opener = gzip.open if str(path).endswith('.gz') else open
    with opener(path, 'rt', encoding='utf-8', errors='replace') as stream:
        for line in stream:
            try:
                row = json.loads(line)
                yield row if isinstance(row, dict) else None
            except ValueError:
                yield None


def ms(seconds):
    return round(seconds * 1000)


def xyz(unit):
    return unit['x'], unit['y'], unit['z']


def bot_position(unit):
    pos = tuple(unit.get(axis) for axis in ('x', 'y', 'z'))
    return pos if None not in pos else None


def bot_dead(unit):
    health = unit.get('hp_pct'), unit.get('hp')
    if unit.get('dead') or unit.get('ghost') or unit.get('released') or 0 in health:
        return True
    if unit.get('dead') is False or any(value is not None for value in health):
        return False
    return None


def player_sample(row):
    return isinstance(row.get('me'), dict)


def name(value):
    return (value or '').casefold()


def event_time(row):
    return datetime.fromisoformat(row['time'].replace('Z', '+00:00'))


def load_plan(plan):
    sys.dont_write_bytecode = True
    sys.path.append(str(Path(__file__).resolve().parents[1] / 'forever' / 'tools'))
    from plan_scout import load_plan_migrations

    _, map_id, steps, _ = load_plan_migrations(plan)
    return map_id, {step['entry'] for step in steps.values() if step['kind'] == 'boss' and step['entry'] > 0}


@dataclass
class Sighting:
    time: int
    guid: str
    pos: tuple
    rank: tuple = (math.inf, math.inf)
    match: tuple | None = None

    def consider(self, trace, at, mob):
        distance = math.dist(self.pos, xyz(mob))
        if distance > 10:
            return
        rank = distance, abs(self.time - at)
        key = trace, mob['g']
        if rank < self.rank:
            self.rank, self.match = rank, key
        elif rank == self.rank and key != self.match:
            self.match = None


@dataclass
class Trace:
    start: int
    end: int
    cadence: float
    entered_from_outside: bool = False
    party: list = field(default_factory=list)
    kills: list = field(default_factory=list)
    gaps: list = field(default_factory=list)
    activity: dict = field(default_factory=lambda: defaultdict(set))
    member_records: set = field(default_factory=set)
    life: list = field(default_factory=list)
    mob_targets: dict = field(default_factory=lambda: defaultdict(list))


def client_context(path):
    first, maps, fighting = {}, [], []
    for row in rows(path):
        if row is None or not player_sample(row):
            continue
        if not first:
            first = row
        at, me = ms(row['t']), row['me']
        map_id = me.get('map')
        if map_id is not None and (not maps or maps[-1][1] != map_id):
            maps.append((at, map_id))
        if any(unit.get('c') and bot_dead(unit) is False
               for unit in (me, *row.get('bots', {}).values()) if isinstance(unit, dict)):
            fighting.append(at)
    return first, sorted(maps), sorted(fighting)


def read_trace(path, map_id, sightings, times, client_maps):
    stream = rows(path)
    header = next(stream, None)
    if not header or header.get('k') != 'header' or header.get('schema') != 'bt-trace':
        return None, []
    start = ms(header['start_unix'])
    trace = Trace(start, start, 1.5 * header['interval_ms'])
    header_map = header.get('map')
    server_maps = [(start + row['t'], row['map']) for row in rows(path)
                   if row and row.get('k') in ('frame', 'event', 'map') and row.get('map') is not None]
    server_maps.sort(key=lambda change: change[0])
    previous_frame = None
    seen_maps = set()
    last_record = start
    complete = False
    clean = True
    lines = 1
    member_guids = set()
    alive = {}
    for row in stream:
        if row is None or complete:
            clean = False
            continue
        kind = row.get('k')
        if kind != 'end':
            lines += 1
        if kind not in ('frame', 'party', 'event', 'action', 'end'):
            continue
        at = start + row['t']
        if kind == 'end':
            complete = True
            counters = row.get('counters', {})
            clean = clean and not (counters.get('dropped') or counters.get('truncated'))
            clean = clean and counters.get('records', lines) == lines
        if kind == 'party':
            trace.party.append((at, name(row['name']), row['role'], row['g'], str(row.get('class', '')).casefold()))
            member_guids.add(row['g'])
        if previous_frame is None:
            map_now = header_map
            for changes in (server_maps, client_maps):
                index = bisect_right(changes, at, key=lambda change: change[0])
                if index:
                    map_now = changes[index - 1][1]
                    break
            if kind == 'frame' and map_now is not None:
                seen_maps.add(map_now)
            if map_now != map_id:
                continue
        last_record = max(last_record, at)
        if kind == 'frame':
            if previous_frame is None:
                trace.start = at
                client_map_until = min(at, server_maps[0][0]) if server_maps else at
                trace.entered_from_outside = (bool(seen_maps - {map_id}) or any(
                    start <= when < until and observed_map != map_id
                    for changes, until in ((server_maps, at), (client_maps, client_map_until))
                    for when, observed_map in changes))
            elif at - previous_frame > trace.cadence:
                trace.gaps.append((previous_frame, at))
            previous_frame = at
            if row['bots']:
                trace.member_records.add(at)
            for bot in row['bots']:
                if bot.get('cs'):
                    trace.activity[bot['g']].add(at)
                if 'al' in bot and alive.get(bot['g']) != bot['al']:
                    alive[bot['g']] = bot['al']
                    trace.life.append((at, bot['g'], bot['al']))
            mobs = row.get('mobs', ())
            for mob in mobs:
                mob_guid = name(mob.get('g'))
                if mob_guid:
                    target_guid = name(mob.get('tg')) if mob.get('tg') else None
                    trace.mob_targets[mob_guid].append((at, target_guid))
            for index in range(bisect_left(times, at - 2000), bisect_right(times, at + 2000)):
                for mob in mobs:
                    sightings[index].consider(path, at, mob)

        elif kind == 'party':
            trace.member_records.add(at)
        elif kind == 'event':
            actor = row.get('a')
            if actor in member_guids or row.get('b') in member_guids:
                trace.member_records.add(at)
            if row.get('ev') == 'death' and actor in member_guids:
                alive[actor] = False
                trace.life.append((at, actor, False))
            if row.get('ev') == 'boss_kill':
                trace.kills.append((at, row.get('n'), (path, actor)))
        elif kind == 'action':
            last_action = start + row.get('tl', row['t'])
            trace.member_records.update((at, last_action))
            if row.get('res') == 'OK' and row.get('name') in ITEM_ACTIONS:
                trace.activity[row['g']].update((at, last_action))
    if previous_frame is None:
        return None, sorted(seen_maps or ({header_map} if header_map is not None else set()))
    trace.end = last_record
    trace.party = [member for member in trace.party if member[0] <= trace.end]
    if trace.end - previous_frame > trace.cadence:
        trace.gaps.append((previous_frame, trace.end))
    if not complete or not clean:
        trace.gaps.append((trace.start, trace.end))
    return trace, []


def clock(value):
    if not re.fullmatch(r'\d{2}:\d{2}:\d{2}', value):
        raise argparse.ArgumentTypeError('use HH:MM:SS')
    try:
        return datetime.strptime(value, '%H:%M:%S').time()
    except ValueError as error:
        raise argparse.ArgumentTypeError('use HH:MM:SS') from error


def time_window(start, end, zone, after, before):
    if not (after or before):
        return start, end
    first = datetime.fromtimestamp(start / 1000, zone)
    last = datetime.fromtimestamp(end / 1000, zone)
    if after and not before:
        day = last if last.date() != first.date() and after <= last.time() else first
        return ms(datetime.combine(day.date(), after, zone).timestamp()), end
    if before and not after:
        day = last if before < first.time() else first
        return start, ms(datetime.combine(day.date(), before, zone).timestamp()) + 999
    offset = 1 if before < after else 0
    windows = []
    for i in range(-offset, (last.date() - first.date()).days + 1):
        day = first.date() + timedelta(days=i)
        low = ms(datetime.combine(day, after, zone).timestamp())
        high = ms(datetime.combine(day + timedelta(days=offset), before, zone).timestamp()) + 999
        windows.append((low, high))
    return max(windows, key=lambda bounds: min(end, bounds[1]) - max(start, bounds[0]))


def trace_gaps(traces, unknown, low, high):
    covered = low
    for trace in traces:
        if trace.end < low or trace.start > high:
            continue
        if trace.start - covered > trace.cadence:
            yield covered, trace.start
        for before, after in trace.gaps:
            if before < high and after > low:
                yield max(low, before), min(high, after)
        covered = max(covered, trace.end)
    if unknown or not traces:
        yield low, high
    elif high - covered > traces[-1].cadence:
        yield covered, high


def server_silences(traces, low, high):
    records = sorted({at for trace in traces for at in trace.member_records if low < at < high})
    before = low
    for at in chain(records, (high,)):
        if at - before >= SHORT_SILENCE:
            yield before, at
        before = at


@dataclass
class Findings:
    count: int = 0
    first: list = field(default_factory=list)

    def add(self, at, who, reason):
        self.count += 1
        if len(self.first) < 3:
            self.first.append((at, who, reason))


def result(status, findings=None, **fields):
    return dict(status=status, places=findings.first if findings else [], **fields)


def checked(findings, unknown, **fields):
    status = 'FAIL' if findings.count else ('NOT SEEN' if unknown else 'PASS')
    return result(status, findings if findings.count else unknown, **fields)


def score_bosses(expected, traces, gap, low, high):
    killed = {entry for trace in traces for at, entry, _ in trace.kills if low <= at <= high and entry in expected}
    missing = Findings()
    for entry in sorted(expected - killed):
        message = 'kill not recorded during a trace gap' if gap is not None else 'no boss kill recorded'
        missing.add(gap if gap is not None else high, f'boss {entry}', message)
    status = 'NOT SEEN' if not expected or missing.count and gap is not None else 'FAIL' if missing.count else 'PASS'
    return result(status, missing, killed=len(killed), expected=len(expected))


def is_damage(row):
    kind = name(row.get('kind'))
    return (row.get('party') is True and row.get('amount', 0) > 0
            and (kind == 'melee' or kind.endswith('_damage')))


def is_attack(kind):
    return kind in ('melee', 'damage', 'swing_missed') or kind.endswith(('_damage', '_missed'))


def combat_identity(path, first_client, bots):
    me = first_client.get('me', {})
    known = name(me.get('name'))
    guid = name(me.get('guid'))
    zone = None
    candidates = set()
    for row in rows(path):
        if row is None:
            continue
        if zone is None and row.get('time'):
            zone = event_time(row).tzinfo
        if known or guid:
            break
        if is_damage(row) or row.get('kind') in RELEASE_EVENTS:
            names = {name(row.get(key)) for key in ('source', 'target')}
            candidates.update(names - bots - {''})
    if not known and not guid:
        if 'player' in candidates or len(candidates) != 1:
            known = 'player'
        else:
            known = candidates.pop()
    return known, guid, zone


@dataclass
class Pull:
    at: int
    target: str
    hit: int | None = None
    cast: object = None
    mob: str | None = None


def make_timeline(events):
    times, values, state = [], [], False
    for at, value in sorted(events, key=lambda item: item[0]):
        if value == state:
            continue
        times.append(at)
        values.append(value)
        state = value
    return times, values


def timeline_state(timeline, at):
    times, values = timeline
    index = bisect_right(times, at) - 1
    return values[index] if index >= 0 else False


def alive_transitions(events):
    seen_dead = False
    alive = []
    for at, dead in sorted(events, key=lambda item: item[0]):
        if dead:
            seen_dead = True
        elif seen_dead:
            alive.append((at, False))
            seen_dead = False
    return alive


def tank_order_state(tank, text):
    match = CHAT_ORDER.search(text)
    if match:
        verb = match.group(1).casefold()
        target = name(match.group(2).strip()) if match.group(2) else ''
        if target and target != tank:
            return None
        return verb == 'stay'
    match = ADDON_ORDER.search(text)
    if match:
        verb = match.group(1).casefold()
        scope = match.group(2).casefold()
        if scope.startswith('bot:'):
            target = name(scope[4:])
            if target and target != tank:
                return None
        return verb == 'stay'
    return None


def client_tank_state(path, tank):
    stay_events, dead_events, player_guids = [], [], set()
    if not path:
        return stay_events, dead_events, player_guids
    for row in rows(path):
        if not row:
            continue
        if tank and isinstance(row.get('chat'), str) and row.get('t') is not None:
            state = tank_order_state(tank, row['chat'])
            if state is not None:
                stay_events.append((ms(row['t']), state))
        if not player_sample(row):
            continue
        me = row['me']
        if isinstance(me.get('guid'), str) and me['guid']:
            player_guids.add(name(me['guid']))
        if not tank or not isinstance(row.get('bots'), dict):
            continue
        at = ms(row['t'])
        for bot, unit in row['bots'].items():
            if name(bot) == tank and isinstance(unit, dict):
                dead = bot_dead(unit)
                if dead is not None:
                    dead_events.append((at, dead))
    return stay_events, dead_events, player_guids


def trace_tank_state(traces, tank):
    party_guids, tank_guids, dead_events, mob_targets = set(), set(), [], {}
    for trace in traces:
        for at, bot, role, guid, _ in trace.party:
            guid_name = name(guid)
            party_guids.add(guid_name)
            if tank and role == 'tank' and bot == tank:
                tank_guids.add(guid_name)
        for at, guid, alive in trace.life:
            if name(guid) in tank_guids:
                dead_events.append((at, not alive))
        for mob, history in trace.mob_targets.items():
            mob_targets.setdefault(name(mob), []).extend(history)
    for history in mob_targets.values():
        history.sort(key=lambda item: item[0])
    return party_guids, tank_guids, dead_events, mob_targets


def enemy_mob(target, mob_targets, enemy_mobs):
    if target in mob_targets:
        return target
    mapped = name(enemy_mobs.get(target)) if enemy_mobs else ''
    return mapped if mapped in mob_targets else None


def target_held(history, index, tank_guids, start, limit, high, max_gap):
    if limit > high:
        return False
    gap = max(max_gap, TARGET_SAMPLE)
    previous = start
    for when, target in history[index:]:
        if when > high:
            break
        if when - previous > gap or target not in tank_guids:
            return False
        previous = when
        if when >= limit:
            return True
    return False


def tank_target_time(history, tank_guids, at, high, damage=None, max_gap=0):
    index = bisect_right(history, at, key=lambda item: item[0])
    if index and history[index - 1][1] in tank_guids:
        when = history[index - 1][0]
        if at - when <= TARGET_SAMPLE:
            limit = at + TARGET_HOLD
            if damage is not None and damage <= limit:
                return at
            if target_held(history, index, tank_guids, when, limit, high, max_gap):
                return at
        left = False
        for when, target in history[index:]:
            if when > high:
                break
            if target in tank_guids:
                if left:
                    return when
            else:
                left = True
        return None
    for when, target in history[index:]:
        if when > high:
            break
        if target in tank_guids:
            return when
    return None


def helper_only(history, at, party_guids, tank_guids, player_guids):
    if not history:
        return False
    index = bisect_right(history, at, key=lambda item: item[0])
    observations = [history[index - 1][1]] if index else []
    for when, target in history[index:]:
        if when > at + HELPER_WINDOW:
            break
        observations.append(target)
    guard = (party_guids - tank_guids) | player_guids
    saw_helper = saw_guard = False
    for target in observations:
        if not target:
            continue
        if target in guard:
            saw_guard = True
        elif target in party_guids or target in player_guids:
            continue
        else:
            saw_helper = True
    return saw_helper and not saw_guard


def score_tank(path, player, player_guid, tank, bots, deaths, start, low, high, fighting,
               client=None, traces=(), enemy_mobs=None):
    findings, unknown = Findings(), Findings()
    pulls = []
    pending = defaultdict(list)
    last_damage = {}
    last_event = {}
    strikes = defaultdict(list)
    combat_dead_events = []
    prev_at = None
    missing_numbers = 0
    stay_events, client_dead_events, player_guids = client_tank_state(client, tank)
    party_guids, tank_guids, trace_dead_events, mob_targets = trace_tank_state(traces, tank)
    max_gap = max((trace.cadence for trace in traces), default=0)
    if player_guid:
        player_guids.add(name(player_guid))
    tank_ids = set(tank_guids)
    recorded_casts = {}
    fallback_groups = {}
    next_group = 0
    for at, row, gap, omitted in timed_combat(path, fighting):
        if row is None:
            if not unknown.count:
                unknown.add(low, 'combat log', 'unreadable record')
            continue
        if at < start:
            continue
        if gap and prev_at is not None and max(at, prev_at) >= low - 4000 and (at <= high or prev_at < high):
            unknown.add(max(low, min(at, prev_at)), 'combat log', 'gap in combat events')
        if low <= at <= high and prev_at is not None and low <= prev_at:
            missing_numbers += omitted
        prev_at = at
        if at > high:
            break
        kind = row.get('kind')
        source, target_name = name(row.get('source')), name(row.get('target'))
        source_guid, target = name(row.get('source_guid')), name(row.get('target_guid'))
        if source_guid:
            last_event[source_guid] = at
        if target:
            last_event[target] = at
        source_is_tank = bool(tank and source == tank) or bool(source_guid and source_guid in tank_ids)
        target_is_tank = bool(tank and target_name == tank) or bool(target and target in tank_ids)
        if source_is_tank and source_guid:
            tank_ids.add(source_guid)
        if target_is_tank and target:
            tank_ids.add(target)
        if tank:
            if kind in DEATH_EVENTS:
                if target_is_tank or (not target and source_is_tank):
                    combat_dead_events.append((at, True))
            elif source_is_tank:
                combat_dead_events.append((at, False))
        from_player = (player and source == player) or (player_guid and source_guid == player_guid)
        to_player = (player and target_name == player) or (player_guid and target == player_guid)
        if from_player and source_guid:
            player_guids.add(source_guid)
        if to_player and target:
            player_guids.add(target)
        if from_player and name(kind) in CAST_ROWS and row.get('spell_id') is not None:
            recorded_casts[row['spell_id']] = next_group
            next_group += 1
        if kind in DEATH_EVENTS:
            enemy = target or source_guid
            if enemy:
                deaths.setdefault(enemy, []).append(at)
                pending.pop(enemy, None)
        if (tank and is_damage(row) and target_is_tank and not source_is_tank
                and source not in bots and source != player and source_guid != player_guid):
            enemy_key = source_guid or source
            if enemy_key:
                strikes[enemy_key].append(at)
        if not target or not is_damage(row) or target_name in bots or to_player:
            continue
        spell_id = row.get('spell_id')
        periodic = name(kind).startswith(('periodic_', 'spell_periodic_'))
        if from_player and spell_id is not None:
            cast_key = recorded_casts.get(spell_id)
            if cast_key is None:
                state = fallback_groups.get(spell_id)
                if periodic and state is not None:
                    state['targets'].add(target)
                    cast_key = state['key']
                elif periodic:
                    cast_key = None
                elif state is None or at - state['first'] > CAST_WINDOW or target in state['targets']:
                    cast_key = next_group
                    next_group += 1
                    fallback_groups[spell_id] = {'first': at, 'key': cast_key, 'targets': {target}}
                else:
                    state['targets'].add(target)
                    cast_key = state['key']
        else:
            cast_key = None
        previous_hit = last_damage.get(target, -math.inf)
        if from_player and not (periodic and cast_key is None) and low <= at and at - previous_hit > 4000:
            key = cast_key if cast_key is not None else ('single', len(pulls))
            pull = Pull(at, target, cast=key)
            pulls.append(pull)
            pending[target].append(pull)
        if source_is_tank:
            for pull in pending.pop(target, []):
                pull.hit = at
        last_damage[target] = at

    stay_timeline = make_timeline(stay_events)
    client_dead = make_timeline(client_dead_events)
    trace_dead = make_timeline(trace_dead_events)
    combat_dead_events.extend(alive_transitions(trace_dead_events))
    combat_dead_events.extend(alive_transitions(client_dead_events))
    combat_dead = make_timeline(combat_dead_events)
    for times in strikes.values():
        times.sort()

    def is_dead(at):
        return any(timeline_state(timeline, at) for timeline in (client_dead, trace_dead, combat_dead))

    tank_dead = tank_stay = 0
    counted = []
    for pull in pulls:
        if is_dead(pull.at):
            tank_dead += 1
        elif timeline_state(stay_timeline, pull.at):
            tank_stay += 1
        else:
            counted.append(pull)
    pulls = counted
    for pull in pulls:
        pull.mob = enemy_mob(pull.target, mob_targets, enemy_mobs)
        candidates = [pull.hit] if pull.hit is not None else []
        if pull.mob and tank_guids:
            at = tank_target_time(mob_targets[pull.mob], tank_guids, pull.at, high, pull.hit, max_gap)
            if at is not None:
                candidates.append(at)
        strike_list = strikes.get(pull.target, ())
        index = bisect_left(strike_list, pull.at)
        if index < len(strike_list) and strike_list[index] <= high:
            candidates.append(strike_list[index])
        if candidates:
            pull.hit = min(candidates)

    groups = {}
    for pull in pulls:
        groups.setdefault(pull.cast, []).append(pull)
    on_helpers = 0
    for members in groups.values():
        for pull in members:
            if pull.mob and helper_only(mob_targets[pull.mob], pull.at, party_guids, tank_guids, player_guids):
                on_helpers += 1
                break

    quick = never = unresolved = 0
    covered_until = min(high, prev_at) if prev_at is not None else low
    delays = []
    group_delays = {}
    for death_times in deaths.values():
        death_times.sort()
    for pull in pulls:
        death_times = deaths.get(pull.target, [])
        index = bisect_left(death_times, pull.at)
        death = death_times[index] if index < len(death_times) and death_times[index] <= high else math.inf
        if death - pull.at <= 5000:
            quick += 1
        elif covered_until - pull.at < 5000:
            unknown.add(pull.at, 'tank', 'recording ends before the five-second death check')
        elif pull.hit is None and death == math.inf and last_event[pull.target] - pull.at <= 5000:
            unresolved += 1
        else:
            delay = math.inf if pull.hit is None or pull.hit > death else pull.hit - pull.at
            group_delays.setdefault(pull.cast, []).append(delay)
            if delay == math.inf:
                never += 1
                findings.add(pull.at, 'tank', 'never hit the enemy')
            elif delay > 4000:
                findings.add(pull.at, 'tank', f'first hit after {delay / 1000:g} s')
    for values in group_delays.values():
        delays.append(statistics.median(values))
    median = statistics.median(delays) if delays else None
    if covered_until < high:
        unknown.add(covered_until, 'combat log', 'missing final combat records')
    if unresolved * 10 > len(pulls):
        unknown.add(low, 'tank', 'over 10% of openers are unresolved')
    elif unresolved:
        unknown.add(low, 'tank', 'unresolved tank openers')
    if not tank or len(delays) < 10 or unknown.count:
        status = 'NOT SEEN'
        if not unknown.count:
            reason = 'tank role is missing or ambiguous' if not tank else 'fewer than ten measured openers'
            unknown.add(low, 'tank', reason)
    else:
        status = 'FAIL' if never or median > 4000 else 'PASS'
    median_text = 'na' if median is None else 'never' if median == math.inf else str(median / 1000)
    tank_rule = result(status, unknown if unknown.count else findings, count=len(delays),
                       median=median / 1000 if median not in (None, math.inf) else None,
                       median_text=median_text, never=never, unresolved=unresolved, quick_deaths=quick,
                       tank_dead=tank_dead, tank_stay=tank_stay, on_helpers=on_helpers)
    return tank_rule, missing_numbers


def timed_combat(path, fighting=None):
    # fighting: the times the client showed a fight. None (the live checks): every missing number is a gap.
    previous_at = previous_seq = None
    for row in rows(path):
        if row is None:
            yield None, None, True, 0
            continue
        at, seq = ms(event_time(row).timestamp()), row.get('seq')
        missing = seq - previous_seq - 1 if seq is not None and previous_seq is not None else 0
        elapsed = at - previous_at if previous_at is not None else 0
        gap = elapsed < 0 or missing < 0
        if fighting is None:
            gap = gap or missing > 0
        elif missing > 0 and elapsed > CLIENT_STEP:
            gap = bisect_left(fighting, previous_at) < bisect_right(fighting, at)
        yield at, row, gap, missing if not gap and elapsed <= CLIENT_STEP and missing > 0 else 0
        previous_at, previous_seq = at, seq


@dataclass
class Fight:
    party: dict
    first: tuple | None = None
    joined: dict = field(default_factory=dict)
    enemies: dict = field(default_factory=dict)
    deaths: set = field(default_factory=set)
    roster: set = field(default_factory=set)
    dead_at_start: set | None = None

    def label(self, unit):
        if isinstance(unit, str):
            return self.party.get(unit, 'bot')
        return self.enemies.setdefault(unit, f'enemy {len(self.enemies) + 1}')

    def attack(self, source, target):
        self.join(source)
        self.join(target)
        if self.first is None:
            self.first = source, target

    def join(self, unit):
        self.joined[unit] = self.label(unit)

    def describe(self, bots, members):
        opening = 'first attack not seen'
        if self.first:
            attacker, target = self.first
            opening = f'first recorded attack by {self.joined[attacker]} on {self.joined[target]}'
        joined = ', '.join(label for unit, label in self.joined.items() if unit not in (self.first or ()))
        mana = ', '.join(f"{unit['mp']:g}%" for bot, unit in bots.items()
                         if members.get(bot, (0, ''))[1] == 'heal' and unit.get('mp') is not None)
        return (f"player and all bots died ({opening}, joined {joined or 'none recorded'}, "
                f"healer mana {mana or 'not seen'})")


@dataclass
class Recovery:
    release: int | None = None
    cast: int | None = None
    gap: bool = False


@dataclass
class Death:
    start: int
    observed: bool
    known_release: bool = True
    expired: bool = False
    recovery: Recovery = field(default_factory=Recovery)

    def released_in_time(self):
        return self.recovery.release is not None and self.recovery.release <= self.start + RAISE_LIMIT


class Raises:
    def __init__(self):
        self.death = None
        self.raised = 0
        self.runbacks = Findings()
        self.failed = Findings()
        self.unknown = Findings()

    def observe(self, at, me, previous, evidence):
        dead = bot_dead(me)
        if dead is None:
            self.interrupt()
            return
        if self.death is None and dead:
            self.death = Death(at, previous is not None)
        death = self.death
        if death is None:
            return
        recovery = death.recovery
        recovery.gap |= evidence.gap
        if recovery.release is None:
            recovery.release = evidence.release
            if recovery.release is None and (me.get('released') or me.get('ghost')):
                recovery.release = at
        if evidence.cast is not None:
            recovery.cast = evidence.cast
        bot_raise = recovery.cast is not None and (recovery.release is None or recovery.cast >= recovery.release)
        if dead:
            death.known_release &= any(isinstance(me.get(key), bool) for key in ('released', 'ghost'))
        if not dead and bot_raise and death.observed and at <= death.start + RAISE_LIMIT:
            self.raised += 1
        elif not dead or at >= death.start + RAISE_LIMIT:
            if not death.expired and not death.released_in_time():
                if death.known_release and (dead or (death.observed and not recovery.gap)):
                    self.failed.add(death.start, 'player', 'no bot raise within six minutes')
                else:
                    self.unknown.add(death.start, 'player', 'no confirmed bot raise and release evidence is incomplete')
            death.expired = True
        if not dead:
            if recovery.release is not None and not bot_raise and not recovery.gap:
                self.runbacks.add(at, 'player', 'returned after release')
            self.death = None

    def interrupt(self):
        if self.death and not (self.death.expired or self.death.released_in_time()):
            self.unknown.add(self.death.start, 'player', 'death without a recorded bot raise or release')
        self.death = None

    def result(self, gap):
        self.interrupt()
        answer = checked(self.failed, gap or (self.unknown if self.unknown.count else None),
                         raises=self.raised, runbacks=self.runbacks.count)
        if answer['status'] == 'PASS' and not self.raised:
            answer['status'] = 'NOT NEEDED'
        if not answer['places']:
            answer['places'] = self.runbacks.first
        return answer


class ClientCombat:
    def __init__(self, path, player, guid, members, low, fighting):
        self.events = timed_combat(path, fighting)
        self.next = next(self.events, None)
        self.player, self.guid = player, guid
        self.party = {'player': 'player', **{bot: ROLE_LABELS.get(role, 'bot') for bot, (_, role) in members.items()}}
        self.guids = {}
        self.fight = Fight(self.party)
        self.low = low

    def party_unit(self, label, guid):
        if (self.player and label == self.player) or (self.guid and guid == self.guid):
            unit = 'player'
        else:
            unit = label if label in self.party else self.guids.get(guid)
        if unit and guid:
            self.guids[guid] = unit
        return unit

    def through(self, at, previous, bots, before_bots):
        acted = set()
        life = []
        evidence = Recovery()
        attacked = False
        while self.next and (self.next[0] is None or self.next[0] <= at):
            when, row, gap, _ = self.next
            self.next = next(self.events, None)
            if when is None:
                evidence.gap = True
                continue
            source_name, target_name = name(row.get('source')), name(row.get('target'))
            source_guid, target_guid = name(row.get('source_guid')), name(row.get('target_guid'))
            source = self.party_unit(source_name, source_guid)
            target = self.party_unit(target_name, target_guid)
            if when < self.low or (previous is not None and when <= previous):
                continue
            evidence.gap |= gap
            kind = name(row.get('kind'))
            if target and target != 'player' and kind in DEATH_EVENTS:
                life.append((when, target, False))
            if kind in RELEASE_EVENTS and 'player' in (source, target):
                evidence.release = when if evidence.release is None else min(evidence.release, when)
            request = kind == 'resurrect_request'
            completed_raise = kind == 'spell_go' and row.get('spell_id') in RESURRECTION_SPELL_IDS
            offer = (target == 'player' and (request or completed_raise)
                     or request and not (target_name or target_guid))
            if offer and source and source != 'player':
                caster = before_bots if previous is not None and when < at else bots
                if bot_dead(caster.get(source, {})) is False:
                    evidence.cast = when
            attack = is_attack(kind) and not kind.startswith('environmental_')
            direct_hit = (attack and row.get('amount', 0) > 0 and not kind.endswith('_missed')
                          and not kind.startswith(('periodic_', 'spell_periodic_')))
            active = direct_hit or request or kind in ('spell_heal', 'heal', 'spell_start', 'spell_go')
            if source and active:
                acted.add(source)
            if attack and bool(source) != bool(target) and row.get('party') is True:
                attacker = source or ('enemy', source_guid or source_name)
                defender = target or ('enemy', target_guid or target_name)
                if source_guid or source_name:
                    self.fight.attack(attacker, defender)
                    attacked = True
            elif self.fight.first and source and active:
                self.fight.join(source)
        return acted, evidence, attacked, life


def party_health(me, bots):
    """Return None when an unlabeled health value could change the result."""
    healthy = True
    for unit in (me, *bots.values()):
        percent = unit.get('hp_pct')
        if bot_dead(unit) or (percent is None and unit.get('hp') is None):
            return False
        if percent is None or not 0 <= percent <= 100:
            healthy = None
        elif percent < 90:
            return False
    return healthy


class PlayerActivity:
    def __init__(self):
        self.samples = []
        self.distance = 0.0
        self.last_fight = -math.inf

    def observe(self, at, step, fighting):
        if self.samples and at <= self.samples[-1][0]:
            self.samples.clear()
        self.distance += step
        if fighting:
            self.last_fight = at
        self.samples.append((at, self.distance))

    def describe(self, start):
        index = bisect_right(self.samples, start, key=lambda sample: sample[0]) - 1
        walked = self.distance - self.samples[max(0, index)][1]
        fought = self.last_fight >= start
        if walked >= 0.05:
            distance = f'{walked:.1f}'.removesuffix('.0')
            return f'player walked {distance} yd' + (' and fought' if fought else '')
        return 'player fought' if fought else 'player stood'


def score_client(path, members, combat, activity, trace_holes, silences, life, no_raise, wipe_from, low, high, max_gap):
    wipes, left, gaps, missing_bots = Findings(), Findings(), Findings(), Findings()
    stalled, action_gaps, health_gaps, position_gaps = Findings(), Findings(), Findings(), Findings()
    raises = Raises()
    still, inactive = {}, {}
    holes = deque(trace_holes)
    silences = deque(silences)
    if silences:
        action_gaps.add(silences[0][0], 'party', 'gap in bot activity records')
    life = deque(life)
    server_alive, dead_bots = {}, set()
    combat_deaths = {}
    skipped = 0
    saw_sample = False
    past_window = False
    previous = None
    wiping = False
    living_seconds = False
    walked = 0.0
    pause_anchor = None
    last_player_active = -math.inf
    player_activity = PlayerActivity()
    player_resting = False
    scan_from = min(low, wipe_from)
    for row in rows(path):
        if row is None:
            if not past_window and previous is not None:
                if previous[0] >= low:
                    gaps.add(previous[0], 'client log', 'unreadable player sample')
                raises.interrupt()
                previous = None
                still.clear()
                inactive.clear()
            continue
        if not player_sample(row):
            skipped += 1
            continue
        if past_window:
            continue
        at = ms(row['t'])
        if at < scan_from:
            continue
        if at > high:
            past_window = True
            continue
        in_window = at >= low
        me = row['me']
        if in_window and previous is None and at - low > max_gap and not gaps.count:
            gaps.add(low, 'client log', 'missing initial player samples')
        if previous is not None and not 0 < at - previous[0] <= max_gap:
            if previous[0] >= low or at - low > max_gap:
                gaps.add(max(low, previous[0]), 'client log', 'gap in player samples')
            raises.interrupt()
            previous = None
            still.clear()
            inactive.clear()
        before, before_me, before_bots = previous or (at, me, {})
        bots = {name(bot): unit for bot, unit in row['bots'].items() if isinstance(unit, dict)}
        units = {**bots, 'player': me}
        states = {member: bot_dead(unit) for member, unit in units.items()}
        player_alive = states['player'] is False
        before_player_alive = bot_dead(before_me) is False
        ready = {bot for bot, (joined, _) in members.items() if joined <= at}
        full_party = bool(bots) and ready <= bots.keys()
        known_party = full_party and None not in states.values()
        fighters = {member for member, unit in units.items() if states[member] is False and unit.get('c')}
        player_fighting = 'player' in fighters
        if wiping and (fighters or (known_party and all(dead is False for dead in states.values()))):
            wiping = False
            combat.fight = Fight(combat.party)
        fight = combat.fight
        if previous is None:
            fight.deaths.clear()
            fight.dead_at_start = None
        acted, recovery, attacked, life_changes = combat.through(at, before if previous else None, bots, before_bots)
        for member in ('player', *bots):
            if member in fighters:
                fight.join(member)
        before_units = {**before_bots, 'player': before_me} if previous else {}
        fight.roster.update(before_units, units)
        if fight.dead_at_start is None and known_party:
            fight.dead_at_start = {member for member, dead in states.items() if dead}
        if fight.dead_at_start:
            fight.dead_at_start.difference_update(member for member, dead in states.items() if dead is False)
        fight.deaths.update(member for member, dead in states.items()
                            if dead and bot_dead(before_units.get(member, {})) is not True)
        has_death = True in states.values()
        missing_member = has_death and not fight.roster <= units.keys()
        if (at >= wipe_from and known_party and has_death and not missing_member and not fighters and not wiping
                and (all(states.values()) or (fight.deaths and fight.roster <= fight.deaths | fight.dead_at_start))):
            wipes.add(at, 'party', fight.describe(bots, members))
            wiping = True
        was_fighting = any(unit.get('c') and bot_dead(unit) is False for unit in before_units.values())
        if not fighters and not attacked and not wiping and (player_alive or was_fighting):
            combat.fight = Fight(combat.party)

        if not in_window:
            previous = at, me, bots
            continue
        saw_sample = True
        combat_deaths.update((bot, when) for when, bot, _ in life_changes)
        raises.observe(at, me, previous if before >= low else None, recovery)
        if (not known_party or missing_member) and not missing_bots.count:
            missing_bots.add(at, 'party', 'missing party samples or life state')
        player_pos = xyz(me) if player_alive else None
        player_step = 0
        if player_alive and before_player_alive and me.get('map') == before_me.get('map'):
            player_step = math.dist(player_pos, xyz(before_me))
        player_activity.observe(at, player_step, player_fighting)

        while life and life[0][0] <= at:
            when, bot, alive = life.popleft()
            if not alive or server_alive.get(bot) is False:
                life_changes.append((when, bot, alive))
            server_alive[bot] = alive
        for bot, unit in bots.items():
            if states[bot] is not False:
                continue
            recovered = bot in before_bots and bot_dead(before_bots[bot])
            unconfirmed_death = bot in combat_deaths and combat_deaths[bot] < at and server_alive.get(bot) is True
            if recovered or unconfirmed_death:
                life_changes.append((at, bot, True))
        for when, bot, alive in sorted(life_changes, key=lambda change: (change[0], change[2] is False)):
            if alive:
                dead_bots.discard(bot)
                if combat_deaths.get(bot, math.inf) < when:
                    del combat_deaths[bot]
            else:
                dead_bots.add(bot)
            still.pop(bot, None)
            inactive.pop(bot, None)

        positions = {bot: bot_position(unit) for bot, unit in bots.items()
                     if bot not in dead_bots and server_alive.get(bot) is not False and states[bot] is False}
        if not position_gaps.count and any(pos is None for pos in positions.values()):
            position_gaps.add(at, 'party', 'missing bot position')
        crossed_silence = False
        while silences and silences[0][1] <= at:
            crossed_silence |= silences.popleft()[1] > before
        if crossed_silence:
            still.clear()
        server_silent = bool(silences) and silences[0][0] < at
        next_still = {}
        for bot, pos in positions.items():
            if server_silent or player_pos is None or pos is None or math.dist(player_pos, pos) <= 40:
                continue
            start, flagged = still.get(bot, (at, False))
            prior_pos = bot_position(before_bots.get(bot, {}))
            if prior_pos is None or math.dist(pos, prior_pos) >= (at - before) / 1000:
                start, flagged = at, False
            if at - start > IDLE_WINDOW and not flagged:
                reason = f'over 40 yd away and still for over 20 s while the {player_activity.describe(start)}'
                left.add(at, combat.party.get(bot, 'bot'), reason)
                flagged = True
            next_still[bot] = start, flagged

        while holes and holes[0][1] <= before:
            holes.popleft()
        trace_missing = bool(holes) and holes[0][0] < at
        if (trace_missing or recovery.gap) and not action_gaps.count:
            action_gaps.add(at, 'party', 'gap in bot activity records')
        if (not player_alive or not before_player_alive or me.get('map') != before_me.get('map')
                or trace_missing or server_silent or crossed_silence or recovery.gap):
            inactive.clear()
            pause_anchor = None
            player_resting = False
        else:
            if previous is None or pause_anchor is None:
                pause_anchor, last_progress, furthest = player_pos, at, 0.0
                last_player_active = -math.inf
                walked = 0.0
                departure = None
            distance = math.dist(player_pos, pause_anchor)
            if furthest is not None:
                walked += player_step
            if distance > 3:
                if furthest is None:
                    walked = distance
                pause_anchor, last_progress, furthest = player_pos, at, 0.0
            elif furthest is not None:
                # New ground within the radius can still be part of a slow walk.
                if distance > furthest:
                    last_progress, furthest = at, distance
                elif at - last_progress >= 3_000:
                    walked = 0.0
                    furthest = None
                    departure = at, player_pos, 0.0
            departed_at = None
            if departure is not None:
                candidate_at, candidate_pos, candidate_distance = departure
                if candidate_distance <= 3:
                    away = math.dist(player_pos, candidate_pos)
                    departure = (candidate_at, candidate_pos, away) if away > candidate_distance else (at, player_pos, 0.0)
                if walked > 15 and departure[2] > 3:
                    departed_at = departure[0]
            player_active = walked > 15 or player_fighting
            rested_before = previous is not None and player_resting
            player_resting = not player_active and (furthest is None or player_step == 0)
            wide_gap = at - before > CLIENT_STEP
            player_was_on_break = last_player_active < before
            if player_active:
                last_player_active = at
                departure = (at, player_pos, 0.0) if furthest is None else None
            party_healthy = full_party and positions.keys() == bots.keys() and party_health(me, bots)
            for bot in inactive.keys() - bots.keys():
                del inactive[bot]
            for bot, unit in bots.items():
                pos = positions.get(bot)
                if pos is None:
                    inactive.pop(bot, None)
                    continue
                times = activity.get(bot, ())
                acted_in_trace = bisect_right(times, at) > bisect_right(times, before)
                state = inactive.get(bot, (at, pos, False, -math.inf, at, False, False, -math.inf))
                start, origin, flagged, last_gain, last_activity, prior_health, prior_hold, health_unknown_until = state
                prior = before_bots.get(bot, {})
                prior_pos = bot_position(prior)
                recovering_before = (prior.get('sit') or rested_before) and before - last_gain <= 5_000
                if bot_dead(prior) is False and any(
                    prior.get(bar) is not None and unit.get(bar) is not None and unit[bar] > prior[bar]
                    for bar in ('mp', 'hp', 'hp_pct')
                ):
                    last_gain = at
                recovering = (unit.get('sit') or player_resting) and at - last_gain <= 5_000
                if bot not in before_bots or bot in acted or acted_in_trace or recovering or math.dist(pos, origin) > 3:
                    start, origin, flagged, last_activity = at, pos, False, at
                distance_to_player = math.dist(pos, player_pos)
                health = combat.party.get(bot) == 'healer' and distance_to_player <= 40 and party_healthy
                held_for_health = False if False in (prior_health, health) else prior_health and health
                # The first sample after a wide gap cannot establish when a break or recovery ended inside it.
                held_before_gap = wide_gap and (recovering_before or (
                    player_was_on_break and prior_pos is not None and math.dist(prior_pos, xyz(before_me)) <= 15))
                if prior_hold or held_for_health or held_before_gap:
                    start = last_activity = at
                if prior_hold is None or held_for_health is None:
                    health_unknown_until = at
                if departed_at is not None and start > departed_at:
                    start = max(departed_at, last_activity)
                if not player_active and distance_to_player <= 15:
                    start = at
                if not flagged and at - start > IDLE_WINDOW:
                    if at - health_unknown_until > IDLE_WINDOW:
                        player_did = player_activity.describe(start)
                        distance = f', {distance_to_player:.1f} yd away' if player_did == 'player stood' else ''
                        reason = f'idle for over 20 s{distance} while the {player_did}'
                        stalled.add(at, combat.party.get(bot, 'bot'), reason)
                        flagged = True
                    elif not health_gaps.count:
                        health_gaps.add(at, 'healer', 'client health unit is unknown')
                inactive[bot] = (start, origin, flagged, last_gain, last_activity, health, held_for_health,
                                 health_unknown_until)

        if previous and player_alive and before_player_alive and before_bots.keys() & bots.keys():
            living_seconds = True
        still = next_still
        previous = at, me, bots
        no_raise = no_raise and bots.keys() <= members.keys()

    if previous is None or high - previous[0] > max_gap:
        gaps.add(previous[0] if previous else low, 'client log', 'missing final player samples')
    wipe_gap = gaps if gaps.count else missing_bots if missing_bots.count else None
    party_gap = wipe_gap
    if not living_seconds and not party_gap:
        party_gap = Findings()
        party_gap.add(low, 'party', 'no consecutive living player samples with bots')
    movement = Findings(left.count + stalled.count, sorted(left.first + stalled.first, key=lambda place: place[0])[:3])
    movement_gap = party_gap or next((gap for gap in (action_gaps, position_gaps, health_gaps) if gap.count), None)
    raise_rule = raises.result(gaps if gaps.count else None)
    if saw_sample and no_raise and not raises.raised:
        reason = Findings()
        reason.add(low, 'party', 'no bot class in the party can raise')
        raise_rule = result('NOT NEEDED', reason, raises=0, runbacks=raises.runbacks.count)
    return (checked(wipes, wipe_gap, wipes=wipes.count),
            checked(movement, movement_gap, left=left.count, idle=stalled.count),
            raise_rule, skipped)


def judge(args):
    map_id, expected = load_plan(args.plan)
    sightings = []
    if args.openers:
        for row in rows(args.openers):
            if row and row.get('mob') and row.get('mobpos'):
                sightings.append(Sighting(ms(row['t']), name(row['mob']), tuple(row['mobpos'])))
    sightings.sort(key=lambda sighting: sighting.time)
    times = [sighting.time for sighting in sightings]
    first_client, client_maps, fighting = client_context(args.client)
    reads = [read_trace(path, map_id, sightings, times, client_maps) for path in args.trace]
    traces = sorted((trace for trace, _ in reads if trace is not None), key=lambda trace: trace.start)
    members, server_deaths, activity = {}, {}, defaultdict(set)
    party_classes = defaultdict(set)
    life = []
    for trace in traces:
        names = {}
        for at, bot, role, bot_guid, cls in trace.party:
            members.setdefault(bot, (at, role))
            names[bot_guid] = bot
            party_classes[bot].add(cls)
            activity[bot].update(trace.activity.get(bot_guid, ()))
        life.extend((at, names[bot_guid], alive) for at, bot_guid, alive in trace.life if bot_guid in names)
        for at, _, key in trace.kills:
            server_deaths[key] = at
    deaths = defaultdict(list)
    for sighting in sightings:
        at = server_deaths.get(sighting.match)
        if at is not None and at >= sighting.time:
            deaths[sighting.guid].append(at)

    player, guid, zone = combat_identity(args.events, first_client, members.keys())
    start = traces[0].start if traces else ms(first_client.get('t', 0))
    end = max(trace.end for trace in traces) if traces else start
    low, high = time_window(start, end, zone, args.after, args.before)
    entered_from_outside = bool(traces and traces[0].entered_from_outside)
    if entered_from_outside:
        low = max(low, start)
    wipe_from = low
    if args.after:
        client_entry = next((at for at, client_map in client_maps if client_map == map_id), start)
        if not client_maps:
            client_entry = ms(first_client.get('t', start / 1000))
        wipe_from = start if entered_from_outside else min(start, client_entry)
    tanks = {bot for trace in traces if trace.start <= high and trace.end >= low
             for at, bot, role, _, _ in trace.party if at <= high and role == 'tank'}
    holes = sorted(trace_gaps(traces, any(trace is None for trace, _ in reads), low, high))
    gap = holes[0][0] if holes else None
    bosses = score_bosses(expected, traces, gap, low, high)
    enemy_mobs = {sighting.guid: name(sighting.match[1])
                  for sighting in sightings if sighting.match}
    tank, missing_numbers = score_tank(args.events, player, guid, next(iter(tanks)) if len(tanks) == 1 else None,
                                       members.keys(), deaths, start, low, high, fighting,
                                       client=args.client, traces=traces, enemy_mobs=enemy_mobs)
    combat = ClientCombat(args.events, player, guid, members, min(low, wipe_from), fighting)
    silences = list(server_silences(traces, low, high)) if traces else []
    long_silences = [(start, end) for start, end in silences if end - start > LONG_SILENCE]
    short_silences = [end - start for start, end in silences if end - start <= LONG_SILENCE]
    no_raise = bool(party_classes) and all(classes <= NON_RAISING_CLASSES for classes in party_classes.values())
    wipes, left, raises, skipped = score_client(
        args.client, members, combat, {bot: sorted(times) for bot, times in activity.items()},
        holes, long_silences, sorted(life), no_raise, wipe_from, low, high, ms(args.max_gap))
    diagnostics = dict(
        trace_windows=[dict(start=datetime.fromtimestamp(max(low, trace.start) / 1000, zone)
                            .isoformat(timespec='milliseconds')) if trace else dict(maps=maps)
                       for trace, maps in reads],
        missing_combat_numbers=missing_numbers,
        server_silences=[dict(time=datetime.fromtimestamp(start / 1000, zone).isoformat(timespec='milliseconds'),
                              seconds=(end - start) / 1000) for start, end in long_silences],
        short_server_silences=dict(count=len(short_silences), seconds=sum(short_silences) / 1000),
        skipped_client_rows=skipped)
    return [wipes, bosses, tank, left, raises], zone, diagnostics


def report(plan, rules, zone, as_json, max_gap, diagnostics):
    statuses = {rule['status'] for rule in rules}
    verdict = 'FAIL' if 'FAIL' in statuses else 'INCOMPLETE' if 'NOT SEEN' in statuses else 'PASS'
    wipe, boss, tank, left, raise_rule = rules
    details = [f"wipes={wipe['wipes']}", f"bosses={boss['killed']}/{boss['expected']}",
               f"count={tank['count']} median={tank['median_text']} s never={tank['never']} "
               f"unresolved={tank['unresolved']} quick_deaths={tank['quick_deaths']} "
               f"tank dead: {tank['tank_dead']} tank on stay: {tank['tank_stay']} "
               f"on helpers, not on the party: {tank['on_helpers']}",
               f"left={left['left']}", f"raises={raise_rule['raises']}"]
    summary = (f'PLAYER-LED {verdict} plan={plan} {details[0]} {details[1]} '
               f"tank_median={tank['median_text']} {details[3]} {details[4]}")
    gap_text = f'client gap limit {max_gap:g} s' if max_gap != CLIENT_STEP / 1000 else ''
    if gap_text:
        summary += f' {gap_text}'
    for number, (rule, label, detail) in enumerate(zip(rules, RULE_NAMES, details), 1):
        places = [{'time': datetime.fromtimestamp(at / 1000, zone).isoformat(timespec='milliseconds')
                   if at is not None else '-',
                   'who': who, 'reason': reason} for at, who, reason in rule['places']]
        rule.update(number=number, rule=label, places=places)
        if not as_json:
            if number == 4:
                detail += f" idle={rule['idle']}"
            elif number == 5:
                detail += f" runbacks={rule['runbacks']}"
            examples = ' | '.join(f"{place['time']} {place['who']} {place['reason']}" for place in places)
            print(f"{number}. {label} {rule['status']} {detail}" + (f' | {examples}' if examples else ''))
    if as_json:
        print(json.dumps(dict(verdict=verdict, plan=plan, rules=rules, summary=summary, max_gap=max_gap,
                              **diagnostics), indent=2))
    else:
        for index, window in enumerate(diagnostics.get('trace_windows', ()), 1):
            if 'start' in window:
                print(f"trace {index} judged from {window['start']}")
            elif window['maps']:
                maps = ', '.join(str(map_id) for map_id in window['maps'])
                print(f'trace {index} refused, no dungeon frames (map {maps})')
        missing_numbers = diagnostics.get('missing_combat_numbers', 0)
        if missing_numbers:
            print(f'{missing_numbers} numbers missing, no time missing')
        for silence in diagnostics.get('server_silences', ()):
            print(f"{silence['time']} server silent for {silence['seconds']:g} s")
        short = diagnostics.get('short_server_silences')
        if short and short['count']:
            print(f"{short['count']} short server silences, {short['seconds']:g} s total")
        skipped = diagnostics.get('skipped_client_rows')
        if skipped:
            print(f'skipped {skipped} non-sample client rows')
        if gap_text:
            print(gap_text)
        print(summary)
    return {'PASS': 0, 'FAIL': 1, 'INCOMPLETE': 3}[verdict]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--trace', required=True, nargs='+', action='extend')
    parser.add_argument('--client', required=True)
    parser.add_argument('--events', required=True)
    parser.add_argument('--plan', required=True)
    parser.add_argument('--openers')
    parser.add_argument('--from', dest='after', type=clock)
    parser.add_argument('--to', dest='before', type=clock)
    parser.add_argument('--max-gap', type=float, default=CLIENT_STEP / 1000, metavar='SECONDS',
                        help='maximum client sample gap in seconds (default 1.5, range 1.5 to 10)')
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args(argv)
    if not 1.5 <= args.max_gap <= 10:
        parser.error('--max-gap must be between 1.5 and 10 seconds')
    try:
        rules, zone, diagnostics = judge(args)
    except (OSError, EOFError, KeyError, TypeError, ValueError):
        unknown = Findings()
        unknown.add(None, 'recording', 'a file could not be read in the expected format')
        rules = [result('NOT SEEN', unknown, wipes=0), result('NOT SEEN', expected=0, killed=0),
                 result('NOT SEEN', count=0, median=None, median_text='na', never=0, unresolved=0, quick_deaths=0,
                        tank_dead=0, tank_stay=0, on_helpers=0),
                 result('NOT SEEN', left=0, idle=0), result('NOT SEEN', raises=0, runbacks=0)]
        zone = None
        diagnostics = {}
    return report(args.plan, rules, zone, args.json, args.max_gap, diagnostics)


if __name__ == '__main__':
    sys.exit(main())
