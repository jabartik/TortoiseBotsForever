#!/usr/bin/env python3
"""Replay the Blackrock Depths trials together on the shipped plan."""

from collections import Counter
from itertools import permutations, product
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plan_scout as scout
from test_plan_rows_forever import apply_migration

PLAN = 'blackrock_depths'
TRIES = Path(scout.DATA) / 'tries'
LEGS = {'brd-group11': {0}, 'route-blackrock_depths': {1, 3}, 'brd-throne': {8, 9}}


def unit_key(unit):
    return unit['leg'], unit['seq'], unit['idx']


def unit_contents(units):
    return Counter(tuple(sorted((key, value) for key, value in unit.items() if key != 'seq')) for unit in units)


class BlackrockDepthsCombinedTrials(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, _, rows, units = scout.load_plan_migrations(PLAN)
        cls.before = rows, sorted(units, key=unit_key)

    def replay(self, trial, state, undo=False):
        path = TRIES / (trial + ('-undo.sql' if undo else '.sql'))
        rows, units = apply_migration(*state, path.read_text(encoding='utf-8'), PLAN, source=path.name)
        return rows, sorted(units, key=unit_key)

    def test_all_apply_and_undo_orders(self):
        expected_rows, expected_units = self.before[0].copy(), self.before[1].copy()
        for trial, legs in LEGS.items():
            rows, units = self.replay(trial, self.before)
            self.assertTrue(rows != self.before[0], f'{trial} did not apply alone')
            expected_rows = {key: row for key, row in expected_rows.items() if key[0] not in legs}
            expected_rows.update((key, row) for key, row in rows.items() if key[0] in legs)
            expected_units = [u for u in expected_units if u['leg'] not in legs] + [u for u in units if u['leg'] in legs]
        expected = expected_rows, sorted(expected_units, key=unit_key)
        self.assertEqual(unit_contents(expected[1]), unit_contents(self.before[1]))
        self.assertEqual(len({unit_key(u) for u in expected[1]}), len(expected[1]))
        self.assertTrue(all(unit_key(u)[:2] in expected[0] for u in expected[1]))

        for order in permutations(LEGS):
            with self.subTest(apply=order):
                state = self.before
                for trial in order:
                    after = self.replay(trial, state)
                    self.assertTrue(after != state, f'{trial} did not apply')
                    self.assertEqual(self.replay(trial, after), after, trial)
                    state = after
                self.assertEqual(state, expected)

        for order in permutations(LEGS):
            with self.subTest(undo=order):
                state = expected
                for trial in order:
                    after = self.replay(trial, state, undo=True)
                    self.assertTrue(after != state, f'{trial} did not undo')
                    state = after
                self.assertEqual(state, self.before)

    def test_edit_in_a_touched_leg_blocks_only_its_trial(self):
        loaded = self.before
        for trial in LEGS:
            loaded = self.replay(trial, loaded)
        for owner, legs in LEGS.items():
            for leg, undo, table in product(sorted(legs), (False, True), ('step', 'unit')):
                with self.subTest(owner=owner, leg=leg, undo=undo, table=table):
                    state = loaded if undo else self.before
                    rows = {key: row.copy() for key, row in state[0].items()}
                    units = [u.copy() for u in state[1]]
                    records = rows.values() if table == 'step' else units
                    next(row for row in records if row['leg'] == leg)['comment'] += ' edited'
                    edited = rows, units
                    for trial in LEGS:
                        after = self.replay(trial, edited, undo)
                        self.assertEqual(after == edited, trial == owner, trial)


if __name__ == '__main__':
    unittest.main()
