#!/usr/bin/env python3
"""Replay the guarded Maraudon Purple trial and its undo without a world database."""
from collections import defaultdict
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plan_scout as S  # noqa: E402
import test_plan_rows_forever as T  # noqa: E402
from wanderers_trial_checks import assert_patrol, maraudon_patrol_movement, MARAUDON_WALKERS  # noqa: E402

PLAN = 'maraudon_purple'
TSV = Path(T.ROOT) / 'data' / 'plans'
PACK = (PLAN, 3, 54)
PATROL = (PLAN, 3, 55)
STEP_KEY = ('plan', 'leg', 'seq')
UNIT_KEY = STEP_KEY + ('idx',)


def unit_rows(units):
    return {tuple(u[c] for c in UNIT_KEY): u for u in units}


class MaraudonPurpleTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        plan, cls.map_id, rows, units = S.load_plan_migrations(PLAN)
        other, _, other_rows, other_units = S.load_plan_migrations('maraudon_orange')
        combined = {(plan, *k): row for k, row in rows.items()}
        combined.update({(other, *k): row for k, row in other_rows.items()})
        _, cls.rows, cls.units = T._sql_engine_run(combined, units + other_units, '', step_key=STEP_KEY)

    def apply_sql(self, rows, units, suffix='', fits=1):
        text = (TSV / 'tries' / f'wanderers-{PLAN}{suffix}.sql').read_text(encoding='utf-8')
        reports = []
        changed, rows, units = T._sql_engine_run(rows, units, text, step_key=STEP_KEY, reports=reports)
        label = f'undo {PLAN} 3/54' if suffix else f'{PLAN} 3/54'
        self.assertEqual(reports, [(label, fits)])
        self.assertEqual(bool(changed), bool(fits))
        return rows, units

    def c10_hits(self, rows, units):
        steps = {(leg, seq): row for (plan, leg, seq), row in rows.items() if plan == PLAN}
        units = [u for u in units if u['plan'] == PLAN]
        spawns = S.read_spawns_tsv(TSV, self.map_id)
        by_entry = defaultdict(list)
        for spawn in spawns:
            by_entry[spawn['entry']].append(spawn)
        matches, _ = S.match_plan_units(units, by_entry)
        # Movement export for this formation. The path itself is in the map's committed path list.
        paths = S.read_paths_tsv(TSV, self.map_id)
        findings = S.check_c10(PLAN, steps, units, matches, spawns, paths, [],
                               {'movement': maraudon_patrol_movement(), 'faction': 'horde'}, frozenset())
        return [f.spawns for f in findings if f.severity == 'hit' and f.leg == 3 and f.seq in (54, 55)]

    def test_split_and_restore(self):
        self.assertCountEqual(self.c10_hits(self.rows, self.units),
                              ['20056501:11784', *(f'{guid}:11783' for guid in range(20056502, 20056506))])
        rows, units = self.apply_sql(self.rows, self.units)
        self.assertEqual(self.c10_hits(rows, units), [])
        self.assertEqual(rows[PACK], dict(self.rows[PACK], entries='11789'))
        pull = rows[PATROL]
        self.assertEqual((pull['kind'], pull['entries'], pull['patrol_wait_s']), ('pull', '11783,11784', 81))
        assert_patrol(self, self.map_id, {(3, 55): pull}, [u for u in units if u['plan'] == PLAN],
                      (3, 55), MARAUDON_WALKERS, maraudon_patrol_movement())

        def shifted(row):
            if row['plan'] == PLAN and row['leg'] == 3 and row['seq'] > 54:
                return dict(row, seq=row['seq'] + 1)
            return row

        old_steps = {tuple(r[c] for c in STEP_KEY): r for r in map(shifted, self.rows.values())}
        old_steps[PACK] = dict(old_steps[PACK], entries='11789')
        self.assertEqual({k: r for k, r in rows.items() if k != PATROL}, old_steps)
        expected_units = [dict(u, seq=55, idx=u['idx'] - 5)
                          if (u['plan'], u['leg'], u['seq']) == PACK and u['idx'] >= 5 else shifted(u)
                          for u in self.units]
        self.assertEqual(unit_rows(units), unit_rows(expected_units))

        again, again_units = self.apply_sql(rows, units, fits=0)
        self.assertEqual(again, rows)
        self.assertEqual(unit_rows(again_units), unit_rows(units))
        restored, restored_units = self.apply_sql(rows, units, '-undo')
        self.assertEqual(restored, self.rows)
        self.assertEqual(unit_rows(restored_units), unit_rows(self.units))
        again, again_units = self.apply_sql(restored, restored_units, '-undo', fits=0)
        self.assertEqual(again, restored)
        self.assertEqual(unit_rows(again_units), unit_rows(restored_units))

    def test_refuses_edited_rows(self):
        for column, value in (('kind', 'boss'), ('entries', '11789'), ('z', -171.149)):
            with self.subTest(column=column):
                edited = dict(self.rows)
                edited[PACK] = dict(edited[PACK], **{column: value})
                rows, units = self.apply_sql(edited, self.units, fits=0)
                self.assertEqual(rows, edited)
                self.assertEqual(unit_rows(units), unit_rows(self.units))

        edited_units = unit_rows(self.units)
        walker = edited_units[(*PACK, 7)]
        edited_units[(*PACK, 7)] = dict(walker, x=175.57)
        rows, units = self.apply_sql(self.rows, edited_units.values(), fits=0)
        self.assertEqual(rows, self.rows)
        self.assertEqual(unit_rows(units), edited_units)

        rows, units = self.apply_sql(self.rows, self.units)
        rows[PATROL]['patrol_wait_s'] = 82
        kept, kept_units = self.apply_sql(rows, units, '-undo', fits=0)
        self.assertEqual(kept, rows)
        self.assertEqual(unit_rows(kept_units), unit_rows(units))


if __name__ == '__main__':
    unittest.main()
