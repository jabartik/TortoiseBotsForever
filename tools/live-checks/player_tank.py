#!/usr/bin/env python3
"""Judge the player-tank guide from one manual dungeon walk and the end checks.

Run with --trace party.jsonl --client samples.jsonl --combat combat.jsonl
--chat chat.txt --points points.txt. Repeat --events LABEL=FILE and --trace
LABEL=FILE for stop, done, leave, logout and wipe. The bare --trace is the
main walk's trace, paired with --events doors=FILE. Keep seq=1 through the
end in each event file. Use --plan for a plan other than Razorfen Downs.
Client samples and combat events use the player-led check's formats. Keep
the player's name or GUID in me and use trace names for bots. Include pet
hits with the bot's name in source_owner if recording pets. Include stunned
and feared flags on client bot samples when those states apply.

Chat and points use Unix seconds (decimals allowed), a space, then the
message or point. Use the same clock for all files. Use only received chat,
with no pasted status or event reads. Points used by the judge:

  chat / chat-end              start of first multi-enemy pack watch / end of chat recording
  threat / threat-end          bracket normal combat, outside the forced wipe
  follow                       the moment the jump lands
  skipped-pack ROW             before bypassing or skipping the named pack
  passed-boss ROW / boss-alive  before bypassing the boss / seen alive afterward
  wipe                         just before pulling to wipe
  door ROW / door-opened bot|player|closed
  lever ROW / lever-opened bot|player|closed
  fight-event ROW / fight-event-opened bot|player|closed
                               when approaching and who activated it, or
                               closed if still shut after checking
  roles-before / roles-active / roles-stop / roles-done / roles-leave /
  roles-logout / roles-wipe    each followed by five comma-separated effective
                               roles, in player/healer/mage/rogue/hunter order.
                               Tokens: none, tank, heal, dps. Read roles
                               without issuing commands that change them.

ROW is the zero-based plan row. Chat step numbers are one-based.
Each box prints a status, measurement and limit. Exit 0 means all pass,
1 means at least one failure, and 3 means evidence is missing.
"""

import argparse
from collections import defaultdict
import math
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from playerled_verdict import (CLIENT_STEP, DEATH_EVENTS, RAISE_LIMIT, is_damage, ms, name, rows,
                               timed_combat, xyz)
from live_evidence import checked_tries
from run_verdict import load_plan_migrations


SKIP_LINE = 'TortoiseBots: what you walked past counts as passed. .bot run skip goes on past any step by hand.'
NEXT = re.compile(r'TortoiseBots: next: (.+) \(step ([1-9]\d*)\), .+\.')
PACK = re.compile(
    r'TortoiseBots: next: pull (.+?)(?:, ([2-9]|[1-9]\d+) of them)? \(step [1-9]\d*\), '
    r'\d+(?:\.\d+)? yd (?:N[EW]?|S[EW]?|E|W|here)(?:, one floor (?:up|down))?\.'
)
END_REASONS = {'stop': 'by .bot run stop', 'done': 'every step is behind you',
               'leave': 'the party no longer has you as its leader',
               'logout': 'you logged out', 'wipe': 'wipe'}


def box(ok, value, limit):
    return ('NOT SEEN' if ok is None else 'PASS' if ok else 'FAIL', value, limit)


def available(read, fallback):
    try:
        return read()
    except (OSError, EOFError, KeyError, TypeError, ValueError, OverflowError):
        return fallback


def timed_text(path):
    records = []
    for line in Path(path).read_text(encoding='utf-8').splitlines():
        if line.strip():
            seconds, value = line.strip().split(maxsplit=1)
            records.append((ms(float(seconds)), value))
    return sorted(records)


def points_of(path):
    points = {}
    for at, line in timed_text(path):
        key, _, detail = line.partition(' ')
        if key in points:
            raise ValueError('point used twice')
        points[key] = at, detail
    return points


