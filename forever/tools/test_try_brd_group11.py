#!/usr/bin/env python3
"""Replay the Blackrock Depths group 11 trial and its undo offline."""

from pathlib import Path
import unittest

import plan_scout as scout
from test_plan_rows_forever import apply_migration

PLAN = 'blackrock_depths'
TRIAL = Path(scout.DATA) / 'tries' / 'brd-group11.sql'
UNDO = TRIAL.with_name('brd-group11-undo.sql')
OTHER_TRIAL = TRIAL.with_name('route-blackrock_depths.sql')
EARLY_PULLS = {75: 27, 74: 28, 30: 30, 28: 32, 29: 33, 27: 34, 26: 36}
RESTS = {26: 25, 29: 75, 31: 30, 35: 27}
RETURNS = {37: 27, 38: 28, 39: 30, 83: 74, 84: 75}


def unit_key(unit):
    return unit['leg'], unit['seq'], unit['idx']


def moved_seq(leg, seq):
    if leg == 0 and 31 <= seq <= 73:
        return seq + 9
    return EARLY_PULLS.get(seq, seq) if leg == 0 else seq


class BlackrockDepthsGroup11Trial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, cls.map_id, rows, units = scout.load_plan_migrations(PLAN)
        cls.before = rows, sorted(units, key=unit_key)

    def replay(self, path, state=None):
        self.assertTrue(path.is_file(), f'missing trial SQL: {path.name}')
        rows, units = self.before if state is None else state
        rows, units = apply_migration(rows, units, path.read_text(encoding='utf-8'), PLAN, source=path.name)
        return rows, sorted(units, key=unit_key)

    def test_route_order_and_unit_ownership(self):
        self.assertEqual(self.map_id, 230)
        rows, units = self.replay(TRIAL)
        old_rows, old_units = self.before
        expected = {}
        for (leg, seq), row in old_rows.items():
            new_seq = moved_seq(leg, seq)
            expected[leg, new_seq] = dict(row, seq=new_seq)
        for seq, source in (RESTS | RETURNS).items():
            kind = 'rest' if seq in RESTS else 'move'
            expected[0, seq] = dict(
                old_rows[0, 31], seq=seq, kind=kind, flags=1048640 if kind == 'rest' else 0,
                comment=rows[0, seq]['comment'], **{axis: old_rows[0, source][axis] for axis in 'xyz'},
            )
        self.assertEqual(rows, expected)
        self.assertEqual(units, sorted(
            (dict(unit, seq=moved_seq(unit['leg'], unit['seq'])) for unit in old_units), key=unit_key,
        ))
        pulls = [row for (leg, seq), row in sorted(rows.items())
                 if leg == 0 and 26 <= seq <= 36 and row['kind'] in ('pull', 'boss')]
        self.assertEqual(pulls[0]['entry'], 9018)
        self.assertEqual([row['comment'] for row in pulls[1:]],
                         [f'pull group {n}' for n in (29, 15, 13, 14, 12, 11)])
        self.assertEqual(sorted(seq for leg, seq in rows if leg == 0), list(range(85)))

    def test_apply_twice_and_exact_undo(self):
        trial = self.replay(TRIAL)
        self.assertNotEqual(trial, self.before)
        self.assertEqual(self.replay(TRIAL, trial), trial)
        self.assertEqual(self.replay(UNDO, trial), self.before)
        self.assertEqual(self.replay(UNDO), self.before)

    def test_edited_step_or_unit_blocks_apply_and_undo(self):
        trial = self.replay(TRIAL)
        for script, state, seq in ((TRIAL, self.before, 26), (UNDO, trial, 36)):
            for edit_unit in (False, True):
                with self.subTest(script=script.name, unit=edit_unit):
                    rows = {key: dict(row) for key, row in state[0].items()}
                    units = [dict(unit) for unit in state[1]]
                    row = next(u for u in units if unit_key(u)[:2] == (0, seq)) if edit_unit else rows[0, seq]
                    row['x'] += 0.25
                    self.assertEqual(self.replay(script, (rows, units)), (rows, units))

    def test_trials_cannot_be_combined_in_either_order(self):
        for first, second in ((TRIAL, OTHER_TRIAL), (OTHER_TRIAL, TRIAL)):
            with self.subTest(first=first.name):
                applied = self.replay(first)
                self.assertNotEqual(applied, self.before)
                self.assertEqual(self.replay(second, applied), applied)


if __name__ == '__main__':
    unittest.main()
