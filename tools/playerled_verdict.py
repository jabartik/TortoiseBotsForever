#!/usr/bin/env python3
"""Judge a player-led dungeon from saved JSONL recordings."""

import argparse
from bisect import bisect_left, bisect_right
from collections import defaultdict
from dataclasses import dataclass, field
from datetime import datetime, timedelta
import gzip
import json
import math
from pathlib import Path
import re
import statistics
import sys


CLIENT_STEP = 1500
RAISE_LIMIT = 360_000
DEATH_EVENTS = {'death', 'unit_died', 'unit_death', 'party_kill'}
RELEASE_EVENTS = {'release', 'release_spirit', 'spirit_release'}
RULE_NAMES = ['No wipe', 'All bosses', 'Tank', 'Nobody left', 'Raise']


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


def name(value):
    return (value or '').casefold()


def event_time(row):
    return datetime.fromisoformat(row['time'].replace('Z', '+00:00'))


def load_plan(plan):
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'forever' / 'tools'))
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
    party: list = field(default_factory=list)
    kills: list = field(default_factory=list)
    gaps: list = field(default_factory=list)


def read_trace(path, map_id, sightings, times):
    stream = rows(path)
    header = next(stream, None)
    if not header or header.get('k') != 'header' or header.get('schema') != 'bt-trace':
        return None
    start = ms(header['start_unix'])
    trace = Trace(start, start, 1.5 * header['interval_ms'])
    if header.get('map') != map_id:
        return None
    previous_frame = start
    saw_frame = False
    last_record = start
    complete = False
    clean = True
    lines = 1
    for row in stream:
        if row is None or complete:
            clean = False
            continue
        kind = row.get('k')
        if kind != 'end':
            lines += 1
        if kind not in ('frame', 'party', 'event', 'end'):
            continue
        at = start + row['t']
        last_record = max(last_record, at)
        if kind == 'frame':
            saw_frame = True
            if at - previous_frame > trace.cadence:
                trace.gaps.append((previous_frame, at))
            previous_frame = at
            for index in range(bisect_left(times, at - 2000), bisect_right(times, at + 2000)):
                for mob in row['mobs']:
                    sightings[index].consider(path, at, mob)
        elif kind == 'party':
            trace.party.append((at, name(row['name']), row['role']))
        elif kind == 'event' and row.get('ev') == 'boss_kill':
            trace.kills.append((at, row.get('n'), (path, row.get('a'))))
        elif kind == 'end':
            complete = True
            counters = row.get('counters', {})
            clean = clean and not (counters.get('dropped') or counters.get('truncated'))
            clean = clean and counters.get('records', lines) == lines
    trace.end = last_record
    if trace.end - previous_frame > trace.cadence:
        trace.gaps.append((previous_frame, trace.end))
    if not complete or not clean or not saw_frame:
        trace.gaps.append((start, trace.end))
    return trace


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


def trace_gap(traces, unknown, low, high):
    covered = low
    for trace in traces:
        if trace.end < low or trace.start > high:
            continue
        if trace.start - covered > trace.cadence:
            return covered
        for before, after in trace.gaps:
            if before < high and after > low:
                return max(low, before)
        covered = max(covered, trace.end)
    if unknown or not traces or high - covered > traces[-1].cadence:
        return covered
    return None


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
    kind = row.get('kind', '')
    return (row.get('party') is True and row.get('amount', 0) > 0
            and (kind in ('melee', 'damage') or kind.endswith('_damage')))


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


def score_tank(path, player, player_guid, tank, bots, deaths, low, high):
    findings, unknown = Findings(), Findings()
    pulls, releases = [], []
    pending = defaultdict(list)
    last_damage = {}
    prev_at = prev_seq = None
    for row in rows(path):
        if row is None:
            if not unknown.count:
                unknown.add(low, 'combat log', 'unreadable record')
            continue
        at = ms(event_time(row).timestamp())
        if at > high:
            break
        seq = row.get('seq')
        if prev_at is not None and (at < prev_at or (seq is not None and prev_seq is not None and seq != prev_seq + 1)):
            if max(at, prev_at) >= low - 4000:
                unknown.add(max(low, min(at, prev_at)), 'combat log', 'gap in combat events')
        prev_at, prev_seq = at, seq
        kind = row.get('kind')
        source, target_name = name(row.get('source')), name(row.get('target'))
        source_guid, target = name(row.get('source_guid')), name(row.get('target_guid'))
        from_player = (player and source == player) or (player_guid and source_guid == player_guid)
        to_player = (player and target_name == player) or (player_guid and target == player_guid)
        if kind in RELEASE_EVENTS and (from_player or to_player):
            releases.append(at)
        if kind in DEATH_EVENTS:
            enemy = target or source_guid
            if enemy:
                deaths.setdefault(enemy, []).append(at)
                pending.pop(enemy, None)
        if not target or not is_damage(row) or target_name in bots or to_player:
            continue
        previous_hit = last_damage.get(target, -math.inf)
        if from_player and low <= at and at - previous_hit > 4000:
            pull = Pull(at, target)
            pulls.append(pull)
            pending[target].append(pull)
        if source == tank:
            for pull in pending.pop(target, []):
                pull.hit = at
        last_damage[target] = at

    quick = never = 0
    delays = []
    for death_times in deaths.values():
        death_times.sort()
    for pull in pulls:
        death_times = deaths.get(pull.target, [])
        index = bisect_left(death_times, pull.at)
        death = death_times[index] if index < len(death_times) and death_times[index] <= high else math.inf
        if death - pull.at <= 5000:
            quick += 1
        elif high - pull.at < 5000:
            unknown.add(pull.at, 'tank', 'recording ends before the five-second death check')
        else:
            delay = math.inf if pull.hit is None or pull.hit > death else pull.hit - pull.at
            delays.append(delay)
            if delay == math.inf:
                never += 1
                findings.add(pull.at, 'tank', 'never hit the enemy')
            elif delay > 4000:
                findings.add(pull.at, 'tank', f'first hit after {delay / 1000:g} s')
    median = statistics.median(delays) if delays else None
    if not tank or len(delays) < 10 or unknown.count:
        status = 'NOT SEEN'
        if not unknown.count:
            reason = 'tank role is missing or ambiguous' if not tank else 'fewer than ten measured openers'
            unknown.add(low, 'tank', reason)
    else:
        status = 'FAIL' if median > 4000 else 'PASS'
    median_text = 'na' if median is None else 'never' if median == math.inf else str(median / 1000)
    return result(status, unknown if unknown.count else findings, count=len(delays),
                  median=median / 1000 if median not in (None, math.inf) else None,
                  median_text=median_text, never=never, quick_deaths=quick), releases


