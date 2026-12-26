"""Exercise the player-tank live judge with small recordings."""

from datetime import datetime, timezone
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest


TOOL = Path(__file__).with_name('live-checks') / 'player_tank.py'
EPOCH = 1760000000
BOTS = {'healer': 'heal', 'mage': 'dps', 'rogue': 'dps', 'hunter': 'dps'}
ENDS = {'stop': 'stopped: by .bot run stop', 'done': 'every step is behind you (2 passed)',
        'leave': 'stopped: the party no longer has you as its leader', 'logout': 'stopped: you logged out',
        'wipe': 'stopped: wipe'}
PACK = 'TortoiseBots: next: pull Enemy, 2 of them (step 38), 25 yd NE.'
LATER = 'TortoiseBots: next: pull Another enemy, 2 of them (step 64), 10.5 yd S, one floor down.'
BOSS = 'TortoiseBots: next: boss Boss (step 62), 12 yd NW.'


class LivePlayerTank(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.directory = Path(directory.name)
        self.points = [(0, 'chat'), (0, 'threat'), (9, 'threat-end'), (10, 'follow'),
                       (32, 'skipped-pack 37'), (55, 'passed-boss 61'), (58, 'boss-alive'), (65, 'door 80'),
                       (70, 'door-opened bot'), (71, 'lever 81'), (75, 'lever-opened bot'), (76, 'fight-event 82'),
                       (80, 'fight-event-opened player'), (150, 'chat-end'), (90, 'wipe'),
                       (0, 'roles-before dps,heal,dps,dps,dps'),
                       (1, 'roles-active tank,heal,dps,dps,dps')]
        self.points.extend((155 + i, f'roles-{end} dps,heal,dps,dps,dps') for i, end in enumerate(ENDS))
        self.chat = [(1, PACK), (33, 'TortoiseBots: skipped step 38.'), (35, BOSS),
                     (57, 'TortoiseBots: passed: boss Boss.'), (58, LATER),
                     (65, 'TortoiseBots: a bot opens Door.'), (71, 'TortoiseBots: a bot opens Lever.'),
                     (77, 'TortoiseBots: when ready, open Seal (5 yd N). Then fight the boss.')]
        self.client = [
            dict(t=EPOCH + t, me=self.unit(dead=91 <= t < 120, name='player', c=1 <= t <= 9),
                 bots={b: self.unit(dead=91 <= t < (110 if b == 'healer' else 125)) for b in BOTS})
            for t in range(161)
        ]
        self.combat = [self.hit(1, 'player', 'enemy'), self.hit(2, 'mage', 'enemy'),
                       self.event(119, 'resurrect_request', 'healer', target='player')]
        self.trace = [dict(k='header', schema='bt-trace', scope='party', map=129, start_unix=EPOCH, interval_ms=500)]
        self.trace += [dict(k='party', g=b, name=b, role=role) for b, role in BOTS.items()]
        self.frames = [dict(k='frame', t=t, bots=[dict(g=b, al=True) for b in BOTS],
                            mobs=[dict(g='enemy', tg='healer', cb=True)] if 1000 <= t <= 4000 else [])
                       for t in range(0, 160_001, 500)]
        self.run_events = {end: [self.run_event(2, 'done' if end == 'done' else 'stop', reason)]
                           for end, reason in ENDS.items()}
        self.run_events['wipe'] = [self.run_event(2, 'wipe', ''), self.run_event(3, 'stop', ENDS['wipe'])]
        self.run_events['doors'] = [self.run_event(2, 'guide-act', 'open entry=42 an-opener', 80),
                                    self.run_event(3, 'guide-act', 'open entry=43 an-opener', 81)]

    @staticmethod
    def unit(dead=False, **fields):
        return dict(x=0, y=0, z=0, dead=dead, map=129, **fields)

    @staticmethod
    def event(t, kind, source, **fields):
        time = datetime.fromtimestamp(EPOCH + t, timezone.utc).isoformat()
        return dict(time=time, kind=kind, source=source, party=True, **fields)

    def hit(self, t, source, enemy):
        return self.event(t, 'spell_damage', source, target_guid=enemy, amount=20)

    @staticmethod
    def run_event(seq, kind, why, step=0):
        from urllib.parse import quote
        return f'event seq={seq} t={seq} kind={kind} step={step} why={quote(why)}\n'

    def write(self, name, content):
        path = self.directory / name
        path.write_text(content, encoding='utf-8')
        return str(path)

    def jsonl(self, name, rows):
        return self.write(name, ''.join(json.dumps(row) + '\n' for row in rows))

    def check(self, *expected, code, missing=None):
        args = [
            '--client', self.jsonl('client.jsonl', self.client),
            '--combat', self.jsonl('combat.jsonl', sorted(self.combat, key=lambda row: row['time'])),
            '--points', self.write('points.txt', ''.join(f'{EPOCH + t} {point}\n' for t, point in self.points)),
            '--chat', self.write('chat.txt', ''.join(f'{EPOCH + t} {line}\n' for t, line in self.chat)),
        ]
        for label, events in self.run_events.items():
            start = self.run_event(1, 'start', 'razorfen_downs (player-tank guide: slot)')
            capture = f'capture run={label} map=129 plan=razorfen_downs\n'
            end = self.run_event(len(events) + 2, 'stop', ENDS['stop']) if label == 'doors' else ''
            args += ['--events', f'{label}={self.write(label + ".ev", capture + start + "".join(events) + end)}']
            frames = self.frames if label == 'doors' else self.frames[:11]
            trace = self.trace + frames + [dict(k='end', t=frames[-1]['t'], counters=dict(frames=len(frames)))]
            trace_path = self.jsonl(f'{label}.jsonl', [dict(run=label, **row) for row in trace])
            args += ['--trace', trace_path if label == 'doors' else f'{label}={trace_path}']
        if missing:
            args[args.index(missing) + 1] = str(self.directory / 'missing')
        result = subprocess.run([sys.executable, '-B', str(TOOL), *args], capture_output=True, text=True)
        self.assertEqual(result.returncode, code, result.stderr + result.stdout)
        for prefix in expected:
            self.assertTrue(any(line.startswith(f'BOX {prefix} ') for line in result.stdout.splitlines()), result.stdout)
        self.assertEqual(len(result.stdout.splitlines()), 8)

    def test_all_pass(self):
        names = 'threat follow skipped-pack passed-boss wipe doors roles-back chat'.split()
        self.check(*(f'{box} PASS' for box in names), code=0)

    def test_threat_fails_for_bot_first_or_long_enemy_target(self):
        self.combat.append(self.hit(0.5, 'mage', 'enemy'))
        self.check('threat FAIL', code=1)
        self.combat.pop()
        for frame in self.frames:
            if 1000 <= frame['t'] <= 7500:
                frame['mobs'] = [dict(g='enemy', tg='healer', cb=True)]
        self.check('threat FAIL', code=1)

    def test_threat_clock_survives_switch_between_non_tanks(self):
        for frame in self.frames:
            t = frame['t']
            if 1000 <= t <= 7500:
                frame['mobs'] = [dict(g='enemy', tg='healer' if t < 4000 else 'mage', cb=True)]
        self.check('threat FAIL', code=1)

    def test_threat_clock_pauses_during_fear_and_six_seconds_pass(self):
        for frame in self.frames:
            if 1000 <= frame['t'] <= 8000:
                frame['mobs'] = [dict(g='enemy', tg='healer', cb=True)]
        self.client[4]['bots']['healer']['feared'] = True
        self.check('threat PASS', code=0)

    def test_all_fail(self):
        self.combat.append(self.hit(0.5, 'mage', 'enemy'))
        self.client[30]['bots']['rogue']['x'] = 31
        self.chat = [(t, line) for t, line in self.chat if t not in (33, 57, 119)] + [(2, PACK)]
        self.run_events['doors'].append(self.run_event(4, 'guide-act', 'open entry=44 an-opener', 82))
        self.points[-1] = (159, 'roles-wipe tank,heal,dps,dps,dps')
        self.points.append((452, 'chat-end'))
        self.points.remove((150, 'chat-end'))
        self.combat.pop(2)
        self.client.extend(dict(t=EPOCH + t, me=self.unit(dead=True),
                                bots={b: self.unit() for b in BOTS}) for t in range(161, 453))
        for t in range(120, 161):
            self.client[t]['me']['dead'] = True
        self.check(*(f'{box} FAIL' for box in 'threat follow skipped-pack passed-boss wipe doors roles-back chat'.split()),
                   code=1)

    def test_wipe_roles_need_a_wipe_end(self):
        self.run_events['wipe'] = [self.run_event(2, 'stop', ENDS['wipe'])]
        self.check('wipe PASS', 'roles-back NOT SEEN', code=3)

    def test_all_not_seen(self):
        self.points.clear()
        names = 'threat follow skipped-pack passed-boss wipe doors roles-back chat'.split()
        self.check(*(f'{box} NOT SEEN' for box in names), code=3)

    def test_missing_input_keeps_independent_results(self):
        self.check('chat NOT SEEN', 'follow PASS', 'wipe PASS', code=3, missing='--chat')


if __name__ == '__main__':
    unittest.main()