def samples_of(path):
    samples = []
    for row in rows(path):
        if row is None:
            continue
        samples.append((ms(row['t']), row['me'], {name(bot): unit for bot, unit in row['bots'].items()}))
    return sorted(samples, key=lambda sample: sample[0])


def controlled(unit):
    return unit.get('stunned') or unit.get('feared')


def eligible(unit):
    return unit is not None and unit.get('dead') is False and not controlled(unit)


def continuous(samples, start, end, cadence):
    times = [start, *(sample for sample in samples if start <= sample <= end), end]
    return len(times) > 2 and all(after - before <= cadence for before, after in zip(times, times[1:]))


def openers(combat, samples, members, start, end):
    player = next((me for _, me, _ in samples if me.get('name') or me.get('guid')), {})
    player_name, guid = name(player.get('name')), name(player.get('guid'))
    calm_since = None
    resets = []
    for at, me, bots in samples:
        calm = me.get('c') is False and members <= bots.keys() and all(bots[b].get('c') is False for b in members)
        if calm:
            if calm_since is None:
                calm_since = at
            if at - calm_since >= 5000 and (not resets or resets[-1] < calm_since):
                resets.append(at)
        else:
            calm_since = None
    reset = iter(resets)
    next_reset = next(reset, math.inf)
    hit = set()
    early = player_hits = bot_hits = 0
    sound = bool(player_name or guid)
    for at, row, gap in combat:
        if row is None:
            sound = False
            continue
        if at > end:
            break
        if at < start:
            continue
        sound &= not gap
        while at >= next_reset:
            hit.clear()
            next_reset = next(reset, math.inf)
        target_guid, target = name(row.get('target_guid')), name(row.get('target'))
        kind = name(row.get('kind'))
        if kind in DEATH_EVENTS:
            hit.discard(target_guid or name(row.get('source_guid')))
        if (not target_guid or not is_damage(row) or target in members or (player_name and target == player_name)
                or (guid and target_guid == guid)):
            continue
        source = name(row.get('source_owner') or row.get('source'))
        if (player_name and source == player_name) or (guid and name(row.get('source_guid')) == guid):
            player_hits += 1
            hit.add(target_guid)
        elif source in members:
            bot_hits += 1
            early += target_guid not in hit
    return player_hits, bot_hits, early, sound


def hostile_holds(trace, samples, start, end):
    non_tanks = {guid: name(member.get('name')) for guid, member in trace.party.items()
                      if member.get('role') in ('heal', 'dps')}
    cadence = int(trace.header['interval_ms'] * 1.5)
    previous = None
    held = {}
    longest = 0
    seen = 0
    client = iter(samples)
    last, upcoming = None, next(client, None)
    for frame in trace.frames:
        at = ms(trace.header['start_unix']) + frame['t']
        if not start <= at <= end:
            continue
        while upcoming and upcoming[0] <= at:
            last, upcoming = upcoming, next(client, None)
        client_bots = last[2] if last and at - last[0] <= CLIENT_STEP else {}
        live = {bot['g'] for bot in frame['bots'] if bot.get('al')}
        observed = {}
        for mob in frame['mobs']:
            if not mob.get('cb') or mob.get('ev') or mob.get('cc'):
                continue
            seen += 1
            target = mob.get('tg')
            unit = client_bots.get(non_tanks.get(target))
            if target not in non_tanks or unit is None:
                continue
            delta = at - previous if previous is not None else 0
            duration = held.get(mob['g'], 0) if delta <= cadence else 0
            if mob['g'] in held and delta <= cadence and target in live and eligible(unit):
                duration += delta
            observed[mob['g']] = duration
            longest = max(longest, duration)
        held, previous = observed, at
    times = [ms(trace.header['start_unix']) + frame['t'] for frame in trace.frames]
    complete = continuous(times, start, end, cadence)
    return longest, seen, complete


