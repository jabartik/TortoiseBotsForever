#!/usr/bin/env python3
"""Replay the Blackrock Depths throne approach trial and its undo offline."""

from math import dist
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plan_pull_reach as reach
import plan_scout as scout
from test_plan_rows_forever import apply_migration


PLAN = 'blackrock_depths'
TRIES = Path(scout.DATA) / 'tries'
APPLY = TRIES / 'brd-throne.sql'
UNDO = TRIES / 'brd-throne-undo.sql'
ROUTE = TRIES / 'route-blackrock_depths.sql'
APPROACH = (8, 133)
STAND = (8, 135)
PULL = (8, 136)
NEXT = (8, 137)


def unit_key(unit):
    return unit['leg'], unit['seq'], unit['idx']


class BlackrockDepthsThroneTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, cls.map_id, steps, units = scout.load_plan_migrations(PLAN)
        cls.before = steps, sorted(units, key=unit_key)
        cls.spawns = scout.read_spawns_tsv(scout.DATA, cls.map_id)
        cls.paths = scout.read_paths_tsv(scout.DATA, cls.map_id)
        cls.formations = scout.read_formations_tsv(scout.DATA, cls.map_id)

    def replay(self, path, state=None):
        self.assertTrue(path.is_file(), f'missing trial SQL: {path.name}')
        steps, units = self.before if state is None else state
        rows, children = apply_migration(steps, units, path.read_text(encoding='utf-8'), PLAN, source=path.name)
        return rows, sorted(children, key=unit_key)

    def test_stand_is_the_only_new_row_and_every_unit_is_kept(self):
        rows, units = self.replay(APPLY)
        old_rows, old_units = self.before

        def moved(leg, seq):
            return seq + int(leg == STAND[0] and seq >= STAND[1])

        expected = {(leg, moved(leg, seq)): dict(row, seq=moved(leg, seq)) for (leg, seq), row in old_rows.items()}
        expected[PULL]['flags'] = scout.FLAG_STAND_PULL | 16777216
        self.assertEqual({key: row for key, row in rows.items() if key != STAND}, expected)
        self.assertEqual(len(rows), len(old_rows) + 1)
        self.assertEqual(rows[STAND]['kind'], 'move')
        self.assertEqual(rows[STAND]['flags'], 64)
        self.assertEqual(scout._spawn_xyz(rows[STAND]), scout._spawn_xyz(old_rows[APPROACH]))
        self.assertEqual(units, sorted((dict(u, seq=moved(u['leg'], u['seq'])) for u in old_units), key=unit_key))

    def test_stand_reaches_group_60_away_from_group_61_and_bosses(self):
        rows, units = self.replay(APPLY)
        stand = scout.stand_point_for(rows, PULL)
        old_point = scout._spawn_xyz(self.before[0][STAND])
        groups = {
            key: [scout._spawn_xyz(u) for u in units if unit_key(u)[:2] == key]
            for key in (PULL, NEXT)
        }
        self.assertEqual([len(groups[PULL]), len(groups[NEXT])], [6, 5])
        self.assertLess(min(dist(stand, p) for p in groups[PULL]), reach.SHOT_YD)
        self.assertGreater(min(dist(stand, p) for p in groups[NEXT]), 45)
        self.assertLess(min(dist(old_point, p) for p in groups[NEXT]), 19)
        self.assertLessEqual(max(dist(stand, p) for p in groups[PULL]), 36.5)
        for spawn in self.spawns:
            if spawn['entry'] in (9019, 8929):
                boss = scout._spawn_xyz(spawn)
                self.assertGreater(dist(stand, boss), dist(old_point, boss))
        report, = (row for row in reach.pull_reach(
            PLAN, rows, units, self.spawns, self.paths, self.formations, scout.read_movement_tsv('')
        ) if (row['leg'], row['seq']) == PULL)
        self.assertEqual(report['verdict'], 'ok')

    def test_repeat_apply_and_exact_undo(self):
        after = self.replay(APPLY)
        self.assertNotEqual(after, self.before)
        self.assertEqual(self.replay(APPLY, after), after)
        self.assertEqual(self.replay(UNDO, after), self.before)
        self.assertEqual(self.replay(UNDO), self.before)

    def test_step_and_unit_edits_block_apply_and_undo(self):
        after = self.replay(APPLY)
        for path, state in ((APPLY, self.before), (UNDO, after)):
            for table in ('step', 'unit'):
                with self.subTest(path=path.name, table=table):
                    steps = {key: dict(row) for key, row in state[0].items()}
                    units = [dict(unit) for unit in state[1]]
                    unit_row = PULL if path == APPLY else NEXT
                    row = steps[STAND] if table == 'step' else next(u for u in units if unit_key(u)[:2] == unit_row)
                    row['comment'] += ' edited'
                    self.assertEqual(self.replay(path, (steps, units)), (steps, units))

    def test_route_trial_can_be_loaded_first_and_undone_last(self):
        route = self.replay(ROUTE)
        self.assertNotEqual(route, self.before)
        both = self.replay(APPLY, route)
        self.assertNotEqual(both, route)
        self.assertEqual(self.replay(UNDO, both), route)
        self.assertEqual(self.replay(ROUTE.with_name('route-blackrock_depths-undo.sql'), route), self.before)


if __name__ == '__main__':
    unittest.main()
