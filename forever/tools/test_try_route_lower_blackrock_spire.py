#!/usr/bin/env python3
"""Offline replay of the Lower Blackrock Spire pit B trial and its undo."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plan_scout as scout  # noqa: E402
from test_plan_rows_forever import apply_migration  # noqa: E402


PLAN = 'lower_blackrock_spire'
TRIES = Path(scout.DATA) / 'tries'
APPLY = TRIES / f'route-{PLAN}.sql'
UNDO = TRIES / f'route-{PLAN}-undo.sql'
PULL = (1, 7)


class LowerBlackrockSpireTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, map_id, steps, units = scout.load_plan_migrations(PLAN)
        cls.before = steps, units
        cls.spawns = {spawn['guid']: spawn for spawn in scout.read_spawns_tsv(scout.DATA, map_id)}

    def replay(self, script, state):
        self.assertTrue(script.is_file(), f'missing trial SQL: {script.name}')
        return apply_migration(*state, script.read_text(encoding='utf-8'), PLAN, source=script.name)

    def test_plain_pull_keeps_its_target_and_the_rest_of_the_route(self):
        steps, units = self.before
        own, = (u for u in units if (u['leg'], u['seq']) == PULL)
        home = self.spawns[20043762]
        self.assertEqual(own['entry'], home['entry'])
        for actual, expected in zip(scout._spawn_xyz(own), scout._spawn_xyz(home)):
            self.assertAlmostEqual(actual, expected, places=4)
        expected_steps = dict(steps)
        expected_steps[PULL] = dict(steps[PULL], flags=0, param=0, step_off_yd=None)
        self.assertEqual(self.replay(APPLY, self.before), (expected_steps, units))

    def test_second_apply_and_undo(self):
        after = self.replay(APPLY, self.before)
        self.assertNotEqual(after, self.before)
        self.assertEqual(self.replay(APPLY, after), after)
        self.assertEqual(self.replay(UNDO, after), self.before)
        self.assertEqual(self.replay(UNDO, self.before), self.before)

    def test_step_and_unit_edits_block_each_transaction(self):
        after = self.replay(APPLY, self.before)
        for script, (steps, units) in ((APPLY, self.before), (UNDO, after)):
            for edit_unit in (False, True):
                with self.subTest(script=script.name, unit=edit_unit):
                    changed_steps = {key: dict(row) for key, row in steps.items()}
                    changed_units = [dict(unit) for unit in units]
                    if edit_unit:
                        next(u for u in changed_units if (u['leg'], u['seq']) == PULL)['x'] += 0.25
                    else:
                        changed_steps[1, 6]['x'] += 0.25
                    edited = changed_steps, changed_units
                    self.assertEqual(self.replay(script, edited), edited)


if __name__ == '__main__':
    unittest.main()