def threat_box(points, trace, samples, combat, members):
    limit = 'limit=0 early hits, 6 s off tank'
    start, end = (points.get(key, (None, ''))[0] for key in ('threat', 'threat-end'))
    if start is None or end is None or start >= end or len(members) != 4:
        return box(None, 'no complete threat watch', limit)
    player, bots, early, sound = openers(combat, samples, members, start, end)
    longest, seen, complete = hostile_holds(trace, samples, start, end)
    covered = continuous([at for at, _, roster in samples if members <= roster.keys()], start, end, CLIENT_STEP)
    status = (False if early and sound or longest > 6000
              else True if player and bots and sound and seen and complete and covered else None)
    return box(status, f'{early} early hits, {longest / 1000:g} s off tank', limit)


def follow_box(points, samples, members, map_id):
    limit = 'limit=30 yd after 20 eligible s'
    if 'follow' not in points or len(members) != 4:
        return box(None, 'no jump or full roster', limit)
    jump = points['follow'][0]
    elapsed, distances = dict.fromkeys(members, 0), {}
    previous = jump
    for at, me, bots in samples:
        if at < jump:
            continue
        if at > jump + 60000 or at - previous > CLIENT_STEP or me.get('map') != map_id or me.get('dead'):
            break
        for bot in members - distances.keys():
            unit = bots.get(bot)
            if not eligible(unit) or unit.get('map', map_id) != map_id:
                continue
            elapsed[bot] += at - previous
            if elapsed[bot] >= 20000:
                distances[bot] = math.dist(xyz(me), xyz(unit))
        previous = at
        if distances.keys() == members:
            break
    farthest = max(distances.values(), default=0)
    status = False if farthest > 30 else True if len(distances) == 4 else None
    return box(status, f'{len(distances)}/4 bots measured, {farthest:.1f} yd maximum', limit)


def passage_box(key, points, chat):
    boss = key == 'passed-boss'
    seconds = 180 if boss else 30
    limit = f'limit=notice and later step in {seconds} s' + (' with boss alive' if boss else '')
    if key not in points or chat is None:
        return box(None, 'no marked passage or chat', limit)
    start, row = points[key]
    deadline = start + seconds * 1000
    step = int(row) + 1
    lines = [line for at, line in chat if start <= at <= deadline]
    if boss:
        names = {match[1] for at, line in chat if at <= deadline and (match := NEXT.fullmatch(line))
                 and int(match[2]) == step and match[1].startswith('boss ')}

        def says_passed(line):
            names_text = line.removeprefix('TortoiseBots: passed: ').removesuffix('.')
            labels = re.sub(r' and \d+ more$', '', names_text).split(', ')
            return line.startswith('TortoiseBots: passed: ') and bool(names.intersection(labels))

        notices = {line for line in lines if says_passed(line)}
        if not start <= points.get('boss-alive', (-1, ''))[0] <= deadline:
            return box(None, 'boss life after passage missing', limit)
    else:
        notices = {SKIP_LINE, f'TortoiseBots: skipped step {step}.'}.intersection(lines)
    first_notice = next((at for at, line in chat if start <= at <= deadline and line in notices), None)
    notice = first_notice is not None
    advance = notice and any(first_notice <= at <= deadline and (match := NEXT.fullmatch(line))
                             and int(match[2]) > step for at, line in chat)
    covered = points.get('chat-end', (0, ''))[0] >= deadline
    ok = True if notice and advance else False if covered else None
    return box(ok, f'notice={int(notice)} later-step={int(advance)}', limit)


