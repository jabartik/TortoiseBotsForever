#!/usr/bin/env python3
"""Tests for the offline report and its known findings."""
import contextlib
import csv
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

    def test_new_before_gone(self):
        self.run_all('--write-known')
        steps, _ = self.rows['dungeon']
        del steps[(0, 1)]
        steps[(0, 2)] = dict(kind='rest', x=11, y=0, z=0)
        code, output, _ = self.run_all()
        self.assertEqual(code, 1)
        self.assertIn('NEW\tdungeon\t0\t2\tC3\tspawn:42\t1', output)
        self.assertIn('GONE\tdungeon\t0\t1\tC2\tspawn:42\t1', output)
        self.assertLess(output.index('NEW'), output.index('GONE'))

    def test_gone_only_succeeds_and_suggests_refresh(self):
        self.run_all('--write-known')
        self.rows['dungeon'][0][(0, 1)]['x'] = 100
        code, output, _ = self.run_all()
        self.assertEqual(code, 0)
        self.assertIn('GONE\tdungeon\t0\t1\tC2\tspawn:42\t1', output)
        self.assertIn('--write-known', output)

    def test_equal_findings_keep_counts_and_use_the_missing_entry(self):
        steps, units = self.rows['dungeon']
        steps[(0, 2)] = dict(kind='pull', x=100, y=0, z=0, entry=15, flags=A.S.FLAG_STAND_PULL)
        for index, entry in enumerate((15, 15, 16)):
            units.append(dict(leg=0, seq=2, idx=index, entry=entry, x=100, y=0, z=0, role='pack'))
        self.run_all('--write-known')
        baseline = self.known.read_text(encoding='utf-8')
        self.assertIn('dungeon\t0\t2\tC8\tentry:15\t2\n', baseline)
        self.assertIn('dungeon\t0\t2\tC8\tentry:16\t1\n', baseline)
        code, output, _ = self.run_all()
        self.assertEqual(code, 0)
        self.assertNotIn('NEW\t', output)
        self.assertNotIn('GONE\t', output)
        units.pop(0)
        code, output, _ = self.run_all()
        self.assertEqual(code, 0)
        self.assertIn('GONE\tdungeon\t0\t2\tC8\tentry:15\t1', output)

    def test_missing_spawn_list_keeps_the_plan_visible_and_preserves_known_hits(self):
        self.run_all('--write-known')
        (self.data / 'spawns-map1.tsv').unlink()
        code, output, times = self.run_all('--times')
        self.assertEqual(code, 0)
        self.assertIn('dungeon\t1\t', output)
        self.assertEqual(output.count('not checked: no spawn list'), 2)
        self.assertNotIn('GONE\t', output)
        self.assertRegex(times, r'missing\t\d+\.\d+s')
        self.run_all('--write-known')
        self.assertIn('dungeon\t0\t1\tC2\tspawn:42\t1', self.known.read_text(encoding='utf-8'))

    def test_raid_dungeon_and_repeated_plan_filters(self):
        self.run_all('--write-known')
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
        self.run_all('--write-known')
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

    def test_output_and_baseline_are_stable(self):
        self.rows['raid'][0][(0, 2)] = dict(kind='pull', x=100, y=0, z=0, entry=10)
        self.rows['raid'][0][(0, 3)] = self.rows['raid'][0][(0, 2)]
        self.run_all('--write-known')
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
