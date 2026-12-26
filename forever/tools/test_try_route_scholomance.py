#!/usr/bin/env python3
"""Offline replay of the Scholomance trial and its undo."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plan_scout as scout  # noqa: E402
from test_plan_rows_forever import apply_migration  # noqa: E402

PLAN = 'scholomance'
TRIES = Path(scout.DATA) / 'tries'
APPLY = TRIES / 'route-scholomance.sql'
UNDO = TRIES / 'route-scholomance-undo.sql'
WEST_B_REST = (2, 31)
WEST_B_PULL = (2, 34)


class ScholomanceTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, _, cls.rows, cls.units = scout.load_plan_migrations(PLAN)

    def replay(self, sql, rows=None, units=None):
        self.assertTrue(sql.is_file(), f'missing trial SQL: {sql.name}')
        return apply_migration(self.rows if rows is None else rows, self.units if units is None else units,
                               sql.read_text(encoding='utf-8'), PLAN, source=sql.name)

    def test_only_west_b_mana_gate_changes(self):
        self.assertEqual(self.rows[WEST_B_REST]['flags'], 1048576)
        self.assertEqual(self.rows[WEST_B_PULL]['ledge'], '190 104 215 104')
        self.assertIsNone(self.rows[WEST_B_PULL]['rest_mana_pct'])
        expected = dict(self.rows)
        expected[WEST_B_PULL] = dict(self.rows[WEST_B_PULL], rest_mana_pct=100)
        self.assertEqual(self.replay(APPLY), (expected, self.units))

    def test_second_apply_and_exact_undo(self):
        after = self.replay(APPLY)
        self.assertNotEqual(after, (self.rows, self.units))
        self.assertEqual(self.replay(APPLY, *after), after)
        self.assertEqual(self.replay(UNDO, *after), (self.rows, self.units))
        self.assertEqual(self.replay(UNDO), (self.rows, self.units))

    def test_route_or_unit_edits_prevent_apply_and_undo(self):
        after = self.replay(APPLY)
        for script, (rows, units) in ((APPLY, (self.rows, self.units)), (UNDO, after)):
            with self.subTest(script=script.name):
                edited = dict(rows)
                edited[0, 98] = dict(rows[0, 98], x=206)
                self.assertEqual(self.replay(script, edited, units), (edited, units))
                children = [dict(unit) for unit in units]
                next(unit for unit in children if (unit['leg'], unit['seq']) == WEST_B_PULL)['x'] += 0.25
                self.assertEqual(self.replay(script, rows, children), (rows, children))


if __name__ == '__main__':
    unittest.main()