class Raises:
    def __init__(self, releases):
        self.death = None
        self.release_index = 0
        self.resolved = False
        self.releases = releases
        self.raised = 0
        self.failed = Findings()
        self.unknown = Findings()

    def observe(self, at, me, previous):
        dead = me['dead']
        if self.death is None and dead:
            self.death = at
            self.release_index = bisect_right(self.releases, previous[0]) if previous else bisect_left(self.releases, at)
            self.resolved = bool(me.get('released') or me.get('ghost'))
            if previous is None and not self.resolved:
                self.unknown.add(at, 'player', 'already dead when observation starts')
                self.resolved = True
        if self.death is None:
            return
        if not self.resolved:
            index = self.release_index
            released = index < len(self.releases) and self.releases[index] <= min(at, self.death + RAISE_LIMIT)
            if released or dead and (me.get('released') or me.get('ghost')) and at - self.death <= RAISE_LIMIT:
                self.resolved = True
            elif not dead and at - self.death <= RAISE_LIMIT:
                self.raised += 1
                self.resolved = True
            elif at - self.death >= RAISE_LIMIT:
                self.failed.add(self.death, 'player', 'no raise within six minutes')
                self.resolved = True
        if not dead:
            self.death = None

    def interrupt(self):
        if self.death is not None and not self.resolved:
            self.unknown.add(self.death, 'player', 'death without a recorded raise or release')
        self.death = None

    def result(self, gap):
        self.interrupt()
        answer = checked(self.failed, gap or (self.unknown if self.unknown.count else None), raises=self.raised)
        if answer['status'] == 'PASS' and not self.raised:
            answer['status'] = 'NOT NEEDED'
        return answer


def score_client(path, members, releases, low, high):
    wipes, left, gaps, missing_bots = Findings(), Findings(), Findings(), Findings()
    raises = Raises(releases)
    still = {}
    previous = None
    wiping = False
    living_seconds = False
    for row in rows(path):
        if row is None:
            if previous is not None:
                gaps.add(previous[0], 'client log', 'unreadable player sample')
                raises.interrupt()
                previous = None
                still.clear()
            continue
        at = ms(row['t'])
        if at < low:
            continue
        if at > high:
            break
        me = row['me']
        if previous is None and at - low > CLIENT_STEP and not gaps.count:
            gaps.add(low, 'client log', 'missing initial player samples')
        if previous is not None and not 0 < at - previous[0] <= CLIENT_STEP:
            gaps.add(previous[0], 'client log', 'gap in player samples')
            raises.interrupt()
            previous = None
            still.clear()
        raises.observe(at, me, previous)
        bots = {name(bot): unit for bot, unit in row['bots'].items()}
        ready = {bot for bot, (joined, _) in members.items() if joined <= at}
        full_party = bool(bots) and ready <= bots.keys()
        if not full_party:
            if not missing_bots.count:
                missing_bots.add(at, 'party', 'missing bot samples')
        if not me['dead'] or any(not bot['dead'] for bot in bots.values()):
            wiping = False
        elif full_party and not wiping:
            wipes.add(at, 'party', 'player and all bots dead')
            wiping = True

        before_bots = previous[2] if previous else {}
        next_still = {}
        for bot, unit in bots.items():
            if me['dead'] or unit['dead'] or unit['c'] or math.dist(xyz(me), xyz(unit)) <= 40:
                continue
            start, flagged = still.get(bot, (at, False))
            if bot not in before_bots or math.dist(xyz(unit), xyz(before_bots[bot])) >= (at - previous[0]) / 1000:
                start, flagged = at, False
            if at - start > 20_000 and not flagged:
                role = members.get(bot, (0, 'bot'))[1]
                left.add(at, {'tank': 'tank', 'heal': 'healer', 'dps': 'damage bot'}.get(role, 'bot'),
                         'over 40 yd away and still for over 20 s')
                flagged = True
            next_still[bot] = start, flagged
        if previous and not me['dead'] and not previous[1]['dead'] and before_bots.keys() & bots.keys():
            living_seconds = True
        still = next_still
        previous = at, me, bots

    if previous is None or high - previous[0] > CLIENT_STEP:
        gaps.add(previous[0] if previous else low, 'client log', 'missing final player samples')
    wipe_gap = gaps if gaps.count else missing_bots if missing_bots.count else None
    party_gap = wipe_gap
    if not living_seconds and not party_gap:
        party_gap = Findings()
        party_gap.add(low, 'party', 'no consecutive living player samples with bots')
    return (checked(wipes, wipe_gap, wipes=wipes.count),
            checked(left, party_gap, left=left.count), raises.result(gaps if gaps.count else None))


