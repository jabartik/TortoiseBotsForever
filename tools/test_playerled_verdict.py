"""Run the player-led checker against small, made-up recordings."""

from contextlib import redirect_stdout
import csv
from datetime import datetime, timedelta, timezone
import gzip
from io import StringIO
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch


TOOL = Path(__file__).with_name('playerled_verdict.py')
sys.path.insert(0, str(TOOL.resolve().parent))
import playerled_verdict as verdict  # noqa: E402


START = datetime(2026, 1, 1, 23, 59, 30, tzinfo=timezone(timedelta(hours=1)))
EPOCH = START.timestamp()
BOSSES = (3983, 4543)
TANK, HEAL = 'fixture-a', 'fixture-b'


def unit(x=0, dead=False, c=False, **fields):
    return dict(x=x, y=0, z=0, dead=dead, c=c, **fields)


def combat(t, kind, source=None, target_guid='client-enemy', **fields):
    return dict(time=(START + timedelta(seconds=t)).isoformat(), kind=kind, source=source,
                source_guid=f'client-{source}' if source else None, target_guid=target_guid, party=True, **fields)


class PlayerLedVerdict(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory(dir=TOOL.resolve().parent)
        self.addCleanup(directory.cleanup)
        self.directory = Path(directory.name)

    def write(self, name, rows):
        path = self.directory / name
        opener = gzip.open if path.suffix == '.gz' else open
        with opener(path, 'wt', encoding='utf-8') as stream:
            for row in rows:
                stream.write(json.dumps(row) + '\n')
        return str(path)

    def trace(self, start, end, kills, gap=(), zipped=False, sightings=None, lost_event=False, actions=(),
              classes=(None, None), server_alive=None):
        def record(kind, t, **fields):
            return dict(v=1, k=kind, run=f'r{start}', src='server', t=(t - start) * 1000, **fields)

        rows = [record('header', start, schema='bt-trace', start_unix=EPOCH + start, map=189, interval_ms=500)]
        party = [('server-a', TANK, 'tank'), ('server-b', HEAL, 'heal')]
        for (guid, name, role), cls in zip(party, classes):
            rows.append(record('party', start, g=guid, name=name, role=role, **({'class': cls} if cls else {})))
        for half in range(start * 2, end * 2):
            t = half / 2
            if t in gap:
                continue
            for at, entry, guid in kills:
                if at == t:
                    rows.append(record('event', t, ev='boss_kill', n=entry, a=guid))
            for at, guid, action, outcome in actions:
                if at == t:
                    rows.append(record('action', t, g=guid, name=action, res=outcome))
            bots = [dict(g=guid, al=True) for guid, _, _ in party]
            if server_alive:
                alive = server_alive(t)
                if alive is None:
                    del bots[0]['al']
                else:
                    bots[0]['al'] = alive
            rows.append(record('frame', t, bots=bots, mobs=(sightings or {}).get(t, [])))
        rows.append(record('end', end, reason='stop', counters=dict(dropped=0, truncated=False,
                                                                   records=len(rows) + lost_event)))
        return self.write(f'trace-{start}.jsonl' + ('.gz' if zipped else ''), rows)

    def recording(self, end=100, tank_delay=2, missing_boss=False, wipe=False, left=False, deaths=(),
                  gap=(), split=False, openers=False, extra_events=(), window=False, json_output=True,
                  lost_event=False, sample=None, missed=(), actions=(), client_gap=(), max_gap=None, combat_cut=None,
                  classes=(None, None), server_alive=None, chat=(), trace_rows=None, client_cut=False,
                  event_rows=None, after=None, client_unreadable=()):
        kills = [(10, BOSSES[0], 'server-enemy'), (81, BOSSES[1], 'server-boss')]
        if missing_boss:
            kills.pop()
        sightings = {8: [dict(g='server-enemy', x=15, y=0, z=0, hp=90)]} if openers else {}
        if split:
            traces = [self.trace(0, 30, kills), self.trace(30, end, kills, zipped=True)]
        else:
            traces = [self.trace(0, end, kills, gap, sightings=sightings, lost_event=lost_event, actions=actions,
                                 classes=classes, server_alive=server_alive)]
            if trace_rows:
                traces = [self.write('trace-edited.jsonl', trace_rows(list(verdict.rows(traces[0]))))]
        client = list(chat)
        for t in range(end + 1):
            if t in client_gap:
                continue
            everyone_dead = t == (99 if window else 89) and (wipe or window)
            dead = t in deaths or everyone_dead
            client.append(dict(t=EPOCH + t, me=unit(dead=dead, map=189),
                               bots={TANK: unit(dead=everyone_dead), HEAL: unit(x=41 if left else 0, dead=everyone_dead)}))
            if sample:
                sample(t, client[-1])
            if t in client_unreadable:
                client.append(None)
        events = [*extra_events, combat(end, 'spell_aura_removed')]
        for i, t in enumerate(range(6, 77, 7)):
            target = 'client-enemy' if openers and i == 0 else f'client-{i}'
            events.append(combat(t, 'spell_damage', 'Player', target, amount=40))
            if tank_delay is not None and i not in missed:
                events.append(combat(t + tank_delay, 'melee', TANK, target, amount=70))
        if combat_cut is not None:
            events = [event for event in events if verdict.event_time(event).timestamp() <= EPOCH + combat_cut]
        events.sort(key=lambda e: e['time'])
        for seq, event in enumerate(events):
            event['seq'] = seq
        if event_rows:
            events = event_rows(events)
        args = ['--trace', *traces, '--client', self.write('client.jsonl', client),
                '--events', self.write('events.jsonl', events), '--plan', 'scarlet_graveyard']
        if client_cut:
            with (self.directory / 'client.jsonl').open('a', encoding='utf-8') as stream:
                stream.write('{"t":')
        if window:
            args += ['--from', '23:59:32', '--to', '00:01:08']
        if after:
            args += ['--from', after]
        if openers:
            args += ['--openers', self.write('openers.jsonl', [dict(t=EPOCH + 6, mob='client-enemy',
                                                                     mobpos=[5, 0, 0])])]
        if json_output:
            args += ['--json']
        if max_gap is not None:
            args += ['--max-gap', str(max_gap)]
        if split:
            return subprocess.run([sys.executable, str(TOOL), *args], capture_output=True, text=True)
        with patch.object(verdict, 'load_plan', return_value=(189, set(BOSSES))), redirect_stdout(StringIO()) as output:
            code = verdict.main(args)
        return subprocess.CompletedProcess(args, code, output.getvalue(), '')

    def check(self, result, code, rule=None, status='FAIL'):
        self.assertEqual(result.returncode, code, result.stdout + result.stderr)
        report = json.loads(result.stdout)
        if rule:
            self.assertEqual(report['rules'][rule - 1]['status'], status, report)
        return report

    def test_wipe_fails(self):
        self.check(self.recording(wipe=True), 1, 1)
        report = self.check(self.recording(wipe=True, client_gap=(83,)), 1, 1)
        self.assertEqual(report['rules'][0]['wipes'], 1)

    def test_all_dead_after_client_gap_counts_as_wipe(self):
        for options in (dict(client_gap=(88,)), dict(client_unreadable=(88,))):
            with self.subTest(options=options):
                report = self.check(self.recording(wipe=True, **options), 1, 1)
                self.assertEqual(report['rules'][0]['wipes'], 1)

    def test_all_dead_after_unknown_life_state_counts_as_wipe(self):
        def sample(t, row):
            row['me']['c'] = 86 <= t < 89
            if t == 88:
                del row['bots'][HEAL]['dead']

        report = self.check(self.recording(wipe=True, sample=sample), 1, 1)
        self.assertEqual(report['rules'][0]['wipes'], 1)

    def test_wipe_after_unknown_life_state_and_early_release(self):
        def sample(t, row):
            row['me'].update(c=t == 1, dead=t == 2, ghost=t == 3)
            row['bots'][TANK]['dead'] = 5 <= t <= 6
            row['bots'][HEAL].update(c=1 <= t < 6, dead=t == 6)
            if t == 4:
                del row['bots'][TANK]['dead']

        for after in (None, '23:59:37'):
            with self.subTest(after=after):
                report = self.check(self.recording(sample=sample, after=after), 1, 1)
                self.assertEqual(report['rules'][0]['wipes'], 1)

    def test_zero_health_bots_count_toward_wipe_even_with_a_gap(self):
        for gap in ((), (83,)):
            with self.subTest(gap=gap):
                def sample(t, row):
                    if 89 <= t < 95:
                        row['me'].update(dead=True, ghost=False, hp=0)
                        for bot in row['bots'].values():
                            bot.update(hp=0, c=True)

                report = self.check(self.recording(sample=sample, client_gap=gap), 1, 1)
                self.assertEqual(report['rules'][0]['wipes'], 1)
                self.assertIn('joined none recorded', report['rules'][0]['places'][0]['reason'])

    def test_wipe_counts_after_early_release_and_once_per_fight(self):
        def sample(t, row):
            for start in (80, 95):
                if not start <= t < start + 10:
                    continue
                elapsed = t - start
                row['me'].update(c=elapsed < 5, dead=elapsed >= 5, ghost=False)
                row['bots'][TANK]['hp'] = 0 if elapsed in (1, 7) else 100
                row['bots'][HEAL]['hp'] = 0 if elapsed >= 4 else 100

        for after in (None, '00:01:01'):
            with self.subTest(after=after):
                report = self.check(self.recording(end=110, sample=sample, after=after), 1, 1)
                self.assertEqual(report['rules'][0]['wipes'], 2)
                self.assertEqual([place['time'] for place in report['rules'][0]['places']],
                                 [(START + timedelta(seconds=t)).isoformat(timespec='milliseconds') for t in (85, 100)])

    def test_wipe_needs_death_evidence_for_every_member(self):
        for health in ('alive', 'unknown'):
            with self.subTest(health=health):
                def sample(t, row):
                    if t == 89:
                        row['me'].update(dead=True, ghost=True)
                        row['bots'].update({bot: unit(hp=0) for bot in (TANK, HEAL, 'fixture-c')})
                        survivor = unit(hp=100) if health == 'alive' else {'c': False}
                        row['bots']['fixture-d'] = survivor

                status = 'PASS' if health == 'alive' else 'NOT SEEN'
                report = self.check(self.recording(sample=sample), 0 if health == 'alive' else 3, 1, status)
                self.assertEqual(report['rules'][0]['wipes'], 0)

    def test_missing_survivor_sample_does_not_make_a_wipe(self):
        def sample(t, row):
            if 88 <= t <= 90 and t != 89:
                row['bots']['fixture-c'] = unit(hp=100)
            if t == 89:
                row['me'].update(dead=True, ghost=True)
                for bot in row['bots'].values():
                    bot['hp'] = 0

        report = self.check(self.recording(sample=sample), 3, 1, 'NOT SEEN')
        self.assertEqual(report['rules'][0]['wipes'], 0)

    def test_deaths_in_separate_fights_do_not_make_a_wipe(self):
        def sample(t, row):
            if t >= 82:
                row['me'].update(dead=True, ghost=True)
            row['bots'][TANK]['hp'] = 0 if 81 <= t < 86 else 100
            row['bots'][HEAL].update(c=80 <= t < 84 or 90 <= t < 92, hp=0 if t >= 92 else 100)

        report = self.check(self.recording(sample=sample), 0, 1, 'PASS')
        self.assertEqual(report['rules'][0]['wipes'], 0)

    def test_wipe_counts_healer_still_dead_from_previous_fight(self):
        def sample(t, row):
            row['bots'].update({bot: unit(hp=0 if 89 <= t < 93 else 100)
                                for bot in (TANK, 'fixture-c', 'fixture-d')})
            row['bots'][HEAL]['hp'] = 0 if 81 <= t < 93 else 100
            row['me']['c'] = t == 80 or 86 <= t < 89
            if 89 <= t < 93:
                row['me'].update(dead=True, ghost=True)

        report = self.check(self.recording(sample=sample), 1, 1)
        self.assertEqual(report['rules'][0]['wipes'], 1)

    def test_wipe_after_early_release_with_healer_dead_at_start(self):
        for raised, dies_again in ((False, False), (True, False), (True, True)):
            with self.subTest(raised=raised, dies_again=dies_again):
                def sample(t, row):
                    row['me']['c'] = t in (80, 81) or 86 <= t < 90
                    if 90 <= t < 93:
                        row['me'].update(dead=True, ghost=True)
                    row['bots'][TANK]['hp'] = 0 if t == 88 else 100
                    healer_dead = 81 <= t < (87 if raised else 93) or (dies_again and 90 <= t < 93)
                    row['bots'][HEAL]['hp'] = 0 if healer_dead else 100

                wiped = not raised or dies_again
                report = self.check(self.recording(sample=sample), int(wiped), 1, 'FAIL' if wiped else 'PASS')
                self.assertEqual(report['rules'][0]['wipes'], int(wiped))

    def test_same_dead_member_does_not_make_a_wipe_in_two_fights(self):
        def sample(t, row):
            row['me']['c'] = 80 <= t <= 82 or 86 <= t <= 89
            row['bots'][HEAL]['hp'] = 0 if t >= 81 else 100

        report = self.check(self.recording(sample=sample), 0, 1, 'PASS')
        self.assertEqual(report['rules'][0]['wipes'], 0)

    def test_wipe_counts_after_bots_drop_combat_while_player_is_dead(self):
        def sample(t, row):
            if 85 <= t < 93:
                row['me'].update(dead=True, ghost=True)
            for bot in (TANK, HEAL, 'fixture-c', 'fixture-d'):
                row['bots'][bot] = unit(hp=0 if 89 <= t < 93 else 100, c=84 <= t < 89 and t != 87)

        report = self.check(self.recording(sample=sample), 1, 1)
        self.assertEqual(report['rules'][0]['wipes'], 1)

    def test_wipe_reports_first_attacker_joiners_and_healer_mana(self):
        def sample(t, row):
            row['me']['c'] = 84 <= t < 89
            row['bots'][HEAL]['mp'] = 17

        events = [combat(84, 'melee', 'fixture-enemy', 'client-player', target='Player', amount=5),
                  combat(85, 'melee', 'Player', 'client-fixture-enemy', amount=8),
                  combat(86, 'melee', TANK, 'client-fixture-enemy', amount=8),
                  combat(87, 'spell_heal', HEAL, 'client-player', target='Player', amount=12),
                  combat(88, 'melee', 'fixture-other', 'client-player', target='Player', amount=5)]
        report = self.check(self.recording(wipe=True, sample=sample, extra_events=events), 1, 1)
        reason = report['rules'][0]['places'][0]['reason']
        self.assertIn('first recorded attack by enemy 1 on player', reason)
        self.assertIn('joined tank, healer, enemy 2', reason)
        self.assertIn('healer mana 17%', reason)
        self.assertNotIn('fixture-', reason)

    def test_missing_boss_fails(self):
        self.check(self.recording(missing_boss=True), 1, 2)

    def test_slow_tank_fails(self):
        report = self.check(self.recording(tank_delay=4.1), 1, 3)
        self.assertEqual(report['rules'][2]['median'], 4.1)

    def test_bot_left_fails(self):
        self.check(self.recording(left=True), 1, 4)

    def test_bot_left_in_combat_fails(self):
        for continuous in (True, False):
            with self.subTest(continuous=continuous):
                def sample(t, row):
                    row['bots'][HEAL]['c'] = continuous or t % 15 == 0

                self.check(self.recording(left=True, sample=sample), 1, 4)

    def test_idle_nearby_bot_fails_when_player_walks_or_fights(self):
        for walks in (True, False):
            with self.subTest(walks=walks):
                def sample(t, row):
                    row['me'].update(x=(20 - abs(20 - min(t, 40))) * 1.9 if walks else 0, c=not walks)
                    row['bots'][HEAL]['x'] = 0 if walks else 39

                report = self.check(self.recording(sample=sample), 1, 4)
                self.assertEqual(report['rules'][3]['left'], 0)
                self.assertEqual(report['rules'][3]['idle'], 1 if walks else 2)
                self.assertEqual(report['rules'][3]['places'][0]['who'], 'healer')
                reason = 'walked 39.9 yd' if walks else 'fought'
                self.assertIn(f'player {reason}', report['rules'][3]['places'][0]['reason'])

    def test_idle_bot_at_a_distance_reports_what_happened_during_the_window(self):
        for fought in (False, True):
            with self.subTest(fought=fought):
                def sample(t, row):
                    row['me']['c'] = fought and t == 10
                    row['bots'][HEAL]['x'] = 23.4817

                report = self.check(self.recording(sample=sample), 1, 4)
                self.assertEqual(report['rules'][3]['idle'], 1)
                reason = 'fought' if fought else 'stood'
                self.assertIn(f'player {reason}', report['rules'][3]['places'][0]['reason'])

    def test_idle_bot_fails_when_player_walks_38_yards_then_stops(self):
        def sample(t, row):
            row['me']['x'] = min(t, 20) * 1.9

        report = self.check(self.recording(end=95, sample=sample), 1, 4)
        self.assertEqual(report['rules'][3]['left'], 0)
        self.assertEqual(report['rules'][3]['idle'], 1)
        self.assertEqual(report['rules'][3]['places'][0]['who'], 'healer')

    def test_one_idle_bot_fails_when_player_stops_twice_while_walking(self):
        def sample(t, row):
            walking = t - min(5, max(0, t - 6)) - min(5, max(0, t - 17))
            row['me']['x'] = row['bots'][TANK]['x'] = min(walking, 20) * 1.9

        report = self.check(self.recording(sample=sample), 1, 4)
        self.assertEqual(report['rules'][3]['idle'], 1)
        self.assertEqual(report['rules'][3]['places'][0]['who'], 'healer')

    def test_idle_bot_fails_when_player_walks_one_yard_every_two_seconds(self):
        def sample(t, row):
            row['me']['x'] = row['bots'][TANK]['x'] = min(t // 2, 38)

        report = self.check(self.recording(sample=sample), 1, 4)
        self.assertEqual(report['rules'][3]['idle'], 1)

    def test_bots_follow_after_a_break_with_a_step_every_two_seconds(self):
        for pause in (12, 18, 60):
            for delay in (3, 10):
                with self.subTest(pause=pause, delay=delay):
                    departure = 4 + pause

                    def route(seconds):
                        step = max(0, seconds) % 10
                        return 7 * min(step, 10 - step)

                    def sample(t, row):
                        start = 7 * min(t, 4)
                        shuffle = (max(0, min(t, departure - 1) - 4) // 2) % 2
                        row['me']['x'] = start + shuffle + route(t - departure)
                        for bot in row['bots'].values():
                            bot['x'] = start - min(t, 5) + route(t - departure - delay)

                    self.check(self.recording(sample=sample), 0, 4, 'PASS')

    def test_idle_time_starts_when_the_player_leaves_a_break(self):
        for speed in (7, 2.5):
            for delay in (19, 21):
                with self.subTest(speed=speed, delay=delay):
                    def sample(t, row):
                        x = min(38, speed * max(0, t - 60))
                        row['me']['x'] = row['bots'][TANK]['x'] = x
                        row['bots'][HEAL]['x'] = x if t > 60 + delay else 0

                    late = delay > 20
                    report = self.check(self.recording(sample=sample), int(late), 4, 'FAIL' if late else 'PASS')
                    self.assertEqual(report['rules'][3]['idle'], int(late))
                    if late:
                        place = report['rules'][3]['places'][0]
                        self.assertEqual(place['time'], (START + timedelta(seconds=81)).isoformat(timespec='milliseconds'))
                        self.assertIn('player walked 38 yd', place['reason'])

    def test_a_step_out_and_back_does_not_end_a_break(self):
        def sample(t, row):
            row['me']['x'] = 2 if t == 61 else 0

        self.check(self.recording(sample=sample), 0, 4, 'PASS')

    def test_each_departure_starts_its_own_idle_time(self):
        for gap in ((), (102,)):
            with self.subTest(gap=gap):
                def sample(t, row):
                    x = min(38, 2.5 * max(0, t - 60)) - min(38, 2.5 * max(0, t - 100))
                    row['me']['x'] = row['bots'][TANK]['x'] = x
                    row['bots'][HEAL]['x'] = 0 if t <= 79 else 38 if t <= 121 else x

                recording = self.recording(end=140, sample=sample, client_gap=gap)
                report = self.check(recording, 3 if gap else 1, 4, 'NOT SEEN' if gap else 'FAIL')
                self.assertEqual(report['rules'][3]['idle'], int(not gap))
                if not gap:
                    place = report['rules'][3]['places'][0]
                    self.assertEqual(place['time'], (START + timedelta(seconds=121)).isoformat(timespec='milliseconds'))

    def test_bots_follow_after_a_break_with_small_shuffles(self):
        for pause, delay in ((18, 3), (18, 10), (18, 21), (60, 3), (60, 10), (60, 20), (60, 21)):
            with self.subTest(pause=pause, delay=delay):
                departure = 2 + pause
                shuffle = (pause - 1) // 15
                bot_departure = departure + delay

                def route(seconds):
                    step = max(0, seconds) % 10
                    return 7 * min(step, 10 - step)

                def sample(t, row):
                    row['me']['x'] = 7 * min(t, 2) + min(shuffle, max(0, t - 2) // 15) + route(t - departure)
                    for bot in row['bots'].values():
                        bot['x'] = 7 * min(t, 2) + route(t - bot_departure)

                late = delay > 20
                report = self.check(self.recording(sample=sample), int(late), 4, 'FAIL' if late else 'PASS')
                self.assertEqual(report['rules'][3]['left'], 0)
                if late:
                    self.assertGreater(report['rules'][3]['idle'], 0)
                    self.assertEqual(report['rules'][3]['places'][0]['time'],
                                     (START + timedelta(seconds=departure + 21)).isoformat(timespec='milliseconds'))

    def test_successful_item_use_keeps_stationary_bot_active(self):
        def sample(t, row):
            row['me']['c'] = True

        for action in ('use trinket', 'drink', 'food'):
            with self.subTest(action=action):
                actions = [(t, 'server-b', action, 'OK') for t in range(10, 100, 10)]
                actions += [(t, 'server-a', 'healing potion', 'OK') for t in range(10, 100, 10)]
                report = self.check(self.recording(sample=sample, actions=actions), 0, 4, 'PASS')
                self.assertEqual(report['rules'][3]['idle'], 0)

    def test_seated_recovery_counts_as_activity(self):
        for bar, sitting in (('mp', True), ('hp', True), (None, True), ('mp', None)):
            with self.subTest(bar=bar, sitting=sitting):
                def sample(t, row):
                    row['me']['x'] = min(18, 7 * max(0, t - 25)) + max(0, min(t, 49) - 28)
                    row['bots'][TANK]['x'] = row['me']['x']
                    healer = row['bots'][HEAL]
                    healer.update(x=7 * max(0, min(t, 53) - 48), mp=100, hp=100)
                    if sitting is not None:
                        healer['sit'] = sitting and t <= 30
                    if bar:
                        healer[bar] = min(t, 30) // 3 * 10

                idle = int(not (bar and sitting))
                report = self.check(self.recording(sample=sample), idle, 4, 'FAIL' if idle else 'PASS')
                self.assertEqual(report['rules'][3]['idle'], idle)

    def test_standing_recovery_during_a_break(self):
        for bar in ('mp', 'hp_pct'):
            with self.subTest(bar=bar):
                def sample(t, row):
                    row['bots'][HEAL].update(x=17, sit=False, **{bar: min(100, t)})

                report = self.check(self.recording(sample=sample, classes=('warrior', 'hunter')), 0, 4, 'PASS')
                self.assertEqual(report['rules'][3]['idle'], 0)

    def test_movement_findings_describe_the_player(self):
        for x, fighting, reason in ((0, False, 'walked 30 yd'), (50, False, 'stood'), (50, True, 'fought')):
            with self.subTest(x=x, fighting=fighting):
                def sample(t, row):
                    player_x = min(max(0, t - 60) * 3, 30) if not x else 0
                    row['me'].update(x=player_x, c=fighting)
                    row['bots'][TANK].update(x=player_x, c=fighting)
                    row['bots'][HEAL].update(x=x, hp_pct=100, mp=100, sit=False)

                actions = [(t, 'server-a', 'healing potion', 'OK') for t in range(10, 100, 10)]
                report = self.check(self.recording(sample=sample, actions=actions), 1, 4)
                finding = report['rules'][3]
                self.assertEqual(finding['idle'], 1)
                self.assertEqual(finding['left'], int(bool(x)))
                for place in finding['places']:
                    self.assertIn(f'player {reason}', place['reason'])

    def test_seated_recovery_expires_after_five_seconds(self):
        def sample(t, row):
            row['me']['c'] = t <= 85
            row['bots'][HEAL].update(sit=True, mp=100 if t else 99)

        report = self.check(self.recording(sample=sample), 1, 4)
        self.assertEqual(report['rules'][3]['places'][0]['time'],
                         (START + timedelta(seconds=27)).isoformat(timespec='milliseconds'))

    def test_checks_waits_and_failed_item_use_leave_stationary_bot_idle(self):
        def sample(t, row):
            row['me']['x'] = row['bots'][TANK]['x'] = min(t, 38)

        for action, outcome in [('check values', 'OK'), ('check mount state', 'OK'),
                                ('wait for attack keep safe distance', 'OK'), ('use trinket', 'FAILED')]:
            with self.subTest(action=action, outcome=outcome):
                actions = [(t, 'server-b', action, outcome) for t in range(5, 100, 5)]
                report = self.check(self.recording(sample=sample, actions=actions), 1, 4)
                self.assertEqual(report['rules'][3]['idle'], 1)

    def test_client_casts_hits_and_heals_keep_bot_active(self):
        def sample(t, row):
            row['me']['c'] = t <= 85

        for kind in ('spell_start', 'spell_go', 'melee', 'spell_heal'):
            with self.subTest(kind=kind):
                fields = {'amount': 5} if kind in ('melee', 'spell_heal') else {'spell_id': 123}
                if kind == 'spell_heal':
                    fields.update(target='Player', target_guid='client-player')
                events = [combat(t, kind, HEAL, **fields) for t in range(10, 90, 10)]
                self.check(self.recording(sample=sample, extra_events=events), 0, 4, 'PASS')

    def test_misses_and_periodic_ticks_leave_bot_idle(self):
        def sample(t, row):
            row['me']['c'] = t <= 85

        for kind, fields in [('melee', {'data': {'reason': 'miss'}}), ('spell_periodic_damage', {'amount': 5})]:
            with self.subTest(kind=kind):
                events = [combat(t, kind, HEAL, **fields) for t in range(10, 90, 10)]
                report = self.check(self.recording(sample=sample, extra_events=events), 1, 4)
                self.assertEqual(report['rules'][3]['idle'], 1)

    def test_bot_must_walk_more_than_three_yards_to_reset_idle_time(self):
        for walks in (False, True):
            with self.subTest(walks=walks):
                def sample(t, row):
                    row['me']['c'] = t <= 85
                    row['bots'][HEAL]['x'] = abs((t % 40) - 20) / 2 if walks else min(t / 2, 3)

                report = self.check(self.recording(sample=sample), 0 if walks else 1, 4, 'PASS' if walks else 'FAIL')
                if not walks:
                    first = report['rules'][3]['places'][0]['time']
                    self.assertEqual(first, (START + timedelta(seconds=21)).isoformat(timespec='milliseconds'))

    def test_missing_raise_fails(self):
        def sample(t, row):
            row['me']['released'] = False

        report = self.check(self.recording(end=380, deaths=range(20, 381), sample=sample), 1, 5)
        self.assertEqual(report['rules'][4]['raises'], 0)

    def test_six_minutes_dead_with_known_release_state(self):
        for gap in ((), (200,)):
            with self.subTest(gap=gap):
                def sample(t, row):
                    row['me'].update(c=17 <= t < 20, ghost=False)

                def event_rows(events):
                    for event in events:
                        if verdict.event_time(event) >= START + timedelta(seconds=20):
                            event['seq'] += 1
                    return events

                events = [combat(t, 'spell_aura_removed') for t in (17, 20)]
                recorded = self.recording(end=380, deaths=range(20, 381), sample=sample, client_gap=gap,
                                          extra_events=events, event_rows=event_rows)
                report = self.check(recorded, 3 if gap else 1, 5, 'NOT SEEN' if gap else 'FAIL')
                if not gap:
                    self.assertEqual(report['rules'][4]['places'][0]['reason'], 'no bot raise within six minutes')

    def test_clean_recording(self):
        report = self.check(self.recording(), 0, 5, 'NOT NEEDED')
        self.assertEqual(report['rules'][2]['count'], 11)
        self.assertEqual(report['rules'][2]['median'], 2.0)
        self.assertEqual(report['rules'][2]['never'], 0)

    def test_cut_client_line_after_window_does_not_affect_verdict(self):
        self.check(self.recording(client_cut=True), 3, 4, 'NOT SEEN')
        self.check(self.recording(window=True, client_cut=True), 0, 4, 'PASS')

    def test_server_silences_reset_left_and_report_each_long_gap(self):
        def sample(t, row):
            row['bots'][HEAL]['x'] = 45 if 20 <= t < 55 else 0

        gap = {t / 2 for t in (*range(61, 116), *range(121, 134), *range(141, 146), *range(181, 192))}
        options = dict(gap=gap, sample=sample)
        report = self.check(self.recording(**options), 3, 4, 'NOT SEEN')
        self.assertEqual(report['rules'][3]['left'], 0)
        self.assertEqual([silence['seconds'] for silence in report['server_silences']], [28, 7])
        self.assertEqual(report['short_server_silences'], dict(count=2, seconds=9))
        result = self.recording(**options, json_output=False)
        silence = [line for line in result.stdout.splitlines() if 'server silent for' in line]
        self.assertEqual(silence, [
            f"{(START + timedelta(seconds=at)).isoformat(timespec='milliseconds')} server silent for {duration} s"
            for at, duration in ((30, 28), (60, 7))
        ])
        self.assertIn('2 short server silences, 9 s total', result.stdout)

    def test_real_left_failure_survives_beside_server_silence(self):
        for first, last, failure in ((5, 30, 26), (58, 83, 79)):
            with self.subTest(first=first):
                def sample(t, row):
                    row['bots'][HEAL]['x'] = 45 if first <= t <= last else 0

                gap = {t / 2 for t in range(61, 116)}
                report = self.check(self.recording(gap=gap, sample=sample), 1, 4)
                left = report['rules'][3]
                self.assertEqual(left['left'], 1)
                self.assertTrue(any(place['time'] == (START + timedelta(seconds=failure)).isoformat(timespec='milliseconds')
                                    and 'over 40 yd' in place['reason'] for place in left['places']))

        def sample(t, row):
            row['bots'][HEAL]['x'] = 45 if 20 <= t < 55 else 0

        for keep in ('frame', 'action'):
            with self.subTest(keep=keep):
                def trace_rows(rows):
                    for row in rows:
                        if row['k'] != 'frame' or not 30_000 < row['t'] < 58_000:
                            yield row
                        elif keep == 'frame':
                            yield dict(row, bots=row['bots'][:1])
                        else:
                            yield dict(k='action', t=row['t'], g='server-a', name='check values', res='FAILED')

                report = self.check(self.recording(sample=sample, trace_rows=trace_rows), 1, 4)
                self.assertEqual(report['rules'][3]['left'], 1)

    def test_missing_bot_position_resets_only_that_bot(self):
        for other_far in (False, True):
            with self.subTest(other_far=other_far):
                def sample(t, row):
                    row['bots'][TANK]['x'] = 45 if other_far and t >= 70 else 0
                    healer = row['bots'][HEAL]
                    healer['x'] = 45 if t >= 70 else 0
                    if t == 85:
                        healer['x'] = None
                    if t == 86:
                        del healer['z']
                    if t == 87:
                        row['bots'][HEAL] = None

                report = self.check(self.recording(sample=sample), 1 if other_far else 3, 4,
                                    'FAIL' if other_far else 'NOT SEEN')
                self.assertEqual(report['rules'][3]['left'], int(other_far))
                self.assertEqual(report['rules'][3]['idle'], int(other_far))

    def test_client_chat_rows_are_skipped(self):
        chat = [dict(t=EPOCH, chat='sample text'), dict(chat='sample text')]
        for samples in (True, False):
            with self.subTest(samples=samples):
                options = dict(chat=chat, client_gap=() if samples else range(101))
                report = self.check(self.recording(**options), 0 if samples else 3, 4, 'PASS' if samples else 'NOT SEEN')
                self.assertEqual(report['rules'][0]['status'], 'PASS' if samples else 'NOT SEEN')
                self.assertEqual(report['rules'][4]['status'], 'NOT NEEDED' if samples else 'NOT SEEN')
                self.assertIn('skipped 2 non-sample client rows', self.recording(**options, json_output=False).stdout)

    def test_tank_death_in_either_recording_prevents_idle(self):
        for source in ('trace', 'combat', 'client'):
            with self.subTest(source=source):
                def sample(t, row):
                    row['me']['c'] = t >= 80
                    row['bots'][HEAL]['x'] = (t % 2) * 5
                    if source == 'client':
                        row['bots'][TANK]['dead'] = t >= 85

                events = [combat(85, 'unit_died', target_guid=f'client-{TANK}')] if source == 'combat' else []
                alive = {'trace': lambda t: t < 85, 'combat': lambda t: None}.get(source)
                report = self.check(self.recording(end=110, sample=sample, extra_events=events, server_alive=alive),
                                    0, 4, 'PASS')
                self.assertEqual(report['rules'][3]['idle'], 0)

        def sample(t, row):
            row['me']['c'] = t >= 80
            row['bots'][HEAL]['x'] = (t % 2) * 5

        report = self.check(self.recording(end=110, sample=sample, server_alive=lambda t: not 80 <= t < 87), 1, 4)
        self.assertEqual(report['rules'][3]['idle'], 1)
        self.assertEqual(report['rules'][3]['places'][0]['time'],
                         (START + timedelta(seconds=108)).isoformat(timespec='milliseconds'))

    def test_zero_health_tank_is_neither_idle_nor_left(self):
        def sample(t, row):
            row['me']['c'] = t >= 80
            row['bots'][HEAL]['x'] = (t % 2) * 5
            if t >= 80:
                row['bots'][TANK].update(hp=0, x=45)

        report = self.check(self.recording(end=110, sample=sample), 0, 4, 'PASS')
        self.assertEqual((report['rules'][3]['idle'], report['rules'][3]['left']), (0, 0))

    def test_unconfirmed_combat_death_does_not_hide_left_behind_bot(self):
        def sample(t, row):
            if t >= 50:
                row['bots'][HEAL]['x'] = 45

        events = [combat(20, 'unit_died', target=HEAL, target_guid=f'client-{HEAL}')]
        report = self.check(self.recording(sample=sample, extra_events=events), 1, 4)
        self.assertEqual(report['rules'][3]['left'], 1)

    def test_raise_is_not_needed_if_no_bot_class_can_raise(self):
        for cls in ('mage', 'priest', 'paladin', 'shaman', 'druid', None):
            with self.subTest(cls=cls):
                def sample(t, row):
                    row['me']['released'] = False

                no_raiser = cls == 'mage'
                report = self.check(self.recording(end=380, deaths=range(20, 381), sample=sample, classes=('warrior', cls)),
                                    0 if no_raiser else 1, 5, 'NOT NEEDED' if no_raiser else 'FAIL')
                if no_raiser:
                    self.assertEqual(report['rules'][4]['places'][0]['reason'], 'no bot class in the party can raise')

    def test_trace_started_outside_judges_from_first_dungeon_frame(self):
        for map_source in ('client', 'frame', 'event'):
            with self.subTest(map_source=map_source):
                def trace_rows(rows):
                    rows[0]['map'] = 1
                    for index, row in enumerate(rows):
                        if map_source == 'frame' and row['k'] == 'frame':
                            row['map'] = 1 if row['t'] < 4500 else 189
                        if map_source == 'event' and row['k'] == 'frame' and row['t'] == 4500:
                            rows.insert(index, dict(k='event', ev='map', map=189, t=4500))
                            rows[-1]['counters']['records'] += 1
                            break
                    return rows

                def sample(t, row):
                    row['me']['map'] = 189 if map_source == 'client' and t >= 4 else 1
                    if t < 4:
                        for unit in (row['me'], *row['bots'].values()):
                            unit['dead'] = True

                report = self.check(self.recording(trace_rows=trace_rows, sample=sample, after='23:59:30'), 0)
                entry = 4 if map_source == 'client' else 4.5
                timestamp = (START + timedelta(seconds=entry)).isoformat(timespec='milliseconds')
                self.assertEqual(report['trace_windows'][0]['start'], timestamp)
                if map_source == 'client':
                    result = self.recording(trace_rows=trace_rows, sample=sample, json_output=False)
                    self.assertIn(f'trace 1 judged from {timestamp}', result.stdout)

    def test_ghost_runback_preserves_trace_coverage(self):
        def sample(t, row):
            if 78 <= t < 86:
                row['me'].update(map=1, ghost=True)

        report = self.check(self.recording(deaths=range(78, 86), sample=sample), 0)
        self.assertEqual(report['rules'][1]['killed'], 2)
        self.assertEqual(report['rules'][4]['runbacks'], 1)
        self.assertEqual(report['server_silences'], [])

    def test_wipe_after_release_without_return_fails(self):
        def sample(t, row):
            if t >= 78:
                row['me'].update(map=1, ghost=True)
            if t >= 89:
                for bot in row['bots'].values():
                    bot['dead'] = True

        report = self.check(self.recording(deaths=range(77, 101), sample=sample), 1, 1)
        self.assertEqual(report['rules'][0]['wipes'], 1)
        self.assertEqual(report['rules'][1]['killed'], 2)

    def test_explicit_start_exposes_late_trace_and_keeps_earlier_wipe(self):
        def late_trace(rows):
            kept = [row for row in rows if row['k'] == 'header' or row['t'] >= 4000 or row['k'] == 'party']
            kept[0]['start_unix'] += 4
            for row in kept[1:]:
                row['t'] = max(0, row['t'] - 4000)
            kept[-1]['counters']['records'] = len(kept) - 1
            return kept

        for dead_at in ((), (1,), (1, 2, 3)):
            with self.subTest(dead_at=dead_at):
                def sample(t, row):
                    if t in dead_at:
                        for unit in (row['me'], *row['bots'].values()):
                            unit['dead'] = True

                report = self.check(self.recording(trace_rows=late_trace, after='23:59:32', sample=sample),
                                    1 if dead_at else 3, 4, 'NOT SEEN')
                self.assertEqual(report['rules'][0]['wipes'], int(bool(dead_at)))
                if dead_at:
                    self.assertEqual(report['rules'][0]['status'], 'FAIL')

    def test_wrong_empty_and_cut_traces_are_incomplete(self):
        for label, trace_rows in (
            ('wrong map', lambda rows: [dict(rows[0], map=1), *rows[1:]]),
            ('empty', lambda rows: []),
            ('cut', lambda rows: rows[:-1]),
        ):
            with self.subTest(trace=label):
                def sample(t, row):
                    if label == 'wrong map':
                        row['me']['map'] = 1

                report = self.check(self.recording(trace_rows=trace_rows, sample=sample), 3, 4, 'NOT SEEN')
                if label == 'wrong map':
                    self.assertEqual(report['trace_windows'][0]['maps'], [1])
                    self.assertEqual(report['rules'][1]['killed'], 0)
                    result = self.recording(trace_rows=trace_rows, sample=sample, json_output=False)
                    self.assertIn('trace 1 refused, no dungeon frames (map 1)', result.stdout)

    def test_combat_sequence_holes_need_missing_time_during_a_fight(self):
        for gap in (1.5, 3):
            for fighting in (True, False):
                with self.subTest(gap=gap, fighting=fighting):
                    def sample(t, row):
                        row['me']['c'] = fighting and 80 <= t <= 83

                    def event_rows(events):
                        for seq, event in enumerate(events):
                            event['seq'] = seq + 4 * (START + timedelta(seconds=80) <= verdict.event_time(event))
                            event['seq'] += 7 * (START + timedelta(seconds=80 + gap) <= verdict.event_time(event))
                        return events

                    extra = [combat(t, 'spell_aura_removed') for t in (79, 80, 80 + gap)]
                    report = self.check(self.recording(sample=sample, extra_events=extra, event_rows=event_rows),
                                        3 if gap == 3 and fighting else 0)
                    self.assertEqual(report['missing_combat_numbers'], 11 if gap == 1.5 else 4)
                    status = 'NOT SEEN' if gap == 3 and fighting else 'PASS'
                    self.assertEqual([rule['status'] for rule in report['rules'][2:4]], [status, status])
                    if gap == 1.5 and fighting:
                        result = self.recording(sample=sample, extra_events=extra, event_rows=event_rows,
                                                json_output=False)
                        self.assertEqual(result.stdout.count('11 numbers missing, no time missing'), 1)

    def test_trace_gap_leaves_missing_boss_not_seen(self):
        self.check(self.recording(missing_boss=True, gap=(45,)), 3, 2, 'NOT SEEN')

    def test_client_gap_limit(self):
        for seconds, skipped in ((1.6, ()), (8, range(41, 48)), (10, range(41, 50))):
            for limit in (None, 9):
                with self.subTest(seconds=seconds, limit=limit):
                    def sample(t, row):
                        if seconds == 1.6 and t == 41:
                            row['t'] += 0.6

                    seen = limit is not None and seconds <= limit
                    report = self.check(self.recording(sample=sample, client_gap=skipped, max_gap=limit),
                                        0 if seen else 3)
                    self.assertEqual([report['rules'][i]['status'] for i in (0, 3, 4)],
                                     ['PASS', 'PASS', 'NOT NEEDED'] if seen else ['NOT SEEN'] * 3)
                    self.assertEqual(report['max_gap'], limit or 1.5)
                    self.assertEqual('client gap limit 9 s' in report['summary'], limit == 9)

        result = self.recording(client_gap=range(41, 48), max_gap=9, json_output=False)
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout.count('client gap limit 9 s'), 2)

    def test_client_gaps_before_from_do_not_affect_verdict(self):
        for options in (dict(client_gap=(2, 3)), dict(client_gap=(4,)), dict(client_unreadable=(3,))):
            with self.subTest(options=options):
                report = self.check(self.recording(after='23:59:35', **options), 0)
                self.assertEqual([report['rules'][i]['status'] for i in (0, 3, 4)], ['PASS', 'PASS', 'NOT NEEDED'])

    def test_client_gaps_after_from_leave_verdict_not_seen(self):
        for options in (dict(client_gap=(59, 60)), dict(client_gap=range(4, 7)), dict(client_unreadable=(59,))):
            with self.subTest(options=options):
                report = self.check(self.recording(after='23:59:35', **options), 3)
                self.assertEqual([report['rules'][i]['status'] for i in (0, 3, 4)], ['NOT SEEN'] * 3)

    def test_client_gap_limit_keeps_trace_gap(self):
        report = self.check(self.recording(missing_boss=True, gap=(45,), max_gap=9), 3, 2, 'NOT SEEN')
        self.assertEqual(report['rules'][3]['status'], 'NOT SEEN')

    def test_client_gap_limit_out_of_range(self):
        for limit in (1.49, 10.01, 'nan'):
            with self.subTest(limit=limit):
                result = self.recording(split=True, max_gap=limit)
                self.assertEqual(result.returncode, 2)
                self.assertIn('between 1.5 and 10', result.stderr)

    def test_twenty_second_rules_need_evidence_at_both_ends_of_a_gap(self):
        for start in (75, 83):
            for far in (False, True):
                with self.subTest(start=start, far=far):
                    def sample(t, row):
                        row['me']['c'] = t >= start
                        row['bots'][HEAL]['x'] = 45 if far and t >= start else 0

                    actions = [(t, 'server-a', 'healing potion', 'OK') for t in (85, 95)]
                    late = start == 75
                    report = self.check(self.recording(sample=sample, client_gap=range(76, 83), max_gap=9,
                                                       actions=actions), int(late), 4, 'FAIL' if late else 'PASS')
                    self.assertEqual(report['rules'][3]['idle'], int(late))
                    self.assertEqual(report['rules'][3]['left'], int(late and far))

    def test_sampled_recovery_at_start_of_gap_holds_idle_timer(self):
        def sample(t, row):
            row['me']['c'] = t >= 70
            row['bots'][HEAL].update(sit=70 <= t <= 75, mp=min(t, 75))

        actions = [(t, 'server-a', 'healing potion', 'OK') for t in (85, 95)]
        report = self.check(self.recording(sample=sample, client_gap=range(76, 83), max_gap=9, actions=actions),
                            0, 4, 'PASS')
        self.assertEqual(report['rules'][3]['idle'], 0)

    def test_missing_trace_record_with_no_frame_gap(self):
        self.check(self.recording(missing_boss=True, lost_event=True), 3, 2, 'NOT SEEN')

    def test_two_traces_across_midnight_and_text_summary(self):
        result = self.recording(split=True, window=True, json_output=False)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        lines = result.stdout.splitlines()
        self.assertEqual([line[0] for line in lines[:5]], list('12345'))
        self.assertEqual(lines[-1], 'PLAYER-LED PASS plan=scarlet_graveyard wipes=0 bosses=2/2 '
                                    'tank_median=2.0 left=0 raises=0')
        self.assertNotIn('fixture-', result.stdout)

    def test_tank_dead_openers_are_not_counted(self):
        def sample(t, row):
            row['bots'][TANK]['dead'] = t >= 20

        for source in ('trace', 'client'):
            with self.subTest(source=source):
                options = dict(server_alive=lambda t: t < 20) if source == 'trace' else dict(sample=sample)
                report = self.check(self.recording(**options), 3, 3, 'NOT SEEN')
                tank = report['rules'][2]
                self.assertEqual((tank['count'], tank['tank_dead']), (2, 9))
                result = self.recording(**options, json_output=False)
                self.assertIn('tank dead: 9', result.stdout)

    def test_tank_stay_order_openers_are_not_counted(self):
        chat = [dict(t=EPOCH + 15, chat='TortoiseBots: stay FIXTURE-A: ok order 4'),
                dict(t=EPOCH + 50, chat='TortoiseBots: follow fixture-a: ok order 5')]
        report = self.check(self.recording(chat=chat), 3, 3, 'NOT SEEN')
        tank = report['rules'][2]
        self.assertEqual((tank['count'], tank['tank_stay']), (6, 5))
        result = self.recording(chat=chat, json_output=False)
        self.assertIn('tank on stay: 5', result.stdout)

    def test_tank_stay_ends_on_free_guard_or_group_follow(self):
        stay = dict(t=EPOCH + 15, chat='TortoiseBots: stay FIXTURE-A: ok order 4')
        ends = ['TortoiseBots: free fixture-a: ok',
                'TortoiseBots: guard fixture-a: ok',
                'TortoiseBots: follow: ok 2 bot(s)',
                'TortoiseBots: free: ok 2 bot(s)',
                'TBM:ACTION_ACK|free|party|2|-']
        for line in ends:
            with self.subTest(line=line):
                chat = [stay, dict(t=EPOCH + 18, chat=line)]
                report = self.check(self.recording(chat=chat), 0, 3, 'PASS')
                tank = report['rules'][2]
                self.assertEqual((tank['count'], tank['tank_stay']), (11, 0))

    def test_tank_target_at_opener_needs_a_fresh_held_sample(self):
        openers = list(range(6, 77, 7))

        def target_rows(mode):
            def edit(rows):
                rows = list(rows)
                for row in rows:
                    if row['k'] != 'frame':
                        continue
                    for i, opener in enumerate(openers):
                        start = opener * 1000
                        mob = dict(g=f'client-{i}', x=0, y=0, z=0, hp=100)
                        if mode == 'held' and start <= row['t'] <= start + 4000:
                            row['mobs'].append({**mob, 'tg': 'server-a'})
                        elif mode == 'left' and start <= row['t'] <= start + 1500:
                            target = 'server-a' if row['t'] < start + 1500 else 'server-b'
                            row['mobs'].append({**mob, 'tg': target})
                        elif mode == 'stale' and row['t'] == start - 1500:
                            row['mobs'].append({**mob, 'tg': 'server-a'})
                        elif mode == 'hit' and row['t'] == start:
                            row['mobs'].append({**mob, 'tg': 'server-a'})
                return rows
            return edit

        deaths = [combat(t + 6, 'unit_died', target_guid=f'client-{i}') for i, t in enumerate(openers)]
        report = self.check(self.recording(tank_delay=None, trace_rows=target_rows('held')), 0, 3, 'PASS')
        self.assertEqual((report['rules'][2]['count'], report['rules'][2]['median']), (11, 0.0))
        report = self.check(self.recording(trace_rows=target_rows('hit')), 0, 3, 'PASS')
        self.assertEqual(report['rules'][2]['median'], 0.0)
        for mode in ('left', 'stale'):
            with self.subTest(mode=mode):
                report = self.check(self.recording(tank_delay=None, trace_rows=target_rows(mode),
                                                   extra_events=deaths), 1, 3, 'FAIL')
                self.assertEqual(report['rules'][2]['never'], 11)

    def test_tank_clock_stops_when_enemy_targets_or_strikes_tank(self):
        def target_rows(rows):
            rows = list(rows)
            for row in rows:
                if row['k'] == 'frame' and row['t'] > 0 and row['t'] % 7000 == 0 and row['t'] <= 77000:
                    index = int(row['t']) // 7000 - 1
                    row['mobs'].append(dict(g=f'client-{index}', x=0, y=0, z=0, hp=100, tg='server-a'))
            return rows

        strikes = [combat(t + 1, 'melee', str(i), 'client-tank', target=TANK, amount=5)
                   for i, t in enumerate(range(6, 77, 7))]
        for label, options in (('trace target', dict(trace_rows=target_rows)),
                               ('combat strike', dict(extra_events=strikes))):
            with self.subTest(source=label):
                report = self.check(self.recording(tank_delay=4.1, **options), 0, 3, 'PASS')
                self.assertEqual(report['rules'][2]['median'], 1.0)

    def test_one_cast_is_one_opener(self):
        def event_rows(events):
            rows = []
            for i in range(6):
                rows.append(combat(10, 'spell_damage', 'Player', f'client-a{i}', amount=40, spell_id=122))
                rows.append(combat(11, 'melee', TANK, f'client-a{i}', amount=70))
            for i in range(4):
                rows.append(combat(30, 'spell_damage', 'Player', f'client-b{i}', amount=40, spell_id=122))
                rows.append(combat(35, 'melee', TANK, f'client-b{i}', amount=70))
            rows.append(combat(100, 'spell_aura_removed'))
            rows.sort(key=lambda event: event['time'])
            for seq, event in enumerate(rows):
                event['seq'] = seq
            return rows

        report = self.check(self.recording(tank_delay=None, event_rows=event_rows), 3, 3, 'NOT SEEN')
        tank = report['rules'][2]
        self.assertEqual((tank['count'], tank['median']), (2, 3.0))

    def test_recorded_casts_are_separate_openers(self):
        for cast_kind in ('spell_go', 'spell_cast_success'):
            for gap in (1.0, 1.01, 0.8):
                with self.subTest(cast_kind=cast_kind, gap=gap):
                    def event_rows(events):
                        rows = []
                        for i in range(10):
                            when = 10 + i * gap
                            target = f'client-enemy-{i}'
                            rows.append(combat(when, cast_kind, 'Player', target, spell_id=122))
                            rows.append(combat(when, 'spell_damage', 'Player', target, amount=40, spell_id=122))
                            rows.append(combat(when + 2, 'melee', TANK, target, amount=70))
                        rows.append(combat(100, 'spell_aura_removed'))
                        rows.sort(key=lambda event: event['time'])
                        for seq, event in enumerate(rows):
                            event['seq'] = seq
                        return rows

                    report = self.check(self.recording(tank_delay=None, event_rows=event_rows), 0, 3, 'PASS')
                    tank = report['rules'][2]
                    self.assertEqual((tank['count'], tank['median']), (10, 2.0))

    def test_one_area_cast_with_spread_hits_is_one_opener(self):
        def event_rows(events):
            rows = [combat(10, 'spell_go', 'Player', 'client-a0', spell_id=456)]
            for i in range(5):
                target = f'client-a{i}'
                rows.append(combat(10 + i / 10, 'spell_damage', 'Player', target, amount=40, spell_id=456))
                rows.append(combat(12, 'melee', TANK, target, amount=70))
            rows.append(combat(100, 'spell_aura_removed'))
            rows.sort(key=lambda event: event['time'])
            for seq, event in enumerate(rows):
                event['seq'] = seq
            return rows

        report = self.check(self.recording(tank_delay=None, event_rows=event_rows), 3, 3, 'NOT SEEN')
        tank = report['rules'][2]
        self.assertEqual((tank['count'], tank['median']), (1, 1.8))

    def test_without_cast_rows_window_starts_at_first_hit(self):
        def event_rows(events):
            rows = []
            for at, target in ((10.0, 'client-a'), (10.8, 'client-b'), (11.2, 'client-c')):
                rows.append(combat(at, 'spell_damage', 'Player', target, amount=40, spell_id=789))
                rows.append(combat(at + 2, 'melee', TANK, target, amount=70))
            rows.append(combat(100, 'spell_aura_removed'))
            rows.sort(key=lambda event: event['time'])
            for seq, event in enumerate(rows):
                event['seq'] = seq
            return rows

        report = self.check(self.recording(tank_delay=None, event_rows=event_rows), 3, 3, 'NOT SEEN')
        self.assertEqual(report['rules'][2]['count'], 2)

    def test_without_cast_rows_second_hit_on_enemy_starts_group(self):
        def event_rows(events):
            rows = [
                combat(10, 'spell_damage', 'Player', 'client-a', amount=40, spell_id=790),
                combat(10.2, 'spell_damage', 'Player', 'client-a', amount=40, spell_id=790),
                combat(10.5, 'spell_damage', 'Player', 'client-b', amount=40, spell_id=790),
                combat(12, 'melee', TANK, 'client-a', amount=70),
                combat(12.5, 'melee', TANK, 'client-b', amount=70),
                combat(100, 'spell_aura_removed'),
            ]
            rows.sort(key=lambda event: event['time'])
            for seq, event in enumerate(rows):
                event['seq'] = seq
            return rows

        report = self.check(self.recording(tank_delay=None, event_rows=event_rows), 3, 3, 'NOT SEEN')
        self.assertEqual(report['rules'][2]['count'], 2)

    def test_periodic_damage_does_not_open_a_new_group(self):
        def event_rows(events):
            rows = [
                combat(10, 'spell_damage', 'Player', 'client-a', amount=40, spell_id=321),
                combat(11, 'melee', TANK, 'client-a', amount=70),
                combat(16, 'spell_periodic_damage', 'Player', 'client-a', amount=20, spell_id=321),
                combat(17, 'melee', TANK, 'client-a', amount=70),
                combat(100, 'spell_aura_removed'),
            ]
            rows.sort(key=lambda event: event['time'])
            for seq, event in enumerate(rows):
                event['seq'] = seq
            return rows

        report = self.check(self.recording(tank_delay=None, event_rows=event_rows), 3, 3, 'NOT SEEN')
        tank = report['rules'][2]
        self.assertEqual((tank['count'], tank['median']), (1, 1.0))

    def test_periodic_hit_without_group_opens_nothing(self):
        def event_rows(events, kind):
            rows = []
            for i in range(9):
                target = f'client-{i}'
                rows.append(combat(10 + 2 * i, 'spell_damage', 'Player', target, amount=40, spell_id=100))
                rows.append(combat(11 + 2 * i, 'melee', TANK, target, amount=70))
            rows.append(combat(32, kind, 'Player', 'client-extra', amount=20, spell_id=200))
            rows.append(combat(33, 'melee', TANK, 'client-extra', amount=70))
            rows.append(combat(100, 'spell_aura_removed'))
            rows.sort(key=lambda event: event['time'])
            for seq, event in enumerate(rows):
                event['seq'] = seq
            return rows

        for kind, code, count, status in (('spell_periodic_damage', 3, 9, 'NOT SEEN'),
                                          ('spell_damage', 0, 10, 'PASS')):
            with self.subTest(kind=kind):
                report = self.check(self.recording(tank_delay=None,
                                                   event_rows=lambda events: event_rows(events, kind)),
                                    code, 3, status)
                self.assertEqual(report['rules'][2]['count'], count)

    def test_periodic_hit_without_group_keeps_last_damage_time(self):
        def event_rows(events):
            rows = []
            for i in range(9):
                target = f'client-{i}'
                rows.append(combat(10 + 2 * i, 'spell_damage', 'Player', target, amount=40, spell_id=100))
                rows.append(combat(11 + 2 * i, 'melee', TANK, target, amount=70))
            rows.append(combat(32, 'spell_periodic_damage', 'Player', 'client-extra', amount=20, spell_id=200))
            rows.append(combat(35, 'spell_damage', 'Player', 'client-extra', amount=40, spell_id=200))
            rows.append(combat(36, 'melee', TANK, 'client-extra', amount=70))
            rows.append(combat(100, 'spell_aura_removed'))
            rows.sort(key=lambda event: event['time'])
            for seq, event in enumerate(rows):
                event['seq'] = seq
            return rows

        report = self.check(self.recording(tank_delay=None, event_rows=event_rows), 3, 3, 'NOT SEEN')
        self.assertEqual(report['rules'][2]['count'], 9)

    def test_helpers_beside_the_tank_result_stay_counted(self):
        def trace_rows(rows):
            rows = list(rows)
            for row in rows:
                if row['k'] != 'frame':
                    continue
                if row['t'] == 7000:
                    row['mobs'].append(dict(g='client-0', x=0, y=0, z=0, hp=100, tg='helper-1'))
                if row['t'] == 14000:
                    row['mobs'].append(dict(g='client-1', x=0, y=0, z=0, hp=100, tg='server-b'))
            return rows

        report = self.check(self.recording(trace_rows=trace_rows), 0, 3, 'PASS')
        tank = report['rules'][2]
        self.assertEqual((tank['count'], tank['on_helpers']), (11, 1))
        result = self.recording(trace_rows=trace_rows, json_output=False)
        self.assertIn('on helpers, not on the party: 1', result.stdout)

    def test_quick_death_uses_place_and_time_across_guid_formats(self):
        report = self.check(self.recording(openers=True), 0)
        self.assertEqual(report['rules'][2]['count'], 10)
        self.assertEqual(report['rules'][2]['quick_deaths'], 1)

    def test_never_tank_hit(self):
        deaths = [combat(t + 6, 'unit_died', target_guid=f'client-{i}') for i, t in enumerate(range(6, 77, 7))]
        report = self.check(self.recording(tank_delay=None, extra_events=deaths), 1, 3)
        self.assertEqual(report['rules'][2]['never'], 11)

    def test_missed_openers_fail_with_passing_median(self):
        hits = [combat(t + 6, 'spell_damage', HEAL, f'client-{i}', amount=1)
                for i, t in enumerate(range(6, 35, 7))]
        report = self.check(self.recording(missed=range(5), extra_events=hits), 1, 3)
        self.assertEqual(report['rules'][2]['median'], 2.0)
        self.assertEqual(report['rules'][2]['never'], 5)

    def test_unresolved_tank_openers(self):
        for missed in (1, 2):
            with self.subTest(missed=missed):
                events = [combat(11, 'spell_damage', HEAL, 'client-0', amount=1)]
                if missed == 2:
                    events += [combat(85, 'spell_damage', 'Player', amount=1), combat(87, 'melee', TANK, amount=1)]
                report = self.check(self.recording(missed=range(missed), extra_events=events), 3, 3, 'NOT SEEN')
                tank = report['rules'][2]
                self.assertEqual(tank['count'], 10)
                self.assertEqual(tank['median'], 2.0)
                self.assertEqual(tank['never'], 0)
                self.assertEqual(tank['unresolved'], missed)
                if missed == 2:
                    self.assertIn('over 10%', tank['places'][0]['reason'])

        result = self.recording(missed=(0,), json_output=False)
        self.assertIn('unresolved=1', result.stdout)

    def test_opener_without_five_seconds_of_combat_coverage(self):
        late = combat(98, 'spell_damage', 'Player', 'client-late', amount=1)
        for settings in (dict(extra_events=[late]), dict(combat_cut=76, missed=(10,))):
            with self.subTest(settings=settings):
                report = self.check(self.recording(**settings), 3, 3, 'NOT SEEN')
                tank = report['rules'][2]
                self.assertEqual(tank['unresolved'], 0)
                self.assertEqual(tank['never'], 0)
                self.assertIn('five-second death check', tank['places'][0]['reason'])

    def test_combat_log_cut_after_ten_measured_openers(self):
        for cut, measured in ((72, 9), (74, 10)):
            with self.subTest(cut=cut):
                report = self.check(self.recording(combat_cut=cut, extra_events=[combat(cut, 'spell_aura_removed')]),
                                    3, 3, 'NOT SEEN')
                tank = report['rules'][2]
                self.assertEqual(tank['count'], measured)
                self.assertIn('missing final combat records', [place['reason'] for place in tank['places']])

    def test_enemy_that_later_hits_healer_stays_never(self):
        hit = combat(12, 'melee', '0', 'client-fixture-b', target=HEAL, amount=1)
        report = self.check(self.recording(missed=(0,), extra_events=[hit]), 1, 3)
        self.assertEqual(report['rules'][2]['never'], 1)
        self.assertEqual(report['rules'][2]['unresolved'], 0)

    def test_recent_party_damage_and_client_death_exclude_two_openers(self):
        earlier_hit = combat(3, 'spell_periodic_damage', HEAL, 'client-0', amount=1)
        death = combat(18, 'unit_died', target_guid='client-1')
        report = self.check(self.recording(extra_events=[earlier_hit, death]), 3, 3, 'NOT SEEN')
        self.assertEqual(report['rules'][2]['count'], 9)
        self.assertEqual(report['rules'][2]['quick_deaths'], 1)

    def test_player_raised(self):
        for target in (None, 'client-player'):
            with self.subTest(target=target):
                offer = combat(33, 'resurrect_request', HEAL, target)
                if target is None:
                    del offer['target_guid']
                report = self.check(self.recording(deaths=range(20, 35), extra_events=[offer]), 0, 5, 'PASS')
                self.assertEqual(report['rules'][4]['raises'], 1)

    def test_resurrection_spell_ids_match_spell_audit(self):
        families = {('priest', 'resurrection'), ('paladin', 'redemption'),
                    ('shaman', 'ancestral spirit'), ('druid', 'rebirth')}
        audit = TOOL.resolve().parents[1] / 'forever/data/spell-audit/class-spells.csv'
        with audit.open(encoding='utf-8', newline='') as data:
            next(data)
            ranks = {(row['class'], row['name']): row['spell_ids'] for row in csv.DictReader(data)}
        self.assertEqual(verdict.RESURRECTION_SPELL_IDS,
                         {int(spell_id) for family in families for spell_id in ranks[family].split(';')})

    def test_recorded_resurrection_completions_count_as_raises(self):
        for start, death, cast_start, cast_go, alive, target_guid, target in (
            ('10:46:15', 20.98, 29.1, 39.1, 40, 'client-player', None),
            ('11:27:55', 20.5, 23.0, 33.0, 34, None, 'Player'),
        ):
            with self.subTest(start=start, target_guid=target_guid):
                clock = datetime.fromisoformat(f'2026-01-01T{start}+01:00')
                with patch.multiple(sys.modules[__name__], START=clock, EPOCH=clock.timestamp()):
                    events = [
                        combat(death, 'unit_died', target_guid='client-player'),
                        combat(cast_start, 'spell_start', HEAL, target_guid, target=target, spell_id=2010),
                        combat(cast_go, 'spell_go', HEAL, target_guid, target=target, spell_id=2010),
                    ]
                    recorded = self.recording(deaths=range(21, alive), extra_events=events,
                                              sample=lambda _, row: row['me'].update(released=False))
                report = self.check(recorded, 0, 5, 'PASS')
                self.assertEqual(report['rules'][4]['raises'], 1)

    def test_unverified_resurrection_casts_do_not_count(self):
        for kind, source, target, dead, spell in (
            ('spell_start', HEAL, 'client-player', False, 2010),
            ('spell_cast_failed', HEAL, 'client-player', False, 2010),
            ('spell_interrupt', HEAL, 'client-player', False, 2010),
            ('spell_go', HEAL, f'client-{TANK}', False, 2010),
            ('spell_go', HEAL, None, False, 2010),
            ('spell_go', HEAL, 'client-player', True, 2010),
            ('spell_go', 'fixture-outsider', 'client-player', False, 2010),
            ('spell_go', HEAL, 'client-player', False, 10),
        ):
            with self.subTest(kind=kind, source=source, target=target, dead=dead, spell=spell):
                def sample(t, row):
                    row['me']['released'] = False
                    row['bots'][HEAL]['dead'] = dead and 30 <= t < 35

                start = combat(29, 'spell_start', HEAL, 'client-player', spell_id=2010)
                event = combat(33, kind, source, target, spell_id=spell)
                recorded = self.recording(deaths=range(20, 35), extra_events=[start, event], sample=sample)
                report = self.check(recorded, 1, 5)
                self.assertEqual(report['rules'][4]['raises'], 0)
                self.assertEqual(report['rules'][4]['places'][0]['reason'], 'no bot raise within six minutes')

    def test_resurrection_request_and_completion_count_once(self):
        events = [combat(32, 'spell_go', HEAL, 'client-player', spell_id=2010),
                  combat(33, 'resurrect_request', HEAL, 'client-player')]
        report = self.check(self.recording(deaths=range(20, 35), extra_events=events), 0, 5, 'PASS')
        self.assertEqual(report['rules'][4]['raises'], 1)

    def test_resurrection_completion_after_release_counts(self):
        events = [combat(30, 'release', 'Player'),
                  combat(33, 'spell_go', HEAL, 'client-player', spell_id=2010)]
        report = self.check(self.recording(deaths=range(20, 35), extra_events=events), 0, 5, 'PASS')
        self.assertEqual(report['rules'][4]['raises'], 1)
        self.assertEqual(report['rules'][4]['runbacks'], 0)

    def test_raise_offer_from_zero_health_bot_does_not_confirm_raise(self):
        def sample(t, row):
            if 30 <= t < 35:
                row['bots'][HEAL]['hp'] = 0

        offer = combat(33, 'resurrect_request', HEAL, 'client-player')
        recorded = self.recording(deaths=range(20, 35), extra_events=[offer], sample=sample)
        report = self.check(recorded, 3, 5, 'NOT SEEN')
        self.assertEqual(report['rules'][4]['raises'], 0)

    def test_return_to_life_without_bot_raise_or_release_is_not_seen(self):
        for source, target in [('fixture-outsider', 'Player'), (HEAL, TANK)]:
            with self.subTest(source=source, target=target):
                offer = combat(33, 'resurrect_request', source, f'client-{target.lower()}', target=target)
                result = self.recording(deaths=range(20, 35), extra_events=[offer])
                report = self.check(result, 3, 5, 'NOT SEEN')
                self.assertEqual(report['rules'][4]['raises'], 0)

    def test_short_death_is_unresolved(self):
        self.check(self.recording(deaths=range(90, 101)), 3, 5, 'NOT SEEN')

    def test_release_excuses_raise(self):
        release = combat(30, 'release', 'Player')
        report = self.check(self.recording(deaths=range(20, 100), extra_events=[release]), 0, 5, 'NOT NEEDED')
        self.assertEqual(report['rules'][4]['raises'], 0)
        self.assertEqual(report['rules'][4]['runbacks'], 1)

    def test_raise_offer_before_release_is_a_runback_if_player_returns(self):
        offer = combat(25, 'resurrect_request', HEAL, None)

        def sample(t, row):
            row['me']['ghost'] = 30 <= t < 35

        result = self.recording(deaths=range(20, 35), extra_events=[offer], sample=sample)
        report = self.check(result, 0, 5, 'NOT NEEDED')
        self.assertEqual(report['rules'][4]['raises'], 0)
        self.assertEqual(report['rules'][4]['runbacks'], 1)

    def test_long_death_without_release_fields_is_not_seen(self):
        result = self.recording(end=381, deaths=range(20, 382))
        self.check(result, 3, 5, 'NOT SEEN')

    def test_idle_needs_more_than_twenty_seconds_of_combat(self):
        for duration in (20, 21):
            with self.subTest(duration=duration):
                def sample(t, row):
                    row['me']['c'] = 60 <= t < 60 + duration
                    row['bots'][HEAL]['x'] = min(t, 60) / 10

                idle = int(duration > 20)
                report = self.check(self.recording(sample=sample), idle, 4, 'FAIL' if idle else 'PASS')
                self.assertEqual(report['rules'][3]['idle'], idle)

    def test_healer_idle_timer_waits_until_party_needs_healing(self):
        for distance, hurt, idle, left in ((17, False, 0, 0), (17, True, 1, 0), (45, False, 1, 1)):
            with self.subTest(distance=distance, hurt=hurt):
                def sample(t, row):
                    row['me'].update(hp_pct=95, c=t >= 60)
                    row['bots'][TANK]['hp_pct'] = 80 if hurt and t >= 75 else 95
                    row['bots'][HEAL].update(hp_pct=95, x=distance)

                actions = [(t, 'server-a', 'healing potion', 'OK') for t in (85, 95)]
                report = self.check(self.recording(sample=sample, actions=actions), idle, 4, 'FAIL' if idle else 'PASS')
                self.assertEqual(report['rules'][3]['idle'], idle)
                self.assertEqual(report['rules'][3]['left'], left)
                if hurt:
                    self.assertEqual(report['rules'][3]['places'][0]['time'],
                                     (START + timedelta(seconds=96)).isoformat(timespec='milliseconds'))

    def test_dead_tank_keeps_healer_idle_timer_running(self):
        def sample(t, row):
            row['me'].update(hp=95, c=t >= 20)
            row['bots'][TANK].update(hp=95, dead=t >= 30)
            row['bots'][HEAL].update(hp=95, x=17 if t >= 25 else 0)

        report = self.check(self.recording(sample=sample), 1, 4, 'FAIL')
        self.assertEqual(report['rules'][3]['idle'], 1)
        self.assertEqual(report['rules'][3]['left'], 0)
        self.assertEqual(report['rules'][3]['places'][0]['time'],
                         (START + timedelta(seconds=51)).isoformat(timespec='milliseconds'))

    def test_one_healthy_sample_does_not_reset_healer_idle_timer(self):
        def sample(t, row):
            row['me'].update(hp_pct=95, c=t >= 60)
            row['bots'][TANK]['hp_pct'] = 95 if t in (60, 79, 98) else 40
            row['bots'][HEAL].update(hp_pct=95, x=17 if t >= 60 else 0)

        actions = [(t, 'server-a', 'healing potion', 'OK') for t in (85, 95)]
        report = self.check(self.recording(sample=sample, actions=actions), 1, 4, 'FAIL')
        self.assertEqual(report['rules'][3]['idle'], 1)

    def test_healer_idle_needs_known_health_units(self):
        def sample(t, row):
            row['me'].update(hp=900, c=t >= 60)
            row['bots'][TANK]['hp'] = 300
            row['bots'][HEAL].update(hp=900, x=17 if t >= 60 else 0)

        actions = [(t, 'server-a', 'healing potion', 'OK') for t in (85, 95)]
        report = self.check(self.recording(sample=sample, actions=actions), 3, 4, 'NOT SEEN')
        self.assertIn('health unit', report['rules'][3]['places'][0]['reason'])


if __name__ == '__main__':
    unittest.main()
