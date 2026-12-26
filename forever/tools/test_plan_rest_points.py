#!/usr/bin/env python3
"""Tests for the offline rest point report."""
import contextlib
import csv
import io
import os
import sys
import unittest
from unittest.mock import patch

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


if __name__ == '__main__':
    unittest.main()
