#!/usr/bin/env python3
"""Replay the guarded Shadowfang Keep patrol trial and its undo."""

from collections import defaultdict
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))

import plan_scout as scout
from test_plan_rows_forever import _sql_engine_run
from wanderers_trial_checks import assert_patrol

PLAN = 'shadowfang_keep'
PACK = (2, 1)
PATROL = (2, 2)
TRIAL_BASE = '2026_12_31_01_tortoisebots_party_chat_water.sql'
TRIAL = Path(scout.DATA) / 'tries' / f'wanderers-{PLAN}.sql'
UNDO = TRIAL.with_name(f'wanderers-{PLAN}-undo.sql')


class ShadowfangKeepTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, cls.map_id, rows, units = scout.load_plan_migrations(PLAN, upto=TRIAL_BASE)
        _, cls.rows, cls.units = _sql_engine_run(rows, units, '')

    def apply(self, path, rows, units, fits=1):
        reports = []
        changed, after, bound = _sql_engine_run(rows, units, path.read_text(encoding='utf-8'), reports=reports)
        self.assertEqual([value for _, value in reports], [fits])
        self.assertEqual(bool(changed), bool(fits))
        return after, bound

    def test_trial_and_undo(self):
        spawns = scout.read_spawns_tsv(scout.DATA, self.map_id)
        paths = scout.read_paths_tsv(scout.DATA, self.map_id)
        formations = scout.read_formations_tsv(scout.DATA, self.map_id)
        by_entry = defaultdict(list)
        for spawn in spawns:
            by_entry[spawn['entry']].append(spawn)
        movement = scout.read_movement_tsv('')
        movement['speeds'][3854] = (1.0, 1.14286)
        movement['paths'][803008420] = (0, 0, 0)

        def hits(rows, units):
            matched, _ = scout.match_plan_units(units, by_entry)
            return [h for h in scout.wander_hits(PLAN, rows, units, matched, spawns, paths, formations, movement)
                    if (h['leg'], h['seq']) in (PACK, PATROL) and h['severity'] == 'hit']

        self.assertEqual([(h['leg'], h['seq'], h['guid'], h['named']) for h in hits(self.rows, self.units)],
                         [(2, 1, 20300842, 'spawn')])
        after, units = self.apply(TRIAL, self.rows, self.units)
        expected = dict(self.rows)
        expected[PACK] = dict(self.rows[PACK], entries='3875,3857,2110')
        expected[PATROL] = dict(self.rows[PATROL], patrol_wait_s=175)
        self.assertEqual((after, units), (expected, self.units))
        self.assertEqual(hits(after, units), [])
        assert_patrol(self, self.map_id, after, units, PATROL, [20300842], movement)
        self.assertEqual(self.apply(TRIAL, after, units, fits=0), (after, units))
        self.assertEqual(self.apply(UNDO, after, units), (self.rows, self.units))
        self.assertEqual(self.apply(UNDO, self.rows, self.units, fits=0), (self.rows, self.units))

    def test_changed_rows_block_both_scripts(self):
        after, units = self.apply(TRIAL, self.rows, self.units)
        for path, rows in ((TRIAL, self.rows), (UNDO, after)):
            moved_pack = dict(rows)
            moved_pack[PACK] = dict(rows[PACK], z=rows[PACK]['z'] + 1)
            moved_walker = [dict(u, z=u['z'] + 1) if (u['leg'], u['seq']) == PATROL else u for u in units]
            fewer_units = [u for u in units if (u['leg'], u['seq'], u['idx']) != (*PACK, 0)]
            other_steps = {key: dict(row, plan='other_plan') for key, row in rows.items()}
            other_units = [dict(u, plan='other_plan') for u in units]
            for steps, bound in ((moved_pack, units), (rows, moved_walker), (rows, fewer_units),
                                 (other_steps, other_units)):
                with self.subTest(path=path.name):
                    self.assertEqual(self.apply(path, steps, bound, fits=0), (steps, bound))


if __name__ == '__main__':
    unittest.main()
