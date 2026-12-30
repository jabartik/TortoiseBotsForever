#!/usr/bin/env python3
"""Replay the courtyard trial and its undo against the shipped route."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_plan_rows_forever import apply_migration, final_plan  # noqa: E402

PLAN = 'stratholme_live'
TRIES = Path(__file__).resolve().parents[1] / 'data' / 'plans' / 'tries'
TRIAL = TRIES / f'route-{PLAN}.sql'
UNDO = TRIES / f'route-{PLAN}-undo.sql'
COURTYARD_PULLS = {(2, 26), (2, 27), (2, 28)}


def unit_key(unit):
    return unit['leg'], unit['seq'], unit['idx']


class StratholmeLiveTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        steps, units = final_plan(PLAN)
        cls.before = steps, sorted(units, key=unit_key)

    def replay(self, path, state):
        self.assertTrue(path.is_file(), f'missing trial SQL: {path.name}')
        steps, units = apply_migration(*state, path.read_text(encoding='utf-8'), PLAN, source=path.name)
        return steps, sorted(units, key=unit_key)

    def test_only_three_courtyard_pulls_require_a_full_rest(self):
        steps, units = self.before
        self.assertEqual([sorted(steps)[index] for index in (243, 244, 245)], sorted(COURTYARD_PULLS))
        self.assertTrue(all(steps[key]['kind'] == 'pull' for key in COURTYARD_PULLS))
        expected = dict(steps)
        for key in COURTYARD_PULLS:
            self.assertIsNone(steps[key]['rest_hp_pct'])
            self.assertIsNone(steps[key]['rest_mana_pct'])
            expected[key] = dict(steps[key], rest_hp_pct=95, rest_mana_pct=95)
        actual, actual_units = self.replay(TRIAL, self.before)
        self.assertEqual(actual.keys(), expected.keys())
        for key in expected:
            self.assertEqual(actual[key], expected[key], f'row {key}')
        self.assertEqual(actual_units, units)

    def test_repeat_apply_and_exact_undo(self):
        after = self.replay(TRIAL, self.before)
        self.assertNotEqual(after[0][2, 26], self.before[0][2, 26])
        self.assertEqual(self.replay(TRIAL, after), after)
        self.assertEqual(self.replay(UNDO, after), self.before)
        self.assertEqual(self.replay(UNDO, self.before), self.before)

    def test_edited_courtyard_step_or_unit_blocks_both_scripts(self):
        after = self.replay(TRIAL, self.before)
        for script, (steps, units) in ((TRIAL, self.before), (UNDO, after)):
            edited_steps = dict(steps)
            edited_steps[2, 29] = dict(steps[2, 29], comment='edited')
            edited_units = [
                dict(unit, comment='edited') if unit_key(unit) == (2, 29, 0) else unit
                for unit in units
            ]
            for edited in ((edited_steps, units), (steps, edited_units)):
                with self.subTest(script=script.name, edited_step=edited[0] is edited_steps):
                    self.assertEqual(self.replay(script, edited), edited)

    def test_trial_can_apply_after_a_hall_edit(self):
        steps, units = self.before
        key = sorted(steps)[203]
        edited = {**steps, key: dict(steps[key], comment='edited')}
        old = edited, units
        after = self.replay(TRIAL, old)
        expected, expected_units = self.replay(TRIAL, self.before)
        self.assertEqual(after, ({**expected, key: edited[key]}, expected_units))
        self.assertEqual(self.replay(UNDO, after), old)


if __name__ == '__main__':
    unittest.main()
