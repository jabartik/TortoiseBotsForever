"""Offline transport fixtures: no SOAP connection, game process, or compiler."""
import argparse
import csv
import contextlib
import io
import os
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sampler
import score

# Independent plan-order expectations, reviewed against pinned Classic encounter enums.
CASES = {
    'uldaman': (70, 'LostDwarves Revelosh Ironaya ObsidianSentinel StoneKeeper Galgann Grimlok Archaedas', [1,0,2,3,4,5,6,7], [], 'Archaedas'),
    'zf': (209, 'Antusul Theka Velratha Gahzrilla Zumrah Sezzziz Ukorz', [2,3,0,1,4,6,7], [5], 'Ukorz'),
    'mara_orange': (349, 'Noxxion Razorlash Celebras Landslide Gizlock Rotgrip Theradras', [0,1,4,5,2,6,7], [3], 'Theradras'),
    'mara_purple': (349, 'Vyletongue Celebras Landslide Gizlock Rotgrip Theradras', [3,4,5,2,6,7], [0,1], 'Theradras'),
    'st': (109, 'Atalalarion Jammalan Weaver Dreamscythe Morphaz Eranikus', [0,7,5,6,4,2], [3,1], 'Eranikus'),
    'brd': (230, 'Gerstahn Grebmar Baelgar Angerforge Argelmach Incendius Fineous Plugger Phalanx Flamelash Seven Magmus Thaurissan', [0,2,8,9,10,5,7,14,12,16,17,18,20], [1,3,4,6,11,13,15,19], 'Thaurissan'),
    'lbrs': (229, 'Omokk Voshgajin Voone Smolderweb Zigris Halycon Gizrul Wyrmthalak', [0,1,2,3,5,6,7,8], [4], 'Wyrmthalak'),
    'strat_live': (329, 'Timmy Galford Balnazzar Willey', [1,4,5,3], [0,2,6,14,15,16,17], 'Willey'),
    'strat_ud': (329, 'Barthilas Nerubenkan Maleki Anastari Ramstein Rivendare', [10,8,9,7,11,12], [13,16,18], 'Rivendare'),
    'scholo': (289, 'Malicia Ravenian Polkelt Illucia Jandice Rattlegore Vectus Ras Krastinov Alexei Gandling', [7,10,9,12,1,2,4,6,8,11,13], [0,3,5], 'Gandling'),
    'dm_east': (429, 'Zevrim Hydrospawn Lethtendris Alzzin', [0,1,2,4], [3], 'Alzzin'),
    'dm_west': (429, 'Tendris Illyanna Kalendris Immolthar Tortheldrin', [5,6,7,8,9], [17,18], 'Tortheldrin'),
    'dm_north': (429, 'Moldar Fengus Slipkik Kromcrush Gordok', [10,12,13,14,16], [11,15], 'Gordok'),
}


OPTIONAL_NAMES = {
    'uldaman': '', 'zf': 'Nekrum', 'mara_orange': 'Vyletongue',
    'mara_purple': 'Noxxion Razorlash', 'st': 'Hazzas Avatar',
    'brd': 'Roccor RingOfLaw Loregrain Stilgiss Hurley Ribbly Vault Moira',
    'lbrs': 'Urok', 'strat_live': 'Forresten Malor Unforgiven Hammersmith Ezra Malown Skul',
    'strat_ud': 'Swordsmith Malown Stonespine', 'scholo': 'Kirtonos Marduk Kormok',
    'dm_east': 'Pusillin', 'dm_west': 'Helnurath Tsuzee', 'dm_north': 'Kreeg Chorush',
}


class FakeTransport:
    def __init__(self, map_id, unknown=None):
        self.map_id = map_id
        self.unknown = unknown
        self.commands = []

    def command(self, command):
        self.commands.append(command)
        if command == '.tb where Tank':
            return f'Tank level 60 map {self.map_id} at 1 2 3, health 100/100, out of combat, victim none'
        if command == '.playerbot inspect Tank':
            return f'Name : Tank\nPosition : (1, 2, 3) map={self.map_id}\nHP : 100/100\nInCombat : False'
        encounter_id = int(command.split()[2])
        if encounter_id == self.unknown:
            return 'unavailable'
        return 'DONE' if encounter_id % 2 == 0 else 'NOT_STARTED'


