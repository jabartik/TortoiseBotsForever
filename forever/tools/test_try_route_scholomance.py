#!/usr/bin/env python3
"""Offline replay of the Scholomance trial and its undo."""
from collections import defaultdict
import math
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plan_scout as scout  # noqa: E402
from plan_runners import fight_place  # noqa: E402
from test_plan_rows_forever import apply_migration  # noqa: E402

PLAN = 'scholomance'
TRIES = Path(scout.DATA) / 'tries'
APPLY = TRIES / 'route-scholomance.sql'
UNDO = TRIES / 'route-scholomance-undo.sql'
# Rest and fight points are copied from played rows, except for the point along the Students' walk.
POINTS = {
    (0, 34): (0, 31), (0, 95): (2, 0), (0, 98): (2, 0),
    (2, 32): (2, 23), (2, 58): (2, 56), (2, 64): (2, 62), (2, 67): (2, 62),
    (2, 73): (99.2, 66.0, 98.92559814453125), (2, 79): (2, 77), (2, 82): (2, 77),
}
WALK_RESTS = {
    (0, 34), (0, 68), (0, 98), (0, 107), (1, 8), (2, 58), (2, 64), (2, 67), (2, 73),
    (2, 79), (2, 82), (2, 97),
}
LEDGES = {(2, 9), (2, 14), (2, 19), (2, 28), (2, 34)}


def point(row):
    return scout._spawn_xyz(row)


def signed_yd(ledge, target):
    ax, ay, bx, by = map(float, ledge.split())
    x, y = target
    return ((bx - ax) * (y - ay) - (by - ay) * (x - ax)) / math.hypot(bx - ax, by - ay)


class ScholomanceTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, map_id, cls.rows, cls.units = scout.load_plan_migrations(PLAN)
        cls.spawns = scout.read_spawns_tsv(scout.DATA, map_id)
        cls.paths = scout.read_paths_tsv(scout.DATA, map_id)
        cls.formations = scout.read_formations_tsv(scout.DATA, map_id)

    def replay(self, sql, rows=None, units=None):
        self.assertTrue(sql.is_file(), f'missing trial SQL: {sql.name}')
        return apply_migration(self.rows if rows is None else rows, self.units if units is None else units,
                               sql.read_text(encoding='utf-8'), PLAN, source=sql.name)

    def test_ledge_margin_and_west_b_fight_place(self):
        rows, _ = self.replay(APPLY)
        for key in ((2, 9), (2, 14), (2, 19)):
            with self.subTest(row=key):
                self.assertGreaterEqual(signed_yd(rows[key]['ledge'], (200.8, 116.1)), 3)
        self.assertGreaterEqual(signed_yd(rows[2, 28]['ledge'], point(rows[2, 28])[:2]), 3)
        west_b = 2, 34
        self.assertGreaterEqual(signed_yd(rows[west_b]['ledge'], (192.6, 104.8)), 3)
        order = sorted(rows)
        fight = fight_place(rows, order, order.index(west_b))
        self.assertEqual(fight, point(self.rows[2, 23]))
        self.assertGreater(math.dist(fight[:2], (192.6, 104.8)), 5)
        self.assertEqual(rows[west_b].get('rest_mana_pct'), 95)

    def test_rest_points_clear_living_homes_and_patrol_paths(self):
        rows, units = self.replay(APPLY)
        by_entry = defaultdict(list)
        for spawn in self.spawns:
            by_entry[spawn['entry']].append(spawn)
        matched, _ = scout.match_plan_units(units, by_entry)
        dead, _, _, _, _ = scout.simulate_plan(rows, self.spawns, self.formations, matched, 10, 'horde')
        for key in WALK_RESTS:
            with self.subTest(row=key):
                rest = point(rows[key])
                self.assertTrue(rows[key]['flags'] & 64)
                for spawn in self.spawns:
                    if spawn['guid'] in dead[key] or not scout.is_hostile(spawn, {4075}):
                        continue
                    if abs(rest[2] - spawn['z']) <= scout.DEFAULTS['storey_yd']:
                        self.assertGreaterEqual(math.dist(rest, point(spawn)), 25, spawn['guid'])
                    nodes = [node[1:4] for node in self.paths.get(spawn['path'], ())]
                    for start, end in zip(nodes, nodes[1:] + nodes[:1]):
                        self.assertGreaterEqual(scout._point_seg_dist3(rest, start, end), 25, spawn['guid'])

    def test_hall_runner_fight_points_clear_the_later_group(self):
        rows, _ = self.replay(APPLY)
        order = sorted(rows)
        later_group = [point(unit) for unit in self.units if (unit['leg'], unit['seq']) == (1, 10)]
        self.assertTrue(later_group)
        for key in ((0, 97), (0, 100)):
            with self.subTest(row=key):
                fight = fight_place(rows, order, order.index(key))
                self.assertGreaterEqual(min(math.dist(fight, home) for home in later_group), 30)

    def test_only_trial_fields_change(self):
        rows, units = self.replay(APPLY)
        self.assertEqual(units, self.units)
        self.assertEqual(rows.keys(), self.rows.keys())
        for key, before in self.rows.items():
            with self.subTest(row=key):
                after = rows[key]
                fields = set()
                if key in POINTS:
                    ref = POINTS[key]
                    want = point(self.rows[ref]) if len(ref) == 2 else ref
                    self.assertLess(math.dist(point(after), want), 0.001)
                    fields.update('xyz')
                if key in WALK_RESTS:
                    fields.add('flags')
                    self.assertEqual(after['flags'], before['flags'] | 64)
                if key in LEDGES:
                    fields.add('ledge')
                if key == (2, 34):
                    fields.add('rest_mana_pct')
                if key in POINTS or key == (2, 34):
                    fields.add('comment')
                self.assertEqual({k: v for k, v in after.items() if k not in fields},
                                 {k: v for k, v in before.items() if k not in fields})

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
                edited[2, 34] = dict(rows[2, 34], radius=9)
                self.assertEqual(self.replay(script, edited, units), (edited, units))
                children = [dict(unit) for unit in units]
                next(unit for unit in children if (unit['leg'], unit['seq']) == (2, 34))['x'] += 0.25
                self.assertEqual(self.replay(script, rows, children), (rows, children))


if __name__ == '__main__':
    unittest.main()
