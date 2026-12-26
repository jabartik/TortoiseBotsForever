#!/usr/bin/env python3
"""Offline replay of the trial against the locally supplied played route."""
import math
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plan_scout as scout  # noqa: E402
from test_plan_rows_forever import apply_migration, final_plan  # noqa: E402


PLAN = 'stratholme_undead'
ROOT = Path(__file__).resolve().parents[2]
PLAYED = ROOT / '.input' / 'undead-route-1226.sql'
TRIES = ROOT / 'forever' / 'data' / 'plans' / 'tries'
APPLY = TRIES / f'route-{PLAN}.sql'
UNDO = TRIES / f'route-{PLAN}-undo.sql'
GHOUL_MOVES = {(0, 77), (0, 82)}
CHANGED_STEPS = {(1, 65), (2, 8), (2, 9), (2, 11)}


def unit_key(unit):
    return unit['leg'], unit['seq'], unit['idx']


class StratholmeUndeadTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        steps, units = final_plan(PLAN)
        cls.shipped = steps, sorted(units, key=unit_key)

    def replay(self, path, state):
        self.assertTrue(path.is_file(), f'missing trial SQL: {path.name}')
        rows, units = apply_migration(*state, path.read_text(encoding='utf-8'), PLAN, source=path.name)
        return rows, sorted(units, key=unit_key)

    def played(self):
        if not PLAYED.is_file():
            self.skipTest('the played route export is required for this replay')
        played = self.replay(PLAYED, self.shipped)
        self.assertEqual((len(played[0]), len(played[1])), (446, 315))
        return played

    def test_only_trial_rows_change(self):
        before = self.played()
        rows, units = self.replay(APPLY, before)
        self.assertEqual(rows.keys(), before[0].keys())
        self.assertEqual({key for key in rows if rows[key] != before[0][key]}, CHANGED_STEPS)
        self.assertEqual(units, [unit for unit in before[1] if unit_key(unit)[:2] not in GHOUL_MOVES])
        self.assertEqual(rows[1, 65], dict(before[0][1, 65], patrol_wait_s=120, timeout_s=120))

        fight = scout._spawn_xyz(rows[2, 9])
        self.assertEqual(fight, scout._spawn_xyz(rows[2, 8]))
        self.assertGreaterEqual(math.dist(fight[:2], (3961, -3550)), 40)
        start = scout._spawn_xyz(before[0][2, 2])
        end = scout._spawn_xyz(before[0][2, 3])
        self.assertAlmostEqual(math.dist(start, fight) + math.dist(fight, end), math.dist(start, end), places=3)
        self.assertEqual(rows[2, 9]['flags'], before[0][2, 9]['flags'])
        self.assertEqual(rows[2, 10], before[0][2, 10])
        self.assertEqual(rows[2, 11]['flags'], before[0][2, 11]['flags'] | 16777216)
        self.assertEqual(rows[2, 11]['rest_mana_pct'], 100)

    def test_repeat_apply_and_exact_undo(self):
        before = self.played()
        after = self.replay(APPLY, before)
        self.assertNotEqual(after, before)
        self.assertEqual(self.replay(APPLY, after), after)
        self.assertEqual(self.replay(UNDO, after), before)
        self.assertEqual(self.replay(UNDO, before), before)

    def test_guards_refuse_shipped_and_edited_rows(self):
        for path in (APPLY, UNDO):
            with self.subTest(path=path.name):
                self.assertEqual(self.replay(path, self.shipped), self.shipped)
        before = self.played()
        for path, state in ((APPLY, before), (UNDO, self.replay(APPLY, before))):
            rows, units = state
            altered_rows = dict(rows)
            altered_rows[2, 10] = dict(rows[2, 10], x=3937.25)
            altered_units = [dict(unit, x=unit['x'] + 0.25) if unit_key(unit) == (0, 72, 1) else unit for unit in units]
            for edited in ((altered_rows, units), (rows, altered_units)):
                with self.subTest(path=path.name):
                    self.assertEqual(self.replay(path, edited), edited)


if __name__ == '__main__':
    unittest.main()