class DungeonCatalog(unittest.TestCase):
    def check_dungeon(self, key, expected):
        map_id, names, ids, optional_ids, final = expected
        spec = sampler.DUNGEONS[key]
        self.assertEqual(spec['map'], map_id)
        self.assertEqual([b[0] for b in spec['bosses']], names.split())
        self.assertEqual(spec['final'], final)
        self.assertEqual(spec['optional'], list(zip(OPTIONAL_NAMES[key].split(), optional_ids)))
        polls = sampler.polled_encounters(spec)
        self.assertEqual([index for _, index in polls], ids + optional_ids)
        self.assertEqual(len({name for name, _ in polls}), len(polls))
        self.assertEqual(len({index for _, index in polls}), len(polls))
        for side in ('a', 'b'):
            with self.subTest(side=side):
                transport = FakeTransport(map_id)
                args = argparse.Namespace(side=side, dungeon=key, members='Tank', tank='Tank', tag='fixture')
                row, errors = sampler.sample(args, transport, 0)
                self.assertEqual(errors, [])
                self.assertEqual(row['map'], map_id)
                self.assertEqual(transport.commands[1:],
                                 [f'.instance getbossstate {i} Tank' for i in ids + optional_ids])
                for label, index in polls:
                    self.assertEqual(row[label+'_alive'], index % 2)
                header = sampler.make_header(['Tank'], [name for name, _ in polls])
                self.assertEqual(set(row), set(header))
                self.assertEqual(header[-len(polls):], [name+'_alive' for name, _ in polls])


    def run_main_fixture(self, transport):
        class Clock:
            now = 0.0
            def monotonic(self):
                return self.now
            def sleep(self, seconds):
                self.now += seconds
        clock = Clock()
        stderr = io.StringIO()
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'capture.csv')
            with mock.patch.object(sampler, 'load_credentials', return_value=('http://127.0.0.1:1/', 'fixture', 'fixture')), \
                 mock.patch.object(sampler, 'Transport', return_value=transport), \
                 mock.patch.object(sampler.time, 'monotonic', side_effect=clock.monotonic), \
                 mock.patch.object(sampler.time, 'sleep', side_effect=clock.sleep), \
                 contextlib.redirect_stderr(stderr):
                rc = sampler.main(['--side', 'a', '--dungeon', 'dm_north', '--out', path,
                                   '--members', 'Tank', '--tank', 'Tank', '--interval', '1',
                                   '--max-minutes', '0.11'])
            with open(path, newline='') as f:
                rows = list(csv.DictReader(f))
        return rc, rows, stderr.getvalue()


    def test_cases_cover_each_extended_dungeon(self):
        self.assertEqual(set(CASES), set(sampler.DUNGEONS_EXTENDED))
        self.assertEqual(set(OPTIONAL_NAMES), set(CASES))

    def test_optional_poll_time_can_overrun_interval_and_duration(self):
        class SlowOptional(FakeTransport):
            def command(self, command):
                if command in ('.instance getbossstate 11 Tank', '.instance getbossstate 15 Tank'):
                    # run_main_fixture replaces sleep with a clock advance; no wall-clock delay.
                    sampler.time.sleep(20)
                return super().command(command)
        rc, rows, diagnostic = self.run_main_fixture(SlowOptional(429))
        self.assertEqual((rc, len(rows)), (0, 1))
        self.assertEqual(float(rows[0]['elapsed_s']), 40)
        self.assertNotIn('consecutive failed samples', diagnostic)
        self.assertEqual(rows[0]['Kreeg_alive'], '1')
        self.assertEqual(rows[0]['Chorush_alive'], '1')

    def test_optional_failure_does_not_abort_after_five_samples(self):
        rc, rows, diagnostic = self.run_main_fixture(FakeTransport(429, unknown=11))
        self.assertEqual(rc, 0)
        self.assertEqual(len(rows), 7)
        self.assertTrue(all(row['Kreeg_alive'] == '-1' for row in rows))
        self.assertIn('optional observation warning(s): Kreeg (encounter 11)', diagnostic)
        self.assertNotIn('consecutive failed samples', diagnostic)

    def test_optional_transport_exception_is_warning_not_fatal(self):
        class OptionalTimeout(FakeTransport):
            def command(self, command):
                if command == '.instance getbossstate 11 Tank':
                    raise TimeoutError('fixture')
                return super().command(command)
        rc, rows, diagnostic = self.run_main_fixture(OptionalTimeout(429))
        self.assertEqual((rc, len(rows)), (0, 7))
        self.assertTrue(all(row['Kreeg_alive'] == '-1' for row in rows))
        self.assertIn('optional observation warning(s): Kreeg (encounter 11): TimeoutError', diagnostic)

    def test_required_failure_still_aborts_after_five_samples(self):
        rc, rows, diagnostic = self.run_main_fixture(FakeTransport(429, unknown=12))
        self.assertEqual((rc, len(rows)), (3, 5))
        self.assertTrue(all(row['Fengus_alive'] == '-1' for row in rows))
        self.assertIn('5 consecutive failed samples; stopping', diagnostic)

    def test_member_failure_still_aborts_after_five_samples(self):
        class MissingMember(FakeTransport):
            def command(self, command):
                if command == '.tb where Tank':
                    return 'unavailable'
                return super().command(command)
        rc, rows, diagnostic = self.run_main_fixture(MissingMember(429))
        self.assertEqual((rc, len(rows)), (3, 5))
        self.assertTrue(all(row['Tank_alive'] == '-1' for row in rows))
        self.assertIn('5 consecutive failed samples; stopping', diagnostic)

    def test_existing_dungeon_polling_unchanged(self):
        for key, count in [('rfc',4),('wc',8),('sfk',8)]:
            self.assertEqual([i for _,i in sampler.polled_encounters(sampler.DUNGEONS[key])],list(range(count)))

    def test_unknown_reply_stays_with_explicit_id(self):
        args=argparse.Namespace(side='a',dungeon='dm_north',members='Tank',tank='Tank',tag='')
        row,errors=sampler.sample(args,FakeTransport(429,unknown=12),0)
        self.assertEqual(row['Fengus_alive'],-1)
        self.assertEqual(errors,['Fengus (encounter 12): no usable reply'])

    def test_optional_capture_and_final_metadata_do_not_change_scoring(self):
        for key in CASES:
            with self.subTest(dungeon=key), tempfile.TemporaryDirectory() as tmp:
                spec=sampler.DUNGEONS[key]
                names=[n for n,_ in sampler.polled_encounters(spec)]
                header=sampler.make_header(['Tank'],names)
                path=os.path.join(tmp,'capture.csv')
                with open(path,'w',newline='') as f:
                    writer=csv.DictWriter(f,fieldnames=header);writer.writeheader()
                    for t in (0,20,40,60):
                        row=dict(time_utc='',elapsed_s=t,map=spec['map'],tag='',Tank_x=1,Tank_y=2,Tank_z=3,Tank_alive=1,Tank_combat=1)
                        for name in names:
                            kill=20 if name==spec['final'] else 60 if name in {b[0] for b in spec['bosses']} else 40
                            row[name+'_alive']=int(t<kill)
                        writer.writerow(row)
                result=score.score(path,key)
                self.assertTrue(result['cleared'])
                self.assertEqual(result['clear_time_s'],60)
                self.assertEqual(result['bosses_killed'],len(spec['bosses']))
                self.assertEqual(set(result['bosses']),{b[0] for b in spec['bosses']})


# A separately named test for each newly supported dungeon/wing.
for key, expected in CASES.items():
    def check(self, key=key, expected=expected):
        self.check_dungeon(key,expected)
    setattr(DungeonCatalog, 'test_'+key+'_map_order_and_encounter_polling', check)


if __name__ == '__main__':
    unittest.main()
