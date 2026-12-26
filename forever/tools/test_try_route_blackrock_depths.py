#!/usr/bin/env python3
"""Replay the Blackrock Depths trial and its undo offline."""

from pathlib import Path
import math
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plan_pull_reach as reach  # noqa: E402
import plan_rest_points as rest  # noqa: E402
import plan_runners as runners  # noqa: E402
import plan_scout as scout  # noqa: E402
from test_plan_rows_forever import apply_migration, final_plan  # noqa: E402

PLAN = 'blackrock_depths'
TRIAL = Path(scout.DATA) / 'tries' / 'route-blackrock_depths.sql'
UNDO = TRIAL.with_name('route-blackrock_depths-undo.sql')
REST = (1, 188)
PULLS = {(3, 77): (3, 78), (3, 78): (3, 80)}
RUNNERS = {('entry', entry) for entry in (8896, 8914, 8913, 8894, 8897)}


def unit_key(unit):
    return unit['leg'], unit['seq'], unit['idx']


class BlackrockDepthsTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, cls.map_id, steps, units = scout.load_plan_migrations(PLAN)
        cls.before = steps, sorted(units, key=unit_key)
        cls.spawns = scout.read_spawns_tsv(scout.DATA, cls.map_id)
        cls.paths = scout.read_paths_tsv(scout.DATA, cls.map_id)
        cls.formations = scout.read_formations_tsv(scout.DATA, cls.map_id)

    def replay(self, path, state=None, plan=PLAN):
        self.assertTrue(path.is_file(), f'missing trial SQL: {path.name}')
        steps, units = self.before if state is None else state
        rows, children = apply_migration(steps, units, path.read_text(encoding='utf-8'), plan, source=path.name)
        return rows, sorted(children, key=unit_key)

    def test_only_rest_and_two_stands_change_the_route(self):
        rows, units = self.replay(TRIAL)
        old_rows, old_units = self.before

        def moved(leg, seq):
            return seq + int(leg == 3 and seq >= 77) + int(leg == 3 and seq >= 78)

        expected = {(leg, moved(leg, seq)): dict(row, seq=moved(leg, seq)) for (leg, seq), row in old_rows.items()}
        expected[REST].update(kind='rest', flags=1048576 | 64, comment=rows[REST]['comment'])
        for pull in PULLS.values():
            leg = pull[0]
            stand = leg, pull[1] - 1
            expected[pull]['flags'] = scout.FLAG_STAND_PULL
            self.assertEqual(rows[stand]['kind'], 'move')
            self.assertEqual(rows[stand]['flags'], 64)
            expected[stand] = rows[stand]
        self.assertEqual(rows, expected)
        self.assertEqual(units, sorted((dict(u, seq=moved(u['leg'], u['seq'])) for u in old_units), key=unit_key))

    def test_stands_have_a_target_in_range_and_remove_both_runner_hits(self):
        after = self.replay(TRIAL)
        reach_rows = reach.pull_reach(PLAN, *after, self.spawns, self.paths, self.formations,
                                      scout.read_movement_tsv(''))
        verdicts = {(row['leg'], row['seq']): row['verdict'] for row in reach_rows}
        before_hits, after_hits = [
            {(r['leg'], r['seq']) for r in runners.runner_findings(
                PLAN, *state, self.spawns, self.formations, scout.DEFAULTS['faction'], RUNNERS, set())
             if r['severity'] == 'hit'} for state in (self.before, after)
        ]
        self.assertTrue(PULLS.keys() <= before_hits)
        for pull in PULLS.values():
            self.assertEqual(verdicts[pull], 'ok')
            self.assertNotIn(pull, after_hits)

    def test_first_stand_is_on_the_approach_and_clear_of_the_next_pack(self):
        rows, units = self.replay(TRIAL)
        old = self.before[0]
        start, end = (scout._spawn_xyz(old[3, seq]) for seq in (76, 77))
        stand = scout._spawn_xyz(rows[3, 77])
        self.assertEqual(stand, tuple(round(a + 0.3 * (b - a), 3) for a, b in zip(start, end)))
        for seq, limit in ((78, 24), (80, 40)):
            points = [scout._spawn_xyz(u) for u in units if (u['leg'], u['seq']) == (3, seq)]
            self.assertGreater(min(math.dist(stand, point) for point in points), limit)
        self.assertEqual(scout._spawn_xyz(rows[3, 79]), end)

    def test_rest_uses_the_played_path_above_the_descent(self):
        after = self.replay(TRIAL)
        row, = (row for row in rest.rest_rows(PLAN, *after, self.spawns, self.formations)
                if (row['leg'], row['seq']) == REST)
        self.assertEqual(row['walks_already'], 1)
        self.assertEqual(row['verdict'], 'good')
        self.assertEqual(after[0][1, 190], self.before[0][1, 190])

    def test_repeat_apply_and_undo(self):
        after = self.replay(TRIAL)
        self.assertNotEqual(after, self.before)
        self.assertEqual(self.replay(TRIAL, after), after)
        self.assertEqual(self.replay(UNDO, after), self.before)
        self.assertEqual(self.replay(UNDO), self.before)

    def test_edited_step_and_unit_block_both_scripts(self):
        after = self.replay(TRIAL)
        for script, state in ((TRIAL, self.before), (UNDO, after)):
            for edit_unit in (False, True):
                with self.subTest(script=script.name, unit=edit_unit):
                    rows = {key: dict(row) for key, row in state[0].items()}
                    units = [dict(unit) for unit in state[1]]
                    row = next(u for u in units if unit_key(u)[:2] == (3, 74)) if edit_unit else rows[REST]
                    row['comment'] += ' edited'
                    self.assertEqual(self.replay(script, (rows, units)), (rows, units))

    def test_other_plan_is_unchanged(self):
        plan = 'razorfen_downs'
        rows, units = final_plan(plan)
        original = rows, sorted(units, key=unit_key)
        for script in (TRIAL, UNDO):
            with self.subTest(script=script.name):
                self.assertEqual(self.replay(script, original, plan), original)


if __name__ == '__main__':
    unittest.main()