def wipe_box(points, samples, combat, members, healer, map_id):
    limit = 'limit=healer returns and raises player within 360 s'
    if 'wipe' not in points or len(members) != 4 or not healer:
        return box(None, 'no marked wipe or full roster', limit)
    start = points['wipe'][0]
    wipe = next((at for at, me, bots in samples if start <= at <= start + 60000 and me.get('dead')
                 and members <= bots.keys() and all(bots[b].get('dead') for b in members)), None)
    if wipe is None:
        return box(None, 'whole party dead not seen', limit)
    deadline = wipe + RAISE_LIMIT
    watch = [(at, me, bots) for at, me, bots in samples if wipe <= at <= deadline]
    returned = next((at for at, _, bots in watch if (unit := bots.get(healer))
                     and unit.get('dead') is False and unit.get('map') == map_id), math.inf)
    raised = next((at for at, me, _ in watch if me.get('dead') is False), math.inf)
    player = next((me for _, me, _ in watch if me.get('name') or me.get('guid')), {})
    offer = any(at is not None and returned - CLIENT_STEP <= at <= raised <= deadline
                and row.get('kind') == 'resurrect_request' and name(row.get('source')) == healer
                and ((not row.get('target') and not row.get('target_guid'))
                     or row.get('target') and name(row['target']) == name(player.get('name'))
                     or player.get('guid') and name(row.get('target_guid')) == name(player['guid']))
                for at, row, _ in combat)
    if offer and returned <= raised:
        return box(True, f'{(raised - wipe) / 1000:g} s to raise', limit)
    covered = continuous([at for at, _, bots in watch if members <= bots.keys()], wipe, deadline, CLIENT_STEP)
    sound = combat and not any(gap for at, _, gap in combat if at is None or wipe <= at <= deadline)
    return box(False if covered and sound else None, f'healer-return={int(returned < math.inf)} verified-raise=0', limit)


def doors_box(points, chat, events):
    limit = 'limit=bot opens door and lever, player starts fight event'
    ordered = {event.step for event in events if event.kind == 'guide-act' and event.why.startswith('open ')
               and ' refused: ' not in event.why}
    checked = 0
    for key, actor in [('door', 'bot'), ('lever', 'bot'), ('fight-event', 'player')]:
        if key not in points:
            continue
        start, detail = points[key]
        row = int(detail)
        if key == 'fight-event' and row in ordered:
            return box(False, 'bot ordered to open a fight event', limit)
        end, observed = points.get(key + '-opened', (0, ''))
        if end < start or observed not in ('bot', 'player', 'closed'):
            continue
        if observed != actor:
            return box(False, f'{key} outcome={observed}', limit)
        if actor == 'bot' and row in ordered:
            checked += 1
        elif actor == 'player' and events and any(
                start <= at <= end and line.startswith('TortoiseBots: when ready, ') and '). Then ' in line
                for at, line in (chat or [])):
            checked += 1
    return box(True if checked == 3 else None, f'{checked}/3 interactions verified', limit)


def role_tokens(detail):
    roles = detail.split(',')
    return roles if len(roles) == 5 and set(roles) <= {'none', 'tank', 'heal', 'dps'} else []


def roles_box(points, runs):
    limit = 'limit=roles restored after all 5 ends'
    baseline = role_tokens(points.get('roles-before', (0, ''))[1])
    active = role_tokens(points.get('roles-active', (0, ''))[1])
    if not baseline or baseline[0] == 'tank' or not active or active[0] != 'tank':
        return box(None, 'roles before and during guide missing', limit)
    restored = 0
    for key, why in END_REASONS.items():
        at, detail = points.get(f'roles-{key}', (0, ''))
        after = role_tokens(detail)
        if not after or at <= points['roles-active'][0]:
            continue
        events = runs.get(key, [])
        kind = 'done' if key == 'done' else 'stop'
        terminal = next((event for event in reversed(events) if event.kind in ('stop', 'done')), None)
        ended = bool(terminal and terminal.kind == kind and why in terminal.why.casefold())
        if ended and key == 'wipe':
            ended = any(event.kind == 'wipe' and event.seq < terminal.seq for event in events)
        if after != baseline and (ended or key == 'wipe' and 'wipe' in points):
            return box(False, f'{key} role mismatch', limit)
        restored += ended and after == baseline
    return box(True if restored == len(END_REASONS) else None, f'{restored}/5 ends verified', limit)


