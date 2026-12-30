#!/usr/bin/env python3
"""Replay the Deadmines patrol trial on the shipped route and check C10."""
from collections import defaultdict
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plan_scout as S  # noqa: E402
from test_plan_rows_forever import _sql_engine_run  # noqa: E402
from wanderers_trial_checks import assert_patrol  # noqa: E402


PLAN = 'deadmines'
TRIAL_BASE = '2026_12_23_59_tortoisebots_plan_deadmines_stair_lip.sql'
DATA = Path(S.DATA)
PACKS = {(0, 12): 2, (6, 9): 1}
PULLS = {(0, 13): ('634', 41, [20079189]),
         (0, 14): ('634,1729', 89, [20079151, 20079188]),
         (6, 10): ('622', 94, [20079213])}
FITS = [('deadmines 0/12', 1), ('deadmines 6/9', 1)]
UNDO_FITS = [('undo deadmines 6/9', 1), ('undo deadmines 0/12', 1)]


def unit_order(unit):
    return unit['leg'], unit['seq'], unit['idx']


class DeadminesTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, cls.map_id, cls.steps, cls.units = S.load_plan_migrations(PLAN, upto=TRIAL_BASE)

    def run_sql(self, undo=False, steps=None, units=None):
        suffix = '-undo' if undo else ''
        sql_file = DATA / 'tries' / f'wanderers-deadmines{suffix}.sql'
        self.assertTrue(sql_file.is_file(), f'missing {sql_file.name}')
        fits = []
        changed, after, bound = _sql_engine_run(self.steps if steps is None else steps,
                                                self.units if units is None else units,
                                                sql_file.read_text(encoding='utf-8'), reports=fits)
        return fits, changed, after, sorted(bound, key=unit_order)

    def test_trial_and_undo(self):
        paths = S.read_paths_tsv(DATA, self.map_id)
        formations = S.read_formations_tsv(DATA, self.map_id)
        spawns = S.read_spawns_tsv(DATA, self.map_id)
        by_entry = defaultdict(list)
        for spawn in spawns:
            by_entry[spawn['entry']].append(spawn)
        # The Deadmines formation and walk speeds used in the trial have no waypoint delays or speed overrides.
        movement = S.read_movement_tsv('')
        movement['formations'] = [(20079188, 20079151, 515), (20079188, 20079188, 515)]
        movement['speeds'] = {entry: (1.0, 1.14286) for entry in (622, 634, 1729)}
        matched, _ = S.match_plan_units(self.units, by_entry)
        before = S.wander_hits(PLAN, self.steps, self.units, matched, spawns, paths, formations, movement)
        self.assertEqual({(h['guid'], h['severity']) for h in before if (h['leg'], h['seq']) in PACKS},
                         {(20079151, 'hit'), (20079188, 'hit'), (20079189, 'hit'), (20079213, 'warn')})

        fits, _, steps, units = self.run_sql()
        self.assertEqual(fits, FITS)
        self.assertEqual(len(steps), len(self.steps) + len(PULLS))
        self.assertEqual(len(units), len(self.units) - 1)
        matched, _ = S.match_plan_units(units, by_entry)
        for key, (entries, wait, guids) in PULLS.items():
            row = steps[key]
            self.assertEqual((row['kind'], row['entries'], row['patrol_wait_s']), ('pull', entries, wait))
            self.assertEqual([m['spawn_id'] for m in matched if (m['leg'], m['seq']) == key], guids)
            assert_patrol(self, self.map_id, steps, units, key, guids, movement)
        for key, entry in [((0, 12), 4416), ((6, 9), 1731)]:
            self.assertEqual(steps[key]['entries'], str(entry))
            self.assertEqual([u['entry'] for u in units if (u['leg'], u['seq']) == key], [entry])
        pull_keys = PACKS.keys() | PULLS.keys()
        after = S.wander_hits(PLAN, steps, units, matched, spawns, paths, formations, movement)
        self.assertEqual([h for h in after if (h['leg'], h['seq']) in pull_keys], [])

        def shifted(leg, seq):
            return seq + sum(count for (pack_leg, pack_seq), count in PACKS.items() if leg == pack_leg and seq > pack_seq)

        for (leg, seq), row in self.steps.items():
            if (leg, seq) not in PACKS:
                new_seq = shifted(leg, seq)
                self.assertEqual(steps[leg, new_seq], {'ledge': None, **row, 'seq': new_seq})
        self.assertEqual([u for u in units if (u['leg'], u['seq']) not in pull_keys],
                         sorted((dict(u, seq=shifted(u['leg'], u['seq'])) for u in self.units
                                 if (u['leg'], u['seq']) not in PACKS), key=unit_order))

        zeros = [(label, 0) for label, _ in FITS]
        self.assertEqual(self.run_sql(steps=steps, units=units), (zeros, 0, steps, units))
        fits, _, restored, restored_units = self.run_sql(undo=True, steps=steps, units=units)
        self.assertEqual(fits, UNDO_FITS)
        # SQLite supplies NULL for nullable columns that older replayed rows omit.
        self.assertEqual(restored, {key: {'ledge': None, **row} for key, row in self.steps.items()})
        self.assertEqual(restored_units, sorted(self.units, key=unit_order))
        undo_zeros = [(label, 0) for label, _ in UNDO_FITS]
        self.assertEqual(self.run_sql(True, restored, restored_units), (undo_zeros, 0, restored, restored_units))

    def test_edited_pack_or_walker_is_left_alone(self):
        for step_edit, unit_edit in (({'kind': 'move'}, {}), ({'entries': '4416,1729,634'}, {}),
                                     ({'z': 59.26}, {}), ({}, {'role': 'first'}), ({}, {'z': 59.475})):
            with self.subTest(step=step_edit, unit=unit_edit):
                steps = dict(self.steps)
                steps[(0, 12)] = dict(steps[(0, 12)], **step_edit)
                units = [dict(u, **unit_edit) if unit_order(u) == (0, 12, 1) else u for u in self.units]
                fits, _, after, bound = self.run_sql(steps=steps, units=units)
                self.assertEqual(fits, [('deadmines 0/12', 0), ('deadmines 6/9', 1)])
                self.assertEqual({key: row for key, row in after.items() if key[0] == 0},
                                 {key: {'ledge': None, **row} for key, row in steps.items() if key[0] == 0})
                self.assertEqual([u for u in bound if u['leg'] == 0],
                                 sorted((u for u in units if u['leg'] == 0), key=unit_order))

    def test_unit_count_mismatch_is_left_alone(self):
        units = [u for u in self.units if unit_order(u) != (6, 9, 0)]
        fits, _, after, bound = self.run_sql(units=units)
        self.assertEqual(fits, [('deadmines 0/12', 1), ('deadmines 6/9', 0)])
        self.assertEqual(after[6, 9], {'ledge': None, **self.steps[6, 9]})
        self.assertEqual([u for u in bound if u['leg'] == 6], sorted((u for u in units if u['leg'] == 6), key=unit_order))

    def test_undo_leaves_edited_pull_alone(self):
        _, _, steps, units = self.run_sql()
        steps[0, 13]['patrol_wait_s'] = 45
        fits, _, after, bound = self.run_sql(undo=True, steps=steps, units=units)
        self.assertEqual(fits, [('undo deadmines 6/9', 1), ('undo deadmines 0/12', 0)])
        self.assertEqual({key: row for key, row in after.items() if key[0] == 0},
                         {key: row for key, row in steps.items() if key[0] == 0})
        self.assertEqual([u for u in bound if u['leg'] == 0], [u for u in units if u['leg'] == 0])

    def test_other_plan_with_same_rows_is_left_alone(self):
        steps = {key: {'ledge': None, **row, 'plan': 'other'} for key, row in self.steps.items()}
        units = sorted((dict(u, plan='other') for u in self.units), key=unit_order)
        for undo, expected in ((False, FITS), (True, UNDO_FITS)):
            zeros = [(label, 0) for label, _ in expected]
            self.assertEqual(self.run_sql(undo, steps, units), (zeros, 0, steps, units))


if __name__ == '__main__':
    unittest.main()
