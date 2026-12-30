#!/usr/bin/env python3
"""Replay the murloc approach trial and its undo offline."""
from pathlib import Path
import math
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plan_pull_reach as reach  # noqa: E402
import plan_runners as runners  # noqa: E402
import plan_scout as scout  # noqa: E402
import test_plan_rows_forever as plan_rows  # noqa: E402
from test_plan_rows_forever import apply_migration  # noqa: E402


PLAN = 'blackfathom_deeps'
# The trial was written against the 25 December route; later plan edits must not change its replay.
FIXED_AS_OF = '2026_12_25_13_tortoisebots_plan_blackfathom_deeps_route_1225.sql'
APPLY = Path(scout.DATA) / 'tries' / f'route-{PLAN}.sql'
UNDO = APPLY.with_name(f'route-{PLAN}-undo.sql')
REORDER = {44: 46, 45: 44, 46: 48, 48: 49, 49: 45}
STANDS = {(2, 46), (2, 48)}
FIRST_STAND = (-459.2264, 7.2, -47.5647)
INTENDED_HIT = '20018744:'


def unit_key(unit):
    return unit['leg'], unit['seq'], unit['idx']


class BlackfathomDeepsTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, cls.map_id = plan_rows.shipped()[PLAN]
        rows, units = plan_rows.final_plan(PLAN, upto=FIXED_AS_OF)
        steps = {}
        for key, row in rows.items():
            row = dict(row)
            for column in ('leg', 'seq', 'entry', 'item', 'param', 'flags', 'timeout_s'):
                if column in row:
                    row[column] = scout.parse_int(row[column])
            for column in ('x', 'y', 'z', 'radius'):
                if column in row:
                    row[column] = scout.parse_float(row[column])
            steps[(int(key[0]), int(key[1]))] = row
        clean_units = []
        for unit in units:
            unit = dict(unit)
            for column in ('leg', 'seq', 'idx', 'entry'):
                unit[column] = scout.parse_int(unit[column])
            for column in ('x', 'y', 'z'):
                unit[column] = scout.parse_float(unit[column])
            clean_units.append(unit)
        cls.before = steps, sorted(clean_units, key=unit_key)
        cls.spawns = scout.read_spawns_tsv(scout.DATA, cls.map_id)
        cls.paths = scout.read_paths_tsv(scout.DATA, cls.map_id)
        cls.formations = scout.read_formations_tsv(scout.DATA, cls.map_id)

    def replay(self, script, state):
        self.assertTrue(script.is_file(), f'missing trial SQL: {script.name}')
        steps, units = apply_migration(*state, script.read_text(encoding='utf-8'), PLAN, source=script.name)
        return steps, sorted(units, key=unit_key)

    def test_reorders_only_the_approach_and_keeps_the_original_targets(self):
        steps, units = self.before
        expected_steps = {}
        for (leg, seq), row in steps.items():
            key = leg, REORDER.get(seq, seq) if leg == 2 else seq
            expected_steps[key] = dict(row, seq=key[1])
            if key in STANDS:
                expected_steps[key]['flags'] |= scout.FLAG_STAND_PULL
        expected_steps[2, 45].update(zip(('x', 'y', 'z'), FIRST_STAND))
        expected_units = [dict(unit, seq=REORDER.get(unit['seq'], unit['seq'])) if unit['leg'] == 2
                          else unit for unit in units]
        self.assertEqual(self.replay(APPLY, self.before), (expected_steps, sorted(expected_units, key=unit_key)))

    def test_stands_use_the_walked_route_and_leave_room_to_shoot(self):
        steps, _ = self.before
        start, end = (scout._spawn_xyz(steps[2, seq]) for seq in (50, 51))
        self.assertLess(math.dist(FIRST_STAND, tuple(a + (b - a) / 10 for a, b in zip(start, end))), 0.001)
        after = self.replay(APPLY, self.before)
        thresholds = dict(scout.DEFAULTS, assist_radius=scout.read_conf_assist_radius(''))
        findings, _ = scout.scout(PLAN, self.map_id, *after, self.spawns, self.paths, self.formations, thresholds)
        hits = [finding for finding in findings if (finding.leg, finding.seq) in STANDS
                and finding.check in ('C3', 'C8') and finding.severity == 'hit']
        self.assertFalse([finding for finding in hits if not (
            finding.check == 'C3' and finding.seq == 48 and finding.spawns.startswith(INTENDED_HIT))])

    def test_two_stands_cut_runner_hits_and_keep_their_targets_in_reach(self):
        fleeing, overrides = runners.read_runners(Path(scout.DATA))

        def direct_hits(state):
            findings = runners.runner_findings(PLAN, *state, self.spawns, self.formations, scout.DEFAULTS['faction'],
                                               fleeing, overrides)
            return {(finding['step'], finding['group_step']) for finding in findings if finding['severity'] == 'hit'}

        self.assertEqual({edge for edge in direct_hits(self.before) if edge[1] == 271}, {(153, 271), (155, 271)})
        after = self.replay(APPLY, self.before)
        hits = direct_hits(after)
        self.assertFalse({edge for edge in hits if edge[1] == 271})
        self.assertNotIn((155, 157), hits)
        rows = reach.pull_reach(PLAN, *after, self.spawns, self.paths, self.formations, scout.read_movement_tsv(''))
        stands = [row for row in rows if (row['leg'], row['seq']) in STANDS]
        self.assertEqual(len(stands), 2)
        homes = {spawn['guid']: scout._spawn_xyz(spawn) for spawn in self.spawns}
        for row in stands:
            self.assertEqual((row['origin'], row['verdict']), ('stand', 'ok'))
            stand = scout._spawn_xyz(after[0][row['leg'], row['seq'] - 1])
            self.assertEqual(row['unmatched_units'], '')
            for target in row['spawns'].split(','):
                guid = int(target.split(':')[1])
                self.assertLessEqual(math.dist(stand, homes[guid]), reach.SHOT_YD, target)

    def test_second_apply_and_undo(self):
        after = self.replay(APPLY, self.before)
        self.assertEqual(self.replay(APPLY, after), after)
        self.assertEqual(self.replay(UNDO, after), self.before)
        self.assertEqual(self.replay(UNDO, self.before), self.before)

    def test_edited_step_or_unit_blocks_apply_and_undo(self):
        after = self.replay(APPLY, self.before)
        for script, (steps, units) in ((APPLY, self.before), (UNDO, after)):
            for edit_unit in (False, True):
                with self.subTest(script=script.name, unit=edit_unit):
                    changed_steps = {key: dict(row) for key, row in steps.items()}
                    changed_units = [dict(unit) for unit in units]
                    if edit_unit:
                        next(unit for unit in changed_units if unit_key(unit) == (2, 44, 0))['x'] += 0.25
                    else:
                        changed_steps[2, 49]['x'] += 0.25
                    edited = changed_steps, changed_units
                    self.assertEqual(self.replay(script, edited), edited)


if __name__ == '__main__':
    unittest.main()
