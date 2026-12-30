#!/usr/bin/env python3
"""Tests for the offline rest point report."""
import contextlib
import csv
import io
import os
import sqlite3
import sys
import unittest
from unittest.mock import mock_open, patch

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import plan_rest_points as R
from test_plan_scout import STAND, spawn, step, unit


class RestPointTests(unittest.TestCase):
    def report(self, steps, spawns=(), units=()):
        return list(R.rest_rows('fixture', steps, units, spawns, []))

    def single(self, yd, spawns=()):
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('rest', yd, 0), (0, 2): step('move', 50, 0)}
        return self.report(steps, spawns)[0]

    def test_distance_verdicts_and_next_point(self):
        for yd, verdict in ((5, 'here'), (45, 'good'), (46, 'far'), (0, 'no-point')):
            with self.subTest(verdict=verdict):
                row = self.single(yd)
                self.assertEqual(row['verdict'], verdict)
                self.assertEqual(row['from_yd'], yd or None)
                self.assertEqual(row['next_yd'], 50 - yd if yd else None)

    def test_pack_at_point_reports_the_later_kill(self):
        steps = {
            (0, 0): step('move', 0, 0),
            (0, 1): step('rest', 40, 0),
            (1, 0): step('pull', 67, 0, entry=101),
        }
        row, = self.report(steps, [spawn(7, 101, 67, 0, 0)], [unit(1, 0, 0, 101, 67, 0)])
        self.assertEqual(row['verdict'], 'pack-at-point')
        self.assertEqual((row['point_spawn'], row['point_entry'], row['point_yd'], row['point_kill_row']),
                         (7, 101, 27, '1/0'))
        self.assertEqual(row['way_spawn'], 7)

    def test_pack_on_way_can_differ_from_nearest_at_point(self):
        row = self.single(45, [spawn(7, 101, 10, 20, 0), spawn(8, 102, 45, 29, 0)])
        self.assertEqual(row['verdict'], 'pack-on-way')
        self.assertEqual((row['point_spawn'], row['way_spawn'], row['way_yd']), (8, 7, 20))

    def test_cli_ignores_known_neutral_and_extra_entries(self):
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('rest', 40, 0)}
        spawns = [spawn(7, 4075, 40, 0, 0), spawn(8, 101, 40, 10, 0), spawn(9, 102, 40, 20, 0)]
        cases = (([], ('pack-at-point', '8', '8')), (['--ignore-entries', '101,102'], ('good', '', '')))
        for options, expected in cases:
            with self.subTest(options=options), contextlib.redirect_stdout(io.StringIO()) as out, \
                 contextlib.redirect_stderr(io.StringIO()), \
                 patch.object(R.S, 'load_plan_migrations', return_value=('fixture', 289, steps, [])), \
                 patch.object(R.S, 'read_spawns_tsv', return_value=spawns), \
                 patch.object(R.S, 'read_formations_tsv', return_value=[]):
                self.assertEqual(R.main(['--plan', 'fixture', *options]), 0)
                row, = csv.DictReader(out.getvalue().splitlines(), delimiter='\t')
                self.assertEqual((row['verdict'], row['point_spawn'], row['way_spawn']), expected)

    def test_other_storey_is_left_out_at_point_and_along_way(self):
        row = self.single(40, [spawn(7, 101, 40, 0, 8.1), spawn(8, 102, 15, 0, -8.1)])
        self.assertEqual((row['verdict'], row['point_spawn'], row['way_spawn']), ('good', None, None))
        row = self.single(40, [spawn(9, 103, 40, 0, 8)])
        self.assertEqual(row['verdict'], 'pack-at-point')

    def test_way_uses_the_height_along_a_slope(self):
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('rest', 40, 0, 12)}
        row, = self.report(steps, [spawn(7, 101, 10, 0, 0)])
        self.assertEqual((row['verdict'], row['point_spawn'], row['way_spawn']), ('pack-on-way', None, 7))

    def test_stand_pull_leaves_party_at_stand_and_pack_is_dead(self):
        steps = {
            (0, 0): step('move', 10, 0),
            (0, 1): step('pull', 65, 0, flags=STAND, entry=101),
            (0, 2): step('rest', 40, 0),
        }
        row, = self.report(steps, [spawn(7, 101, 65, 0, 0)], [unit(0, 1, 0, 101, 65, 0)])
        self.assertEqual((row['verdict'], row['from_yd'], row['point_spawn'], row['way_spawn']),
                         ('good', 30, None, None))

    def test_flag_64_walk_is_marked_and_changes_the_next_start(self):
        steps = {
            (0, 0): step('move', 0, 0),
            (0, 1): step('rest', 25, 0),
            (0, 2): step('rest', 40, 0, flags=64),
            (0, 3): step('rest', 40, 0),
        }
        rows = self.report(steps)
        self.assertEqual([r['walks_already'] for r in rows], [0, 1, 0])
        self.assertEqual([r['from_yd'] for r in rows], [25, 40, 0])

    def test_summary_lists_rows_to_review(self):
        self.assertIn('ready to switch on', R.summary('fixture', [self.single(30)]))
        text = R.summary('fixture', [self.single(46)])
        self.assertNotIn('ready to switch on', text)
        self.assertIn('0/1 far', text)

    def cli_report(self, steps, summons=None, spawns=(), units=()):
        options = [] if summons is None else ['--summons', 'waves.tsv']
        with contextlib.redirect_stdout(io.StringIO()) as out, contextlib.redirect_stderr(io.StringIO()) as err, \
             patch.object(R.S, 'load_plan_migrations', return_value=('fixture', 329, steps, units)), \
             patch.object(R.S, 'read_spawns_tsv', return_value=spawns), \
             patch.object(R.S, 'read_formations_tsv', return_value=[]), \
             patch('builtins.open', mock_open(read_data=summons)):
            R.main(['--plan', 'fixture', *options])
        return out.getvalue(), err.getvalue()

    def wave_report(self, steps, *waves, spawns=(), units=()):
        summons = 'map\tsummoner\tgroup\tentry\tx\ty\tz\n' + ''.join('\t'.join(map(str, wave)) + '\n' for wave in waves)
        out, err = self.cli_report(steps, summons, spawns, units)
        return list(csv.DictReader(out.splitlines(), delimiter='\t')), err

    def test_cli_without_summons_preserves_output(self):
        steps = {(0, 0): step('hold', 10, 0), (0, 1): step('rest', 40, 0)}
        out, err = self.cli_report(steps)
        self.assertEqual(out, 'plan\tleg\tseq\twalks_already\tverdict\tfrom_yd\tnext_yd\tpoint_yd\tpoint_spawn\t'
                         'point_entry\tpoint_kill_row\tway_yd\tway_spawn\tway_entry\tway_kill_row\n'
                         'fixture\t0\t1\t0\tgood\t30.0\t\t\t\t\t\t\t\t\t\n')
        self.assertEqual(err, 'Straight lines and no sight checks. Route faction: horde.\n'
                         'fixture\t1 rest rows\tready to switch on\n')

    def test_wave_distances_and_storeys(self):
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('rest', 40, 0)}
        cases = ((10, 10, 'wave'), (24, 10, 'wave'), (25, 0, 'wave near'), (30, 0, 'wave near'),
                 (40, 0, 'wave near'), (60, 0, 'good'), (10, 10.1, 'good'))
        for yd, z, expected in cases:
            with self.subTest(yd=yd, z=z):
                (row,), err = self.wave_report(steps, (329, 'creature:101', 2, 102, 40 + yd, 0, z),
                                               (1, 'creature:103', 0, 104, 40, 0, 0))
                self.assertEqual(row['verdict'], expected)
                fields = tuple(row[f'wave_{field}'] for field in ('yd', 'entry', 'group', 'summoner'))
                expected_fields = (f'{yd:.1f}', '102', '2', 'creature:101') if expected.startswith('wave') else ('',) * 4
                self.assertEqual(fields, expected_fields)
                self.assertEqual('ready to switch on' in err, expected != 'wave')

    def test_wave_warns_after_summoner_until_a_later_row_names_the_wave(self):
        for kind in ('pull', 'hold', 'boss'):
            with self.subTest(kind=kind):
                steps = {(0, 0): step('move', 0, 0), (0, 1): step(kind, 1, 0, entry=102),
                         (0, 2): step('boss', 5, 0, entry=101), (0, 3): step('rest', 40, 0),
                         (0, 4): step(kind, 5, 0, entry=102), (0, 5): step('rest', 40, 0)}
                if kind == 'hold':
                    for key in ((0, 1), (0, 4)):
                        steps[key]['entries'] = '102'
                rows, err = self.wave_report(steps, (329, 'creature:101', 2, 102, 50, 0, 0))
                rests = [r for r in rows if r['seq'] in ('3', '5')]
                self.assertEqual([(r['verdict'], r['wave_summoner_row']) for r in rests],
                                 [('wave after', '0/2'), ('good', '0/2')])
                self.assertEqual(rests[0]['wave_proposal'], '0/1' if kind == 'hold' else '0/0')
                self.assertIn('ready to switch on', err)

    def test_all_holds_are_reported_with_summons(self):
        steps = {(0, 0): step('hold', 10, 0), (0, 1): step('pull', 10, 0, entry=101), (0, 2): step('hold', 40, 0),
                 (0, 3): step('rest', 40, 0), (0, 4): step('hold', 40, 0),
                 (0, 5): step('boss', 50, 0, entry=101), (0, 6): step('hold', 50, 0)}
        rows, _ = self.wave_report(steps, (329, 'map:329', 2, 102, 50, 0, 0))
        self.assertEqual([(r['seq'], r['verdict']) for r in rows],
                         [('0', 'wave near'), ('2', 'wave'), ('3', 'wave'), ('4', 'wave'), ('6', 'wave')])

    def test_map_wave_warns_without_blocking_after_a_row_kills_its_entry(self):
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('rest', 40, 0),
                 (0, 2): step('pull', 5, 0, entry=102), (0, 3): step('rest', 40, 0)}
        rows, err = self.wave_report(steps, (329, 'map:329', 2, 102, 50, 0, 0))
        self.assertEqual([(r['verdict'], r['wave_summoner_row']) for r in rows], [('wave', ''), ('wave after', '')])
        self.assertNotIn('0/3 wave', err)

    def test_summoner_tag_distinguishes_creature_entry_from_map_id(self):
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('boss', 5, 0, entry=329),
                 (0, 2): step('rest', 40, 0)}
        for tag, expected in (('creature:329', ('wave after', '0/1')), ('map:329', ('wave', ''))):
            with self.subTest(tag=tag):
                (row,), _ = self.wave_report(steps, (329, tag, 2, 102, 50, 0, 0))
                self.assertEqual((row['verdict'], row['wave_summoner_row']), expected)
                self.assertEqual(row['wave_summoner'], tag)

    def test_only_wave_blockers_on_holds_count_toward_rest_walk_readiness(self):
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('hold', 60, 0), (0, 2): step('rest', 70, 0)}
        _, err = self.wave_report(steps)
        self.assertIn('ready to switch on', err)
        _, err = self.wave_report(steps, (329, 'map:329', 2, 102, 60, 0, 0))
        self.assertIn('0/1 wave', err)

    def test_wave_proposes_nearest_clear_earlier_point_or_none(self):
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('move', 5, 0), (0, 2): step('move', 10, 0),
                 (0, 3): step('move', 35, 0), (0, 4): step('rest', 40, 0)}
        wave = (329, 'map:329', 2, 102, 50, 0, 0)
        (row,), _ = self.wave_report(steps, wave)
        self.assertEqual(row['wave_proposal'], '0/1')
        (row,), _ = self.wave_report(steps, wave, spawns=[spawn(7, 103, -18, 0, 0)])
        self.assertEqual(row['wave_proposal'], 'none')

    def test_bad_summons_file_reports_header_or_row(self):
        header = 'map\tsummoner\tgroup\tentry\tx\ty\tz\n'
        cases = (('map\tx\n', 'header'), (header + '329\tcreature:101\t2\t102\tnan\t0\t0\n', 'line 2'),
                 (header + '329\t329\t2\t102\t0\t0\t0\n', 'creature:ID or map:ID'))
        for summons, message in cases:
            with self.subTest(message=message), patch.object(R.argparse.ArgumentParser, 'error') as error:
                error.side_effect = SystemExit(2)
                with self.assertRaises(SystemExit):
                    self.cli_report({}, summons)
                self.assertIn('waves.tsv', error.call_args.args[0])
                self.assertIn(message, error.call_args.args[0])

    def test_summons_query_exports_shipped_maps_without_duplicate_spawns(self):
        with contextlib.redirect_stdout(io.StringIO()) as out, \
             patch('test_plan_rows_forever.shipped', return_value={'one': (None, 329), 'two': (None, 289)}):
            self.assertEqual(R.main(['--summons-query']), 0)
        with contextlib.closing(sqlite3.connect(':memory:')) as db:
            db.create_function('CONCAT', 2, lambda prefix, number: f'{prefix}{number}')
            db.executescript('CREATE TABLE creature (id, map);'
                             ' INSERT INTO creature VALUES (101, 329), (101, 329), (329, 329);'
                             'CREATE TABLE creature_summon_groups (summonerId, summonerType, groupId, entry,'
                             ' position_x, position_y, position_z); INSERT INTO creature_summon_groups VALUES '
                             '(101, 0, 2, 102, 50, 0, 0), (289, 2, 1, 104, 60, 0, 0), (329, 0, 2, 102, 50, 0, 0),'
                             '(329, 1, 1, 105, 0, 0, 0), (1, 2, 1, 106, 0, 0, 0);')
            rows = db.execute(out.getvalue())
            self.assertEqual([col[0] for col in rows.description], ['map', 'summoner', 'group', 'entry', 'x', 'y', 'z'])
            self.assertEqual(rows.fetchall(), [(289, 'map:289', 1, 104, 60, 0, 0),
                                              (329, 'creature:101', 2, 102, 50, 0, 0),
                                              (329, 'creature:329', 2, 102, 50, 0, 0)])


if __name__ == '__main__':
    unittest.main()
