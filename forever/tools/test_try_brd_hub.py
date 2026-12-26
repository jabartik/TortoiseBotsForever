#!/usr/bin/env python3
"""Replay the Blackrock Depths hub rest and its undo offline."""

from collections import Counter
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))

import plan_blind_stands as blind
import plan_clearance as clearance
import plan_pull_reach as reach
import plan_rest_points as rests
import plan_runners as runners
import plan_scout as scout
from plan_scout_all import finding_key
from test_plan_rows_forever import apply_migration


PLAN = 'blackrock_depths'
TRIES = Path(scout.DATA) / 'tries'
APPLY = TRIES / 'brd-hub.sql'
UNDO = TRIES / 'brd-hub-undo.sql'
REST = (1, 121)


def unit_key(unit):
    return unit['leg'], unit['seq'], unit['idx']


def trial_seq(leg, seq):
    return seq + int(leg == REST[0] and seq >= REST[1])


class BlackrockDepthsHubTrial(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, cls.map_id, steps, units = scout.load_plan_migrations(PLAN)
        cls.before = steps, sorted(units, key=unit_key)
        cls.spawns = scout.read_spawns_tsv(scout.DATA, cls.map_id)
        cls.paths = scout.read_paths_tsv(scout.DATA, cls.map_id)
        cls.formations = scout.read_formations_tsv(scout.DATA, cls.map_id)

    def replay(self, path, state=None):
        self.assertTrue(path.is_file(), f'missing trial SQL: {path.name}')
        steps, units = self.before if state is None else state
        rows, children = apply_migration(steps, units, path.read_text(encoding='utf-8'), PLAN, source=path.name)
        return rows, sorted(children, key=unit_key)

    def test_one_full_rest_and_each_unit_keeps_its_pull(self):
        rows, units = self.replay(APPLY)
        old_rows, old_units = self.before
        self.assertEqual(self.map_id, 230)
        expected = {(leg, trial_seq(leg, seq)): dict(row, seq=trial_seq(leg, seq))
                    for (leg, seq), row in old_rows.items()}
        self.assertEqual({key: row for key, row in rows.items() if key != REST}, expected)
        rest = rows[REST]
        self.assertEqual((rest['kind'], rest['flags'], scout._spawn_xyz(rest)), ('rest', 1048576, (0, 0, 0)))
        self.assertEqual(rest['entries'], '')
        self.assertEqual(units, sorted((dict(u, seq=trial_seq(u['leg'], u['seq'])) for u in old_units), key=unit_key))
        self.assertEqual(len(set(map(unit_key, units))), len(units))
        self.assertTrue(all(unit_key(u)[:2] in rows for u in units))
        self.assertEqual(sorted(rows)[194:204], [(1, seq) for seq in range(118, 128)])
        self.assertEqual(rows[1, 122]['entries'], '8909,8892,8891')

    def test_repeat_apply_and_exact_undo(self):
        after = self.replay(APPLY)
        self.assertNotEqual(after, self.before)
        self.assertEqual(self.replay(APPLY, after), after)
        self.assertEqual(self.replay(UNDO, after), self.before)
        self.assertEqual(self.replay(UNDO, self.before), self.before)
        self.assertEqual(self.replay(UNDO, self.replay(UNDO, after)), self.before)

    def test_guard_covers_only_leg_one_steps_and_units(self):
        after = self.replay(APPLY)
        for path, state in ((APPLY, self.before), (UNDO, after)):
            for leg in (0, 1):
                for table in ('step', 'unit'):
                    with self.subTest(path=path.name, leg=leg, table=table):
                        steps = {key: dict(row) for key, row in state[0].items()}
                        units = [dict(unit) for unit in state[1]]
                        row = steps[leg, 0] if table == 'step' else next(u for u in units if u['leg'] == leg)
                        row['comment'] += ' edited'
                        changed = self.replay(path, (steps, units))
                        if leg == 1:
                            self.assertEqual(changed, (steps, units))
                        else:
                            self.assertNotEqual(changed, (steps, units))
                            self.assertEqual(changed[0][0, 0], steps[0, 0])
                            self.assertEqual([u for u in changed[1] if u['leg'] == 0],
                                             [u for u in units if u['leg'] == 0])

    def test_offline_reports_find_no_new_hit(self):
        after = self.replay(APPLY)
        before_reports = self.offline_findings(*self.before, trial_seq)
        after_reports = self.offline_findings(*after, lambda _, seq: seq)
        for name, before, after_report in zip(('scout', 'runners', 'reach', 'stands', 'clearance'),
                                             before_reports, after_reports):
            with self.subTest(report=name):
                self.assertEqual(after_report, before)
        rest, = (r for r in rests.rest_rows(PLAN, *after, self.spawns, self.formations)
                 if (r['leg'], r['seq']) == REST)
        self.assertEqual(rest['verdict'], 'no-point')

    def offline_findings(self, rows, units, seq_of):
        thresholds = dict(scout.DEFAULTS, assist_radius=scout.read_conf_assist_radius(''), c4=True)
        findings, _ = scout.scout(PLAN, self.map_id, rows, units, self.spawns, self.paths, self.formations, thresholds)
        scout_hits = Counter((name, leg, seq_of(leg, seq), check, identity, f.value_yd)
                             for f in findings if f.severity == 'hit'
                             for name, leg, seq, check, identity in (finding_key(f),))
        runner_data = runners.read_runners(Path(scout.DATA))
        runner_hits = Counter((r['leg'], seq_of(r['leg'], r['seq']), r['group_spawn'], r['distance_yd'])
                              for r in runners.runner_findings(
                                  PLAN, rows, units, self.spawns, self.formations, scout.DEFAULTS['faction'], *runner_data)
                              if r['severity'] == 'hit' and not r['floor'])
        pull_reach = {(r['leg'], seq_of(r['leg'], r['seq'])): (r['verdict'], r['home_yd'], r['spawns'])
                      for r in reach.pull_reach(PLAN, rows, units, self.spawns, self.paths, self.formations,
                                                scout.read_movement_tsv(''))}
        blind_stands = Counter()
        for line in blind.plan_lines(PLAN, rows, units, self.spawns, self.formations, reach.SHOT_YD):
            plan, key, detail = line.split('\t', 2)
            leg, seq = map(int, key.split('.'))
            blind_stands[plan, leg, seq_of(leg, seq), detail] += 1
        clearance_hits = Counter((f.leg, seq_of(f.leg, f.seq), f.what, f.kind, f.ident, f.yd)
                                 for f in clearance.clearance_findings(
                                     rows, units, self.map_id, scope=clearance.scope_rows(1),
                                     **clearance.MAP_OPTIONS[self.map_id])
                                 if f.level == 'error')
        return scout_hits, runner_hits, pull_reach, blind_stands, clearance_hits


if __name__ == '__main__':
    unittest.main()