def chat_box(points, chat):
    limit = 'limit=named pack, count, distance, direction, no duplicate within 20 s'
    if 'chat' not in points or chat is None:
        return box(None, 'no chat watch', limit)
    start = points['chat'][0]
    last = {}
    counted = repeats = malformed = 0
    for at, line in chat:
        if at < start or not line.startswith('TortoiseBots: next: '):
            continue
        repeats += at - last.get(line, -math.inf) < 20000
        last[line] = at
        if not line.startswith('TortoiseBots: next: pull '):
            continue
        match = PACK.fullmatch(line)
        malformed += not match or match[1] == 'the pack'
        counted += bool(match and match[1] != 'the pack' and match[2] and at <= start + 20000)
    covered = points.get('chat-end', (0, ''))[0] >= start + 20000
    status = False if repeats or malformed else bool(counted) if covered else None
    return box(status, f'{counted} counted pack lines, {repeats} repeats, {malformed} malformed', limit)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ('client', 'combat', 'chat', 'points'):
        parser.add_argument('--' + arg, required=True)
    parser.add_argument('--plan', default='razorfen_downs')
    parser.add_argument('--trace', action='append', default=[], metavar='[LABEL=]FILE')
    parser.add_argument('--events', action='append', default=[], metavar='LABEL=FILE')
    args = parser.parse_args(argv)
    labels = (*END_REASONS, 'doors')
    paths = {}
    traces = {}
    for option, values, files in (('--events', args.events, paths), ('--trace', args.trace, traces)):
        for item in values:
            label, sep, path = item.partition('=')
            if option == '--trace' and not sep:
                label, path = 'doors', item
            if not path or label not in labels or label in files:
                parser.error(f'use one {option} LABEL=FILE per run label')
            files[label] = path
    map_id = 129 if args.plan == 'razorfen_downs' else load_plan_migrations(args.plan)[1]
    attempts = (checked_tries([(paths[label], traces[label]) for label in paths], map_id, args.plan,
                              minimum=len(labels)) if paths.keys() == traces.keys()
                else 'each run label needs an event file and a trace')
    if not isinstance(attempts, str) and any(' (player-tank guide: ' not in attempt.events[0].why
                                             for attempt in attempts):
        attempts = 'player-tank guide start missing'
    if isinstance(attempts, str):
        for key in ('threat', 'follow', 'skipped-pack', 'passed-boss', 'wipe', 'doors', 'roles-back', 'chat'):
            print(f'BOX {key} NOT SEEN {attempts}')
        return 3
    by_label = dict(zip(paths, attempts))
    trace = by_label['doors'].trace
    runs = {label: attempt.events for label, attempt in by_label.items()}
    points = available(lambda: points_of(args.points), {})
    chat = available(lambda: timed_text(args.chat), None)
    samples = available(lambda: samples_of(args.client), [])
    combat = available(lambda: [(at, row, gap) for at, row, gap, _ in timed_combat(args.combat)], [])
    party = trace.party.values()
    members = {name(member.get('name')) for member in party} - {''}
    healers = {name(member.get('name')) for member in party if member.get('role') == 'heal'}
    healer = next(iter(healers)) if len(healers) == 1 else None
    checks = {
        'threat': lambda: threat_box(points, trace, samples, combat, members),
        'follow': lambda: follow_box(points, samples, members, map_id),
        'skipped-pack': lambda: passage_box('skipped-pack', points, chat),
        'passed-boss': lambda: passage_box('passed-boss', points, chat),
        'wipe': lambda: wipe_box(points, samples, combat, members, healer, map_id),
        'doors': lambda: doors_box(points, chat, runs.get('doors', [])),
        'roles-back': lambda: roles_box(points, runs),
        'chat': lambda: chat_box(points, chat),
    }
    statuses = set()
    for key, check in checks.items():
        verdict, value, limit = available(check, box(None, 'invalid evidence', 'limit=readable records'))
        print(f'BOX {key} {verdict} {value} {limit}')
        statuses.add(verdict)
    return 1 if 'FAIL' in statuses else 3 if 'NOT SEEN' in statuses else 0


if __name__ == '__main__':
    sys.exit(main())
