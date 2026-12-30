#!/usr/bin/env python3
"""Tests for the offline plan reports."""
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import plan_raid_report as R  # noqa: E402
from plan_scout import Finding  # noqa: E402


def hit(step, check='C2', yd=5, spawns='42:7', kind='move', severity='hit', detail='', units=''):
    return Finding('fixture', 0, step * 10, step, kind, check, severity, yd, '', detail, units, spawns, 0)


class RaidReportTests(unittest.TestCase):
    def test_merges_neighbouring_steps_by_spawn_across_checks(self):
        findings = [hit(4, 'C3', 6), hit(3, 'C6', 8, '99:8,42:7', kind='pull'), hit(8),
                    hit(4, spawns='43:7'), hit(3, 'C1', '', '', detail='entry 7 missing: no spawn on map'),
                    hit(4, 'C1', '', '', detail='entry 7 missing: no spawn on map')]
        places = R.look_first(findings, [], {'7': 'Test creature'})
        self.assertEqual(len(places), 5)
        self.assertIn('Steps 3–4', places[0])
        self.assertIn('pull wakes a second group', places[0])
        self.assertIn('8.0 yd', places[0])
        self.assertIn('Test creature', places[0])
        self.assertEqual(sum('no such spawn' in line for line in places), 2)

    def test_orders_by_hit_before_boss_then_check_and_distance(self):
        findings = [hit(1, yd=30), hit(2, 'C6', 1, '90:8,50:7', severity='warn'),
                    hit(5, 'C6', 10, '90:8,51:7'), hit(6, 'C1', 6, '52:7'),
                    hit(7, yd=2, spawns='53:7'), hit(8, yd=1, spawns='54:7'), hit(9, yd=1, spawns='55:7')]
        places = R.look_first(findings, [2], {})
        self.assertEqual([line.split()[2] for line in places], ['1', '2', '5', '6', '8', '9', '7'])
        self.assertEqual(places, R.look_first(reversed(findings), [2], {}))

    def test_only_the_step_directly_before_each_boss_gets_priority(self):
        findings = [hit(1, 'C6', spawns='90:8,50:7'), hit(3, spawns='51:7'), hit(7, spawns='52:7')]
        places = R.look_first(findings, [4, 8], {})
        self.assertEqual([line.split()[2] for line in places], ['3', '7', '1'])

    def test_leg_counts_include_c11_info_and_exclude_warnings(self):
        steps = {(0, 10): dict(kind='pull'), (0, 20): dict(kind='boss')}
        findings = [hit(0, 'C11', severity='info', kind='pull'), hit(0, 'C3', severity='warn'), hit(1, 'C12')]
        with (patch.object(Path, 'is_file', return_value=True), patch.object(R.S, 'read_spawns_tsv', return_value=[1]),
              patch.object(R.S, 'read_paths_tsv'), patch.object(R.S, 'read_formations_tsv'),
              patch.object(R.S, 'scout', return_value=(findings, None)),
              patch.object(R.plan_rest_points, 'rest_rows', return_value=[]),
              patch.object(R.plan_pull_reach, 'pull_reach', return_value=[])):
            report = R.make_report('fixture', 1, steps, [], Path('.'), 10, {}, None)
        for line in ('| Check | Hits | Infos |', '| pull may miss a target without a fixed spawn | — | 1 |',
                     '| rest or stand is near a live group | 0 | 0 |', 'Boss proximity — 1 hit, 0 warnings'):
            with self.subTest(line=line):
                self.assertIn(line, report)

    def test_limit_applies_after_merging(self):
        findings = [hit(step, spawns=f'{step // 2}:7') for step in range(40)]
        places = R.look_first(findings, [], {})
        self.assertEqual(len(places), 15)
        self.assertIn('Steps 28–29', places[-1])

    def test_missing_spawn_list_and_walking_map_are_not_checked(self):
        with tempfile.TemporaryDirectory() as directory:
            data = Path(directory)
            steps = {(0, 1): dict(kind='move', x=0, y=0, z=0)}
            with (patch.object(R.S, 'DATA', data), patch.object(R.T, 'shipped', return_value={'fixture': ('', 1)}),
                  patch.object(R.S, 'load_plan_migrations', return_value=('fixture', 1, steps, []))):
                self.assertEqual(R.main(['--plan', 'fixture', '--out', directory]), 0)
            report = (data / 'fixture.md').read_text(encoding='utf-8')
        for line in ('no walking map', '| All checks | not checked (no spawn list) | not checked (no spawn list) |',
                     'Rest points — not checked', 'Pull reach — not checked',
                     'Boss proximity — not checked', 'New findings — not checked (no spawn list)'):
            self.assertIn(line, report)

    def test_onyxias_lair_end_to_end(self):
        with tempfile.TemporaryDirectory() as directory:
            self.assertEqual(R.main(['--plan', 'onyxias_lair', '--out', directory]), 0)
            path = Path(directory) / 'onyxias_lair.md'
            report = path.read_text(encoding='utf-8')
            self.assertEqual(list(Path(directory).iterdir()), [path])
            self.assertEqual(R.main(['--plan', 'onyxias_lair', '--out', directory]), 0)
            self.assertEqual(path.read_text(encoding='utf-8'), report)
        for line in ('Map 249', '40 players', '35 steps', '2 legs', '5 pulls', '1 boss', '## Look at these first',
                     'Step 30', '33.2 yd', 'Onyxian Warder', '## Leg 0', '## Leg 1', '| Known hits | 1 | — |',
                     'Rest points —', 'Pull reach —', 'Boss proximity — 0 hits, 1 warning'):
            self.assertIn(line, report)
        self.assertEqual(report.splitlines()[-1], 'New findings against scout-known.tsv — 0')


if __name__ == '__main__':
    unittest.main()
