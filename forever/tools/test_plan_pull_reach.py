#!/usr/bin/env python3
"""Offline pull reach checks against small plans and the shipped undead route."""
import contextlib
import csv
import io
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import plan_pull_reach as R
import plan_scout as S
from test_plan_scout import spawn, step, unit


class PullReachTest(unittest.TestCase):
    def report(self, steps, units, spawns, paths=None, movement=None):
        return R.pull_reach('fixture', steps, units, spawns, paths or {}, [], movement or S.read_movement_tsv(''))

    def test_ok_uses_the_nearest_named_unit_at_the_shot_limit(self):
        steps = {(2, 5): step('move', 0, 0), (2, 8): step('pull', 60, 0, flags=S.FLAG_STAND_PULL, entry=101)}
        units = [unit(2, 8, 0, 101, 28.5, 0), unit(2, 8, 1, 102, 60, 0)]
        spawns = [spawn(1, 101, 28.5, 0, 0), spawn(2, 102, 60, 0, 0), spawn(3, 101, 0, 0, 0)]
        row, = self.report(steps, units, spawns)
        self.assertEqual((row['verdict'], row['step'], row['leg'], row['seq']), ('ok', 1, 2, 8))
        self.assertEqual(row['origin'], 'stand')
        self.assertEqual(row['home_yd'], 28.5)
        self.assertEqual(row['home_spawn'], 1)

    def test_walks_with_stand_step_off_or_plain_read_limit(self):
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('pull', 36.5, 0, flags=S.FLAG_STAND_PULL, entry=101),
                 (0, 2): step('pull', 100, 0, entry=102, radius=61)}
        spawns = [spawn(1, 101, 36.5, 0, 0), spawn(2, 102, 160, 0, 0), spawn(3, 102, 161.1, 0, 0)]
        stand, plain = self.report(steps, [], spawns)
        self.assertEqual((stand['verdict'], stand['limit_yd']), ('walks', 36.5))
        self.assertEqual((plain['verdict'], plain['limit_yd'], plain['home_spawn']), ('walks', 60, 2))
        self.assertEqual(plain['spawns'], '102:2')

    def test_far_walker_never_reaches_the_pull(self):
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('pull', 63, 0, flags=S.FLAG_STAND_PULL, entry=101)}
        spawns = [spawn(1, 101, 63, 0, 0, move=2, path=100)]
        paths = {100: [(1, 63, 0, 0), (2, 63, 10, 0)]}
        row, = self.report(steps, [], spawns, paths)
        self.assertEqual((row['verdict'], row['home_yd']), ('far', 63))
        self.assertIn('63.00,0.00,0.00', row['patrols'])
        self.assertIn('none', row['patrols'])

    def test_random_movement_with_missing_distance_is_unknown_but_zero_is_recorded(self):
        stand = S.FLAG_STAND_PULL
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('pull', 63, 0, flags=stand, entry=101),
                 (0, 2): step('move', 0, 0), (0, 3): step('pull', 63, 0, flags=stand, entry=102)}
        with tempfile.TemporaryDirectory(dir=Path(__file__).resolve().parents[2]) as tmp:
            Path(tmp, 'spawns-map1.tsv').write_text('1\t101\t63\t0\t0\t1\tcreature\t0\n'
                                                  '2\t102\t63\t0\t0\t1\tcreature\t0\t0\n', encoding='utf-8')
            spawns = S.read_spawns_tsv(tmp, 1)
        unknown, zero = self.report(steps, [], spawns)
        self.assertEqual((unknown['verdict'], unknown['patrols'], unknown['proposal']),
                         ('check', '101:1 wander distance not recorded', ''))
        self.assertEqual((zero['verdict'], zero['patrols']), ('far', '102:2 random movement, no fixed round'))

    def test_sometimes_times_segment_crossings_and_wait_across_round_start(self):
        pull = step('pull', 50, 0, flags=S.FLAG_STAND_PULL | 2147483648, entry=101)
        pull.update(patrol_wait_s=40, timeout_s=90)
        steps = {(0, 0): step('move', 0, 0), (0, 1): pull}
        spawns = [spawn(1, 101, 50, 0, 0, move=2, path=100)]
        paths = {100: [(1, 50, 0, 0), (2, 20, 0, 0), (3, 10, 0, 0)]}
        movement = S.read_movement_tsv('')
        movement['paths'][100] = (0, 1, 2.5)
        movement['delays'][100] = {1: 2000, 2: 1000}
        row, = self.report(steps, [], spawns, paths, movement)
        self.assertEqual(row['verdict'], 'sometimes')
        self.assertEqual((row['bait'], row['patrol_wait_s'], row['timeout_s']), (True, 40, 90))
        self.assertIn('7.40-30.60 s of 36.00 s', row['patrols'])
        self.assertIn('10.00,0.00,0.00', row['patrols'])
        self.assertAlmostEqual(row['longest_wait_s'], 12.8)

    def test_nobody_marks_possible_summons_and_unmatched_fixed_entries(self):
        pull = step('pull', 0, 0, radius=5, entry=101)
        pull['entries'] = '102'
        row, = self.report({(0, 0): pull}, [], [spawn(1, 102, 7, 0, 0)])
        self.assertEqual((row['verdict'], row['entries'], row['summoned']), ('nobody', '101,102', '101'))

    def test_stratholme_pull_is_in_reach_and_the_old_distance_is_caught(self):
        plan, map_id, steps, units = S.load_plan_migrations('stratholme_undead')
        spawns = S.read_spawns_tsv(S.DATA, map_id)
        paths = S.read_paths_tsv(S.DATA, map_id)
        formations = S.read_formations_tsv(S.DATA, map_id)
        movement = S.read_movement_tsv('')
        self.assertEqual((sorted(steps)[181], steps[(1, 71)]['kind']), ((1, 71), 'move'))
        rows = R.pull_reach(plan, steps, units, spawns, paths, formations, movement)
        pull, = [row for row in rows if (row['leg'], row['seq']) == (1, 57)]
        self.assertEqual((pull['step'], pull['verdict']), (167, 'ok'))
        self.assertAlmostEqual(pull['home_yd'], 2.05, places=2)

        pack = [u for u in units if (u['leg'], u['seq']) == (1, 57)]
        stand = step('move', pack[0]['x'], pack[0]['y'] + 63, pack[0]['z'])
        flagged = dict(steps[(1, 57)], flags=S.FLAG_STAND_PULL)
        far, = self.report({(1, 56): stand, (1, 57): flagged}, pack, spawns, paths, movement)
        self.assertEqual(far['verdict'], 'far')
        self.assertAlmostEqual(far['home_yd'], 63, places=2)

    def test_cli_reports_every_pull_and_puts_far_first(self):
        steps = {(0, 0): step('pull', 0, 0, entry=101), (0, 1): step('move', 0, 0),
                 (0, 2): step('pull', 63, 0, flags=S.FLAG_STAND_PULL, entry=102), (0, 3): step('move', 0, 0),
                 (0, 4): step('pull', 63, 0, flags=S.FLAG_STAND_PULL, entry=103)}
        spawns = [spawn(1, 101, 0, 0, 0), spawn(2, 102, 63, 0, 0),
                  spawn(3, 103, 63, 0, 0, move=1, wander_recorded=False)]
        tsv, summary = io.StringIO(), io.StringIO()
        with (patch.object(S, 'load_plan_migrations', return_value=('fixture', 1, steps, [])),
              patch.object(S, 'read_spawns_tsv', return_value=spawns),
              contextlib.redirect_stdout(tsv), contextlib.redirect_stderr(summary)):
            self.assertEqual(R.main(['--plan', 'fixture']), 0)
        rows = list(csv.DictReader(io.StringIO(tsv.getvalue()), delimiter='\t'))
        self.assertEqual([row['verdict'] for row in rows], ['far', 'check', 'ok'])
        self.assertIn('1 far, 1 check', summary.getvalue())
        self.assertIn('fixture step 2 leg/seq 0/2 Move the stand', summary.getvalue())
        self.assertNotIn('fixture step 4', summary.getvalue())


if __name__ == '__main__':
    unittest.main()
