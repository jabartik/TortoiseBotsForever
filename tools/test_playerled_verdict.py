"""Run the player-led checker against small, made-up recordings."""

from contextlib import redirect_stdout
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


def unit(x=0, dead=False, **fields):
    return dict(x=x, y=0, z=0, dead=dead, c=False, **fields)


def combat(t, kind, source=None, target='client-enemy', **fields):
    return dict(time=(START + timedelta(seconds=t)).isoformat(), kind=kind, source=source,
                source_guid=f'client-{source}' if source else None, target_guid=target, party=True, **fields)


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

    def trace(self, start, end, kills, gap=(), zipped=False, sightings=None, lost_event=False):
        def record(kind, t, **fields):
            return dict(v=1, k=kind, run=f'r{start}', src='server', t=(t - start) * 1000, **fields)

        rows = [record('header', start, schema='bt-trace', start_unix=EPOCH + start, map=189, interval_ms=500)]
        for guid, name, role in [('server-a', TANK, 'tank'), ('server-b', HEAL, 'heal')]:
            rows.append(record('party', start, g=guid, name=name, role=role))
        for half in range(start * 2, end * 2):
            t = half / 2
            if t in gap:
                continue
            for at, entry, guid in kills:
                if at == t:
                    rows.append(record('event', t, ev='boss_kill', n=entry, a=guid))
            rows.append(record('frame', t, bots=[], mobs=(sightings or {}).get(t, [])))
        rows.append(record('end', end, reason='stop', counters=dict(dropped=0, truncated=False,
                                                                   records=len(rows) + lost_event)))
        return self.write(f'trace-{start}.jsonl' + ('.gz' if zipped else ''), rows)

    def recording(self, end=100, tank_delay=2, missing_boss=False, wipe=False, left=False, deaths=(),
                  gap=(), split=False, openers=False, extra_events=(), window=False, json_output=True, lost_event=False):
        kills = [(10, BOSSES[0], 'server-enemy'), (81, BOSSES[1], 'server-boss')]
        if missing_boss:
            kills.pop()
        sightings = {8: [dict(g='server-enemy', x=15, y=0, z=0, hp=90)]} if openers else {}
        if split:
            traces = [self.trace(0, 30, kills), self.trace(30, end, kills, zipped=True)]
        else:
            traces = [self.trace(0, end, kills, gap, sightings=sightings, lost_event=lost_event)]
        client = []
        for t in range(end + 1):
            everyone_dead = t == (99 if window else 89) and (wipe or window)
            dead = t in deaths or everyone_dead
            client.append(dict(t=EPOCH + t, me=unit(dead=dead, map=189),
                               bots={TANK: unit(dead=everyone_dead), HEAL: unit(x=41 if left else 0, dead=everyone_dead)}))
        events = [*extra_events]
        for i, t in enumerate(range(6, 77, 7)):
            target = 'client-enemy' if openers and i == 0 else f'client-{i}'
            events.append(combat(t, 'spell_damage', 'Player', target, amount=40))
            if tank_delay is not None:
                events.append(combat(t + tank_delay, 'melee', TANK, target, amount=70))
        events.sort(key=lambda e: e['time'])
        for seq, event in enumerate(events):
            event['seq'] = seq
        args = ['--trace', *traces, '--client', self.write('client.jsonl', client),
                '--events', self.write('events.jsonl', events), '--plan', 'scarlet_graveyard']
        if window:
            args += ['--from', '23:59:32', '--to', '00:01:08']
        if openers:
            args += ['--openers', self.write('openers.jsonl', [dict(t=EPOCH + 6, mob='client-enemy',
                                                                     mobpos=[5, 0, 0])])]
        if json_output:
            args += ['--json']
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

    def test_missing_boss_fails(self):
        self.check(self.recording(missing_boss=True), 1, 2)

    def test_slow_tank_fails(self):
        report = self.check(self.recording(tank_delay=4.1), 1, 3)
        self.assertEqual(report['rules'][2]['median'], 4.1)

    def test_bot_left_fails(self):
        self.check(self.recording(left=True), 1, 4)

    def test_missing_raise_fails(self):
        report = self.check(self.recording(end=381, deaths=range(20, 382)), 1, 5)
        self.assertEqual(report['rules'][4]['raises'], 0)

    def test_clean_recording(self):
        report = self.check(self.recording(), 0, 5, 'NOT NEEDED')
        self.assertEqual(report['rules'][2]['count'], 11)
        self.assertEqual(report['rules'][2]['median'], 2.0)
        self.assertEqual(report['rules'][2]['never'], 0)

    def test_trace_gap_leaves_missing_boss_not_seen(self):
        self.check(self.recording(missing_boss=True, gap=(45,)), 3, 2, 'NOT SEEN')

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

    def test_quick_death_uses_place_and_time_across_guid_formats(self):
        report = self.check(self.recording(openers=True), 0)
        self.assertEqual(report['rules'][2]['count'], 10)
        self.assertEqual(report['rules'][2]['quick_deaths'], 1)

    def test_never_tank_hit(self):
        report = self.check(self.recording(tank_delay=None), 1, 3)
        self.assertEqual(report['rules'][2]['never'], 11)

    def test_recent_party_damage_and_client_death_exclude_two_openers(self):
        earlier_hit = combat(3, 'melee', HEAL, 'client-0', amount=1)
        death = combat(18, 'unit_died', target='client-1')
        report = self.check(self.recording(extra_events=[earlier_hit, death]), 3, 3, 'NOT SEEN')
        self.assertEqual(report['rules'][2]['count'], 9)
        self.assertEqual(report['rules'][2]['quick_deaths'], 1)

    def test_player_raised(self):
        report = self.check(self.recording(deaths=range(20, 35)), 0, 5, 'PASS')
        self.assertEqual(report['rules'][4]['raises'], 1)

    def test_short_death_is_unresolved(self):
        self.check(self.recording(deaths=range(90, 101)), 3, 5, 'NOT SEEN')

    def test_release_excuses_raise(self):
        release = combat(30, 'release', 'Player')
        self.check(self.recording(deaths=range(20, 100), extra_events=[release]), 0, 5, 'NOT NEEDED')


if __name__ == '__main__':
    unittest.main()
