#!/usr/bin/env python3
"""Replay the Wailing Caverns patrol trial and its undo in SQLite."""
import collections
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import plan_scout as S  # noqa: E402
from test_route_guard import Replay  # noqa: E402
from wanderers_trial_checks import assert_patrol  # noqa: E402

PLAN = 'wailing_caverns'
DATA = HERE.parent / 'data' / 'plans'
APPLY = DATA / 'tries' / 'wanderers-wailing_caverns.sql'
UNDO = DATA / 'tries' / 'wanderers-wailing_caverns-undo.sql'
STEP = 'ai_dungeon_step'
UNIT = 'ai_dungeon_step_unit'
WALKER = '20038116:5761'


class WailingCavernsTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, cls.map_id, cls.steps, cls.units = S.load_plan_migrations(PLAN)

    def setUp(self):
        self.replay = Replay()
        self.addCleanup(self.replay.db.close)
        for table, rows in ((STEP, self.steps.values()), (UNIT, self.units)):
            for row in rows:
                columns = ', '.join(row)
                placeholders = ', '.join('?' for _ in row)
                sql = f'INSERT INTO {table} ({columns}) VALUES ({placeholders})'
                self.replay.db.execute(sql, tuple(row.values()))
                # A second plan with the same rows catches any write missing the plan filter.
                self.replay.db.execute(sql, tuple(dict(row, plan='other_plan').values()))

    def snapshot(self, plan=PLAN):
        steps = {(r['leg'], r['seq']): r for r in self.replay.rows(STEP) if r['plan'] == plan}
        units = {(r['leg'], r['seq'], r['idx']): r for r in self.replay.rows(UNIT) if r['plan'] == plan}
        return steps, units

    def apply(self, path):
        self.assertTrue(path.is_file(), f'{path.name} is missing')
        return self.replay.apply(path.name, path.read_text(encoding='utf-8'))

    def test_apply_twice_and_undo(self):
        before, before_units = self.snapshot()
        other = self.snapshot('other_plan')
        self.assertEqual(self.apply(APPLY), [])
        steps, units = self.snapshot()

        expected = {}
        for (leg, seq), old in before.items():
            seq += int(leg == 7 and seq > 5)
            expected[leg, seq] = dict(old, seq=seq)
        patrol = steps.pop((7, 6))
        self.assertEqual(steps, expected)
        self.assertEqual((patrol['kind'], patrol['entries'], patrol['patrol_wait_s']), ('pull', '5761', 91))
        self.assertEqual(tuple(patrol[c] for c in ('x', 'y', 'z')), tuple(before_units[7, 5, 3][c] for c in ('x', 'y', 'z')))
        expected_units = {}
        for (leg, seq, idx), old in before_units.items():
            if (leg, seq, idx) == (7, 5, 3):
                seq, idx = 6, 0
            elif leg == 7 and seq > 5:
                seq += 1
            expected_units[leg, seq, idx] = dict(old, seq=seq, idx=idx)
        self.assertEqual(units, expected_units)
        self.assertEqual(self.snapshot('other_plan'), other)

        applied = self.snapshot()
        self.assertTrue(self.apply(APPLY))
        self.assertEqual(self.snapshot(), applied)
        self.assertEqual(self.apply(UNDO), [])
        self.assertEqual(self.snapshot(), (before, before_units))
        self.assertEqual(self.snapshot('other_plan'), other)
        self.assertTrue(self.apply(UNDO))
        self.assertEqual(self.snapshot(), (before, before_units))

    def test_c10_no_longer_names_the_walker_with_the_pack(self):
        spawns = S.read_spawns_tsv(DATA, self.map_id)
        paths = S.read_paths_tsv(DATA, self.map_id)
        by_entry = collections.defaultdict(list)
        for spawn in spawns:
            by_entry[spawn['entry']].append(spawn)
        movement = S.read_movement_tsv(None)
        # The movement export gives this walker the default walking path with no node delays.
        movement['speeds'][5761] = (0.666668, 1.14286)
        movement['formations'].append((20033987, 20038114, 3))
        thresholds = dict(S.DEFAULTS, movement=movement)

        def c10():
            steps, units = self.snapshot()
            units = list(units.values())
            matched, _ = S.match_plan_units(units, by_entry)
            return [f for f in S.check_c10(PLAN, steps, units, matched, spawns, paths, [], thresholds, set())
                    if (f.leg, f.seq) in ((7, 5), (7, 6))]

        self.assertEqual([(f.seq, f.spawns, f.severity) for f in c10()], [(5, WALKER, 'warn')])
        self.assertEqual(self.apply(APPLY), [])
        self.assertEqual(c10(), [])
        steps, units = self.snapshot()
        assert_patrol(self, self.map_id, steps, units.values(), (7, 6), [20038116], movement)

    def test_apply_refuses_an_edited_pack_or_walker(self):
        edits = ((STEP, 'kind', 'move'), (STEP, 'entries', '3840'), (STEP, 'z', -80), (UNIT, 'z', -80))
        db = self.replay.db
        for table, column, value in edits:
            with self.subTest(table=table, column=column):
                where = 'plan = ? AND leg = 7 AND seq = 5'
                if table == UNIT:
                    where += ' AND idx = 3'
                old = db.execute(f'SELECT {column} FROM {table} WHERE {where}', (PLAN,)).fetchone()[0]
                update = f'UPDATE {table} SET {column} = ? WHERE {where}'
                db.execute(update, (value, PLAN))
                edited = self.snapshot()
                self.assertTrue(self.apply(APPLY))
                self.assertEqual(self.snapshot(), edited)
                db.execute(update, (old, PLAN))

        db.execute(f'DELETE FROM {UNIT} WHERE plan = ? AND leg = 7 AND seq = 5 AND idx = 1', (PLAN,))
        edited = self.snapshot()
        self.assertTrue(self.apply(APPLY))
        self.assertEqual(self.snapshot(), edited)

    def test_undo_refuses_an_edited_patrol(self):
        self.assertEqual(self.apply(APPLY), [])
        self.replay.db.execute(f'UPDATE {STEP} SET patrol_wait_s = 92 WHERE plan = ? AND leg = 7 AND seq = 6', (PLAN,))
        edited = self.snapshot()
        self.assertTrue(self.apply(UNDO))
        self.assertEqual(self.snapshot(), edited)


if __name__ == '__main__':
    unittest.main()
