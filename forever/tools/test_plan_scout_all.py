#!/usr/bin/env python3
"""Tests for the offline report and its known findings."""
import contextlib
import csv
from collections import Counter
import io
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import plan_scout_all as A  # noqa: E402


class ShippedScoutLedgerTests(unittest.TestCase):
    def test_shapers_terrace_entrance_findings_use_current_steps(self):
        data = Path(A.S.DATA)
        checks, known, _ = A.read_known(data / 'scout-known.tsv')
        plan, map_id, steps, units = A.S.load_plan_migrations('the_shapers_terrace')
        spawns = A.S.read_spawns_tsv(data, map_id)
        paths = A.S.read_paths_tsv(data, map_id)
        formations = A.S.read_formations_tsv(data, map_id)
        thresholds = dict(A.S.DEFAULTS, assist_radius=A.S.read_conf_assist_radius(''))
        findings, _ = A.S.scout(plan, map_id, steps, units, spawns, paths, formations, thresholds)
        actual = Counter(A.finding_key(f) for f in findings if f.leg == 0 and f.check in checks and f.severity == 'hit')
        self.assertEqual(Counter({key: count for key, count in known.items() if key[:2] == (plan, 0)}), actual)


class ScoutAllTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.data = Path(temp.name)
        self.out = self.data / 'out'
        self.known = self.data / 'scout-known.tsv'
        self.report = self.out / 'scout-all.tsv'
        self.plans = {'dungeon': ('fixture.sql', 1), 'raid': ('fixture.sql', 2), 'missing': ('fixture.sql', 3)}
        self.rows = {name: ({(0, 1): dict(kind='move', x=0, y=0, z=0)}, []) for name in self.plans}
        (self.data / 'reference').mkdir()
        (self.data / 'reference' / 'raid.json').write_text('{"group": "raid", "map": 2}', encoding='utf-8')
        for map_id in (1, 2):
            (self.data / f'spawns-map{map_id}.tsv').write_text('42\t7\t0\t0\t0\t0\tcreature\t0\n', encoding='utf-8')
        for mock in (patch.object(A.S, 'DATA', self.data), patch.object(A.T, 'shipped', return_value=self.plans),
                     patch.object(A.S, 'load_plan_migrations', side_effect=self.load_plan)):
            mock.start()
            self.addCleanup(mock.stop)

    def load_plan(self, name):
        return name, self.plans[name][1], *self.rows[name]

    def run_all(self, *args):
        stdout = io.StringIO()
        stderr = io.StringIO()
        with contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr):
            code = A.main(['--out', str(self.out), *args])
        return code, stdout.getvalue(), stderr.getvalue()

    def read_findings(self):
        with self.report.open(encoding='utf-8', newline='') as file:
            return list(csv.DictReader(file, delimiter='\t'))

    def seed_known(self):
        self.assertEqual(self.run_all('--write-known', '--accept-new')[0], 0)

    def test_new_before_gone(self):
        self.seed_known()
        steps, _ = self.rows['dungeon']
        del steps[(0, 1)]
        steps[(0, 2)] = dict(kind='rest', x=11, y=0, z=0)
        code, output, _ = self.run_all()
        self.assertEqual(code, 1)
        self.assertIn('NEW\tdungeon\t0\t2\tC3\tspawn:42\t1', output)
        self.assertIn('GONE\tdungeon\t0\t1\tC2\tspawn:42\t1', output)
        self.assertLess(output.index('NEW'), output.index('GONE'))

    def test_gone_only_succeeds_and_suggests_refresh(self):
        self.seed_known()
        self.rows['dungeon'][0][(0, 1)]['x'] = 100
        code, output, _ = self.run_all()
        self.assertEqual(code, 0)
        self.assertIn('GONE\tdungeon\t0\t1\tC2\tspawn:42\t1', output)
        self.assertIn('--write-known', output)

    def test_inserted_row_moves_known_hit(self):
        self.seed_known()
        steps, _ = self.rows['dungeon']
        steps[0, 2] = steps[0, 1]
        steps[0, 1] = dict(kind='move', x=100, y=0, z=0)
        code, output, _ = self.run_all()
        self.assertEqual(code, 0)
        self.assertIn('MOVED\tdungeon\t0\t1 -> 2\tC2\tspawn:42\t1', output)
        self.assertNotIn('NEW\t', output)
        self.assertNotIn('GONE\t', output)

    def test_inserted_row_with_new_fault(self):
        self.seed_known()
        steps, _ = self.rows['dungeon']
        steps[0, 2] = steps[0, 1]
        steps[0, 1] = dict(kind='rest', x=11, y=0, z=0)
        code, output, _ = self.run_all()
        self.assertEqual(code, 1)
        self.assertIn('NEW\tdungeon\t0\t1\tC3\tspawn:42\t1', output)
        self.assertIn('MOVED\tdungeon\t0\t1 -> 2\tC2\tspawn:42\t1', output)
        self.assertEqual(output.count('NEW\t'), 1)
        self.assertNotIn('GONE\t', output)

    def test_two_hits_of_same_spawn_move_in_sequence_order(self):
        steps, _ = self.rows['dungeon']
        steps[0, 10] = dict(kind='move', x=2, y=0, z=0)
        steps[0, 1]['x'] = 5
        self.seed_known()
        steps[0, 11] = steps.pop((0, 10))
        steps[0, 2] = steps.pop((0, 1))
        code, output, _ = self.run_all()
        self.assertEqual(code, 0)
        self.assertIn('MOVED\tdungeon\t0\t1 -> 2\tC2\tspawn:42\t1', output)
        self.assertIn('MOVED\tdungeon\t0\t10 -> 11\tC2\tspawn:42\t1', output)
        self.assertNotIn('WORSE\t', output)

    def test_hits_without_identity_move_in_row_order_only_with_equal_counts(self):
        steps, _ = self.rows['dungeon']
        steps[0, 1]['x'] = 5
        steps[0, 10] = dict(kind='move', x=2, y=0, z=0)
        scout = A.S.scout

        def scout_without_identity(*args):
            findings, meta = scout(*args)
            return [finding._replace(spawns='', units='') for finding in findings], meta

        with patch.object(A.S, 'scout', side_effect=scout_without_identity):
            self.seed_known()
            steps[0, 11] = steps.pop((0, 10))
            steps[0, 2] = steps.pop((0, 1))
            code, output, _ = self.run_all('--plan', 'dungeon')
            self.assertEqual(code, 0)
            self.assertIn('MOVED\tdungeon\t0\t1 -> 2\tC2\t-\t1', output)
            self.assertIn('MOVED\tdungeon\t0\t10 -> 11\tC2\t-\t1', output)
            self.assertNotIn('NEW\t', output)
            self.assertNotIn('GONE\t', output)
            steps[0, 3] = steps[0, 2]
            code, output, _ = self.run_all('--plan', 'dungeon')
        self.assertEqual(code, 1)
        self.assertNotIn('MOVED\t', output)
        for seq in (2, 3, 11):
            self.assertIn(f'NEW\tdungeon\t0\t{seq}\tC2\t-\t1', output)
        for seq in (1, 10):
            self.assertIn(f'GONE\tdungeon\t0\t{seq}\tC2\t-\t1', output)

    def test_smaller_distance_is_worse_at_two_yards_for_exact_and_moved_hits(self):
        steps, _ = self.rows['dungeon']
        steps[0, 1]['x'] = 5.01
        self.seed_known()
        for distance in (7.01, 3.02):
            with self.subTest(distance=distance):
                steps[0, 1]['x'] = distance
                code, output, _ = self.run_all()
                self.assertEqual(code, 0)
                self.assertNotIn('WORSE\t', output)
        steps[0, 1]['x'] = 3.01
        code, output, _ = self.run_all()
        self.assertEqual(code, 1)
        self.assertIn('WORSE\tdungeon\t0\t1\tC2\tspawn:42\t1\t5.01 -> 3.01', output)
        steps[0, 2] = steps.pop((0, 1))
        code, output, _ = self.run_all()
        self.assertEqual(code, 1)
        self.assertIn('WORSE\tdungeon\t0\t2\tC2\tspawn:42\t1\t5.01 -> 3.01', output)
        self.assertIn('MOVED\tdungeon\t0\t1 -> 2\tC2\tspawn:42\t1', output)

    def test_larger_distance_is_worse_for_missing_spawn_range_and_wander(self):
        scout = A.S.scout
        distance = 32.02

        def scout_with_growing_distances(*args):
            findings, meta = scout(*args)
            first = findings[0]
            hits = [first._replace(check=check, value_yd=distance) for check in ('C1', 'C8', 'C10')]
            hits.append(first._replace(seq=2, check='C1', value_yd='', spawns='', detail='entry 15 missing'))
            return hits, meta

        with patch.object(A.S, 'scout', side_effect=scout_with_growing_distances):
            self.seed_known()
            self.assertIn('dungeon\t0\t2\tC1\tentry:15\t1\t\n', self.known.read_text(encoding='utf-8'))
            for distance in (30.02, 34.01):
                with self.subTest(distance=distance):
                    code, output, _ = self.run_all('--plan', 'dungeon')
                    self.assertEqual(code, 0)
                    self.assertNotIn('WORSE\t', output)
            distance = 34.02
            code, output, _ = self.run_all('--plan', 'dungeon')
        self.assertEqual(code, 1)
        for check in ('C1', 'C8', 'C10'):
            self.assertIn(f'WORSE\tdungeon\t0\t1\t{check}\tspawn:42\t1\t32.02 -> 34.02', output)

    def test_old_known_file_explains_missing_distances(self):
        self.known.write_text('# checks\tC2\nplan\tleg\tseq\tcheck\tspawn_or_entry\tcount\n'
                              'dungeon\t0\t1\tC2\tspawn:42\t1\n', encoding='utf-8')
        code, output, _ = self.run_all('--plan', 'dungeon')
        self.assertEqual(code, 0)
        self.assertNotIn('WORSE\t', output)
        self.assertEqual(output.count('no value_yd column'), 1)
        self.run_all('--plan', 'dungeon', '--write-known')
        self.assertIn('dungeon\t0\t1\tC2\tspawn:42\t1\t0.00\n', self.known.read_text(encoding='utf-8'))

    def test_missing_distance_is_reported_for_exact_and_moved_hits(self):
        self.seed_known()
        scout = A.S.scout

        def scout_without_distance(*args):
            findings, meta = scout(*args)
            return [finding._replace(value_yd='') for finding in findings], meta

        with patch.object(A.S, 'scout', side_effect=scout_without_distance):
            code, output, _ = self.run_all('--plan', 'dungeon')
            self.assertEqual(code, 1)
            self.assertIn('NO DISTANCE\tdungeon\t0\t1\tC2\tspawn:42\n', output)
            steps, _ = self.rows['dungeon']
            steps[0, 2] = steps.pop((0, 1))
            code, output, _ = self.run_all('--plan', 'dungeon', '--write-known', '--accept-new')
        self.assertEqual(code, 1)
        self.assertIn('NO DISTANCE\tdungeon\t0\t2\tC2\tspawn:42\n', output)
        self.assertIn('dungeon\t0\t2\tC2\tspawn:42\t1\t0.00\n', self.known.read_text(encoding='utf-8'))

    def test_three_small_distance_regressions_are_reported_after_refreshes(self):
        steps, _ = self.rows['dungeon']
        steps[0, 1]['x'] = 5
        scout = A.S.scout

        def scout_with_range_check(*args):
            findings, meta = scout(*args)
            return findings + [finding._replace(check='C8', value_yd=20 - finding.value_yd)
                               for finding in findings], meta

        with patch.object(A.S, 'scout', side_effect=scout_with_range_check):
            self.seed_known()
            baseline = self.known.read_bytes()
            args = ('--plan', 'dungeon', '--write-known')
            for distance, expected_code in ((4.2, 0), (3.4, 0), (2.6, 1)):
                steps[0, 1]['x'] = distance
                code, output, _ = self.run_all(*args)
                self.assertEqual(code, expected_code)
            self.assertIn('WORSE\tdungeon\t0\t1\tC2\tspawn:42\t1\t5.00 -> 2.60', output)
            self.assertIn('WORSE\tdungeon\t0\t1\tC8\tspawn:42\t1\t15.00 -> 17.40', output)
            self.assertEqual(self.known.read_bytes(), baseline)
            self.assertEqual(self.run_all(*args, '--accept-new')[0], 0)
        baseline = self.known.read_text(encoding='utf-8')
        self.assertIn('dungeon\t0\t1\tC2\tspawn:42\t1\t2.60\n', baseline)
        self.assertIn('dungeon\t0\t1\tC8\tspawn:42\t1\t17.40\n', baseline)

    def test_write_refuses_new_and_worse_until_accepted(self):
        steps, _ = self.rows['dungeon']
        for seq, distance in ((1, 5), (2, 4), (3, 6)):
            steps[0, seq] = dict(kind='move', x=distance, y=0, z=0)
        self.seed_known()
        steps[0, 1] = dict(kind='rest', x=11, y=0, z=0)
        del steps[0, 2]
        steps[0, 3]['x'] = 7
        steps[0, 4] = dict(kind='move', x=3, y=0, z=0)
        code, output, _ = self.run_all('--write-known')
        self.assertEqual(code, 1)
        new = 'NEW\tdungeon\t0\t1\tC3\tspawn:42\t1'
        worse = 'WORSE\tdungeon\t0\t4\tC2\tspawn:42\t1\t5.00 -> 3.00'
        self.assertIn(new, output)
        self.assertIn(worse, output)
        self.assertIn('Did not accept 2', output)
        baseline = self.known.read_text(encoding='utf-8')
        self.assertNotIn('dungeon\t0\t1\t', baseline)
        self.assertNotIn('dungeon\t0\t2\t', baseline)
        self.assertIn('dungeon\t0\t3\tC2\tspawn:42\t1\t7.00\n', baseline)
        self.assertIn('dungeon\t0\t4\tC2\tspawn:42\t1\t5.00\n', baseline)
        code, output, _ = self.run_all('--write-known', '--accept-new')
        self.assertEqual(code, 0)
        self.assertIn(new, output)
        self.assertIn(worse, output)
        self.assertNotIn('MOVED\t', output)
        baseline = self.known.read_text(encoding='utf-8')
        self.assertIn('dungeon\t0\t1\tC3\tspawn:42\t1\t11.00\n', baseline)
        self.assertIn('dungeon\t0\t4\tC2\tspawn:42\t1\t3.00\n', baseline)
        self.assertEqual(self.run_all()[0], 0)

    def test_equal_findings_keep_counts_and_use_the_missing_entry(self):
        steps, units = self.rows['dungeon']
        steps[(0, 2)] = dict(kind='pull', x=100, y=0, z=0, entry=15, flags=A.S.FLAG_STAND_PULL)
        for index, entry in enumerate((15, 15, 16)):
            units.append(dict(leg=0, seq=2, idx=index, entry=entry, x=100, y=0, z=0, role='pack'))
        units[1]['x'] = 102
        self.seed_known()
        baseline = self.known.read_text(encoding='utf-8')
        self.assertIn('dungeon\t0\t2\tC8\tentry:15\t2\t102.00\n', baseline)
        self.assertIn('dungeon\t0\t2\tC8\tentry:16\t1\t100.00\n', baseline)
        code, output, _ = self.run_all()
        self.assertEqual(code, 0)
        self.assertNotIn('NEW\t', output)
        self.assertNotIn('GONE\t', output)
        units.pop(0)
        code, output, _ = self.run_all()
        self.assertEqual(code, 0)
        self.assertIn('GONE\tdungeon\t0\t2\tC8\tentry:15\t1', output)

    def test_missing_spawn_list_keeps_the_plan_visible_and_preserves_known_hits(self):
        self.rows['dungeon'][0][0, 2] = dict(kind='move', x=2, y=0, z=0)
        self.seed_known()
        known = self.known.read_bytes()
        (self.data / 'spawns-map1.tsv').unlink()
        code, output, times = self.run_all('--times')
        self.assertEqual(code, 1)
        self.assertEqual([line for line in output.splitlines() if line.startswith('NOT CHECKED')],
                         ['NOT CHECKED\tdungeon\t2'])
        self.assertIn('dungeon\t2\t', output)
        self.assertEqual(output.count('not checked: no spawn list'), 2)
        self.assertNotIn('GONE\t', output)
        self.assertRegex(times, r'missing\t\d+\.\d+s')
        self.assertEqual(self.run_all('--plan', 'missing')[0], 0)
        self.assertEqual(self.run_all('--write-known', '--accept-new')[0], 1)
        self.assertEqual(self.known.read_bytes(), known)

    def test_raid_dungeon_and_repeated_plan_filters(self):
        self.seed_known()
        code, output, _ = self.run_all('--raids')
        self.assertEqual(code, 0)
        self.assertNotIn('GONE\t', output)
        self.assertEqual([row['plan'] for row in self.read_findings()], ['raid'])
        self.assertNotIn('missing\t', output)
        self.run_all('--dungeons')
        self.assertEqual([row['plan'] for row in self.read_findings()], ['dungeon'])
        self.run_all('--plan', 'raid', '--plan', 'dungeon', '--plan', 'raid')
        self.assertEqual([row['plan'] for row in self.read_findings()], ['dungeon', 'raid'])
        self.run_all('--plan', 'raid', '--write-known')
        self.assertIn('dungeon\t0\t1\tC2\tspawn:42\t1', self.known.read_text(encoding='utf-8'))

    def test_new_check_is_listed_and_warn_is_counted_only(self):
        self.seed_known()
        known = self.known.read_bytes()
        scout = A.S.scout

        def scout_with_new_check(*args):
            findings, meta = scout(*args)
            hit = findings[0]._replace(check='C-test')
            return findings + [hit, hit._replace(severity='warn')], meta

        with patch.object(A.S, 'scout', side_effect=scout_with_new_check):
            code, output, _ = self.run_all('--plan', 'dungeon')
        self.assertEqual(code, 0)
        self.assertIn('new check, not compared\tdungeon\t0\t1\tC-test\tspawn:42\t1', output)
        header, table_row = output.splitlines()[-2:]
        self.assertEqual(dict(zip(header.split('\t'), table_row.split('\t')))['C-test hit/warn'], '1/1')
        self.assertEqual([row['severity'] for row in self.read_findings()], ['hit', 'warn', 'hit'])
        self.assertEqual(self.known.read_bytes(), known)
        with patch.object(A.S, 'scout', side_effect=scout_with_new_check):
            self.run_all('--plan', 'dungeon', '--write-known')
            code, output, _ = self.run_all('--plan', 'dungeon')
            self.assertEqual(code, 0)
            self.assertIn('new check, not compared\t', output)
            self.assertNotIn('GONE\t', output)
            code, output, _ = self.run_all('--write-known')
            self.assertEqual(code, 1)
            self.assertIn('Did not accept 2', output)
            self.assertNotIn('\tC-test\tspawn:', self.known.read_text(encoding='utf-8'))
            self.seed_known()
            self.assertEqual(self.run_all()[0], 0)

    def test_output_and_baseline_are_stable(self):
        self.rows['raid'][0][(0, 2)] = dict(kind='pull', x=100, y=0, z=0, entry=10)
        self.rows['raid'][0][(0, 3)] = self.rows['raid'][0][(0, 2)]
        self.seed_known()
        baseline = self.known.read_bytes()
        self.run_all('--write-known')
        self.assertEqual(self.known.read_bytes(), baseline)
        first = self.run_all()
        report = self.report.read_bytes()
        self.assertEqual(self.run_all(), first)
        self.assertEqual(self.report.read_bytes(), report)
        self.assertEqual([(row['plan'], row['seq']) for row in self.read_findings()],
                         [('dungeon', '1'), ('raid', '1'), ('raid', '2'), ('raid', '3')])


if __name__ == '__main__':
    unittest.main()