def judge(args):
    map_id, expected = load_plan(args.plan)
    sightings = []
    if args.openers:
        for row in rows(args.openers):
            if row and row.get('mob') and row.get('mobpos'):
                sightings.append(Sighting(ms(row['t']), name(row['mob']), tuple(row['mobpos'])))
    sightings.sort(key=lambda sighting: sighting.time)
    times = [sighting.time for sighting in sightings]
    reads = [read_trace(path, map_id, sightings, times) for path in args.trace]
    traces = sorted((trace for trace in reads if trace is not None), key=lambda trace: trace.start)
    members, server_deaths = {}, {}
    for trace in traces:
        for at, bot, role in trace.party:
            members.setdefault(bot, (at, role))
        for at, _, key in trace.kills:
            server_deaths[key] = at
    deaths = defaultdict(list)
    for sighting in sightings:
        at = server_deaths.get(sighting.match)
        if at is not None and at >= sighting.time:
            deaths[sighting.guid].append(at)

    client = rows(args.client)
    first_client = next((row for row in client if row is not None), {})
    client.close()
    player, guid, zone = combat_identity(args.events, first_client, members.keys())
    start = traces[0].start if traces else ms(first_client.get('t', 0))
    end = max(trace.end for trace in traces) if traces else start
    low, high = time_window(start, end, zone, args.after, args.before)
    tanks = {bot for trace in traces if trace.start <= high and trace.end >= low
             for at, bot, role in trace.party if at <= high and role == 'tank'}
    gap = trace_gap(traces, None in reads, low, high)
    bosses = score_bosses(expected, traces, gap, low, high)
    tank, releases = score_tank(args.events, player, guid, next(iter(tanks)) if len(tanks) == 1 else None,
                                members.keys(), deaths, low, high)
    wipes, left, raises = score_client(args.client, members, releases, low, high)
    return [wipes, bosses, tank, left, raises], zone


def report(plan, rules, zone, as_json):
    statuses = {rule['status'] for rule in rules}
    verdict = 'FAIL' if 'FAIL' in statuses else 'INCOMPLETE' if 'NOT SEEN' in statuses else 'PASS'
    wipe, boss, tank, left, raise_rule = rules
    details = [f"wipes={wipe['wipes']}", f"bosses={boss['killed']}/{boss['expected']}",
               f"count={tank['count']} median={tank['median_text']} s never={tank['never']} "
               f"quick_deaths={tank['quick_deaths']}", f"left={left['left']}", f"raises={raise_rule['raises']}"]
    summary = (f'PLAYER-LED {verdict} plan={plan} {details[0]} {details[1]} '
               f"tank_median={tank['median_text']} {details[3]} {details[4]}")
    for number, (rule, label, detail) in enumerate(zip(rules, RULE_NAMES, details), 1):
        places = [{'time': datetime.fromtimestamp(at / 1000, zone).isoformat(timespec='milliseconds')
                   if at is not None else '-',
                   'who': who, 'reason': reason} for at, who, reason in rule['places']]
        rule.update(number=number, rule=label, places=places)
        if not as_json:
            examples = ' | '.join(f"{place['time']} {place['who']} {place['reason']}" for place in places)
            print(f"{number}. {label} {rule['status']} {detail}" + (f' | {examples}' if examples else ''))
    if as_json:
        print(json.dumps(dict(verdict=verdict, plan=plan, rules=rules, summary=summary), indent=2))
    else:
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
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args(argv)
    try:
        rules, zone = judge(args)
    except (OSError, EOFError, KeyError, TypeError, ValueError):
        unknown = Findings()
        unknown.add(None, 'recording', 'a file could not be read in the expected format')
        rules = [result('NOT SEEN', unknown, wipes=0), result('NOT SEEN', expected=0, killed=0),
                 result('NOT SEEN', count=0, median=None, median_text='na', never=0, quick_deaths=0),
                 result('NOT SEEN', left=0), result('NOT SEEN', raises=0)]
        zone = None
    return report(args.plan, rules, zone, args.json)


if __name__ == '__main__':
    sys.exit(main())
