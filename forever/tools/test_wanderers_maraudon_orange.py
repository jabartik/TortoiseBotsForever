#!/usr/bin/env python3
"""Replay the guarded Maraudon Orange patrol trial and its undo."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))

import plan_scout as scout
from test_plan_rows_forever import _sql_engine_run
from wanderers_trial_checks import assert_patrol, maraudon_patrol_movement, MARAUDON_WALKERS

PLAN = 'maraudon_orange'
PATROL = (4, 152)
TRIAL = Path(scout.DATA) / 'tries' / f'wanderers-{PLAN}.sql'
UNDO = TRIAL.with_name(f'wanderers-{PLAN}-undo.sql')


class MaraudonOrangeTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, cls.map_id, rows, units = scout.load_plan_migrations(PLAN)
        _, cls.rows, cls.units = _sql_engine_run(rows, units, '')

    def apply(self, path, rows, units, fits=1):
        reports = []
        changed, after, bound = _sql_engine_run(rows, units, path.read_text(encoding='utf-8'), reports=reports)
        self.assertEqual([value for _, value in reports], [fits])
        self.assertEqual(changed, fits)
        return after, bound

    def test_wait_twice_and_undo(self):
        after, units = self.apply(TRIAL, self.rows, self.units)
        expected = dict(self.rows)
        expected[PATROL] = dict(self.rows[PATROL], patrol_wait_s=81)
        self.assertEqual((after, units), (expected, self.units))
        assert_patrol(self, self.map_id, after, units, PATROL, MARAUDON_WALKERS, maraudon_patrol_movement())
        self.assertEqual(self.apply(TRIAL, after, units, fits=0), (after, units))
        self.assertEqual(self.apply(UNDO, after, units), (self.rows, self.units))
        self.assertEqual(self.apply(UNDO, self.rows, self.units, fits=0), (self.rows, self.units))

    def test_changed_rows_block_both_scripts(self):
        after, units = self.apply(TRIAL, self.rows, self.units)
        for path, rows in ((TRIAL, self.rows), (UNDO, after)):
            moved_patrol = dict(rows)
            moved_patrol[PATROL] = dict(rows[PATROL], z=rows[PATROL]['z'] + 1)
            moved_walker = [dict(u, z=u['z'] + 1) if (u['leg'], u['seq'], u['idx']) == (*PATROL, 0)
                            else u for u in units]
            fewer_units = [u for u in units if (u['leg'], u['seq'], u['idx']) != (*PATROL, 1)]
            other_steps = {key: dict(row, plan='other_plan') for key, row in rows.items()}
            other_units = [dict(u, plan='other_plan') for u in units]
            for steps, bound in ((moved_patrol, units), (rows, moved_walker), (rows, fewer_units),
                                 (other_steps, other_units)):
                with self.subTest(path=path.name):
                    self.assertEqual(self.apply(path, steps, bound, fits=0), (steps, bound))


if __name__ == '__main__':
    unittest.main()
