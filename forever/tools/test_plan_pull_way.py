#!/usr/bin/env python3
"""Pull approach checks using the checker command and small plans."""
import contextlib
import csv
import io
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import plan_pull_way as W
import plan_scout as S
from test_plan_scout import spawn, step, unit


class PlanPullWay(unittest.TestCase):
    LOOP = 'full\t180\t0,0,0\t0,60,0\t60,60,0\t60,0,0'
    SHORT = 'full\t60\t0,0,0\t60,0,0'

    def setUp(self):
        directory = tempfile.TemporaryDirectory(dir=HERE)
        self.addCleanup(directory.cleanup)
        self.directory = Path(directory.name)
        self.checker = self.directory / 'checker'
        self.steps = {(0, 0): step('move', 0, 0), (0, 1): step('pull', 60, 0)}
        self.units = [unit(0, 1, 0, 101, 60, 0)]
        self.spawns = [spawn(1, 101, 60, 0, 0)]
        self.formations = []

    def later_group(self, seq, x, y, z=0):
        self.steps[0, seq] = step('boss' if seq == 3 else 'pull', x, y, z)
        self.units.append(unit(0, seq, 0, 100 + seq, x, y, z))
        self.spawns.append(spawn(seq, 100 + seq, x, y, z))

    def report(self, way, extra=()):
        self.checker.write_text(
            f'#!{sys.executable}\n'
            'import math, sys\n'
            'from pathlib import Path\n'
            'assert sys.argv[1] == "--ways" and Path(sys.argv[2]).is_dir()\n'
            f'way = {way!r}\n'
            'hops = sys.stdin.read()\n'
            'Path(sys.argv[2], "hops").write_text(hops)\n'
            'for hop in hops.splitlines():\n'
            '    mp, plan, start, end, *coords = hop.split()\n'
            '    a, b = coords[:3], coords[3:]\n'
            '    length = math.dist(list(map(float, a)), list(map(float, b)))\n'
            '    status, *points = (way.split("\\t") if way and end == "0:1"\n'
            '                       else ["full", str(length), ",".join(a), ",".join(b)])\n'
            '    print(status, mp, plan, start, end, *points, sep="\\t")\n',
            encoding='utf-8',
        )
        self.checker.chmod(0o755)
        tsv = self.directory / 'findings.tsv'
        with (patch.object(S, 'load_plan_migrations', return_value=('fixture', 1, self.steps, self.units)),
              patch.object(S, 'read_spawns_tsv', return_value=self.spawns),
              patch.object(S, 'read_formations_tsv', return_value=self.formations),
              contextlib.redirect_stdout(io.StringIO())):
            self.assertEqual(W.main(['--plan', 'fixture', '--mmaps', str(self.directory),
                                     '--checker', str(self.checker), '--tsv-out', str(tsv), *extra]), 0)
        with tsv.open(encoding='utf-8') as report:
            return list(csv.DictReader(report, delimiter='\t'))

    def approach(self, way):
        return [row for row in self.report(way) if (row['leg'], row['seq']) == ('0', '1')]

    def test_loop_reports_one_hit_per_later_group(self):
        self.later_group(2, 0, 53)
        self.later_group(3, 60, 53)
        self.spawns.append(spawn(4, 104, 3, 53, 0))
        self.units.append(unit(0, 2, 1, 104, 3, 53))
        first, second = sorted(self.approach(self.LOOP), key=lambda row: row['later_row'])
        self.assertEqual([(r['severity'], r['later_row'], r['members']) for r in (first, second)],
                         [('hit', '0:2', '102:2,104:4'), ('hit', '0:3', '103:3')])
        self.assertEqual(first['step'], '1')
        self.assertEqual(first['kind'], 'pull')
        self.assertEqual(first['point'], '0.00,53.00,0.00')
        self.assertEqual(float(first['distance_yd']), 0)
        self.assertEqual((float(first['way_yd']), float(first['straight_yd'])), (180, 60))

    def test_short_way_misses_the_group_on_the_loop(self):
        self.later_group(2, 0, 53)
        self.assertEqual(self.approach(self.SHORT), [])

    def test_single_group_on_a_short_way_warns(self):
        self.later_group(2, 30, 21)
        row, = self.approach(self.SHORT)
        self.assertEqual((row['severity'], row['later_row']), ('warn', '0:2'))
        self.assertEqual(float(row['distance_yd']), 21)

    def test_report_distinguishes_this_row_later_row_and_no_row(self):
        self.later_group(2, 20, 15)
        self.spawns.extend([spawn(3, 103, 55, 0, 0), spawn(4, 104, 35, -15, 0)])
        rows = {row['members']: row['later_row'] for row in self.approach(self.SHORT)}
        self.assertEqual(rows, {'102:2': '0:2', '103:3': 'this row', '104:4': 'none'})

    def test_near_boundaries_and_close_first_order(self):
        for guid, distance in enumerate((15, 11.9, 14.9, 12), start=2):
            self.spawns.append(spawn(guid, 100 + guid, 25, distance, 0))
        rows = self.approach(self.SHORT)
        self.assertEqual([(row['distance_yd'], row['near']) for row in rows],
                         [('11.90', 'close'), ('15.00', 'far'), ('14.90', 'middle'), ('12.00', 'middle')])

    def test_max_yd_keeps_the_limit_and_preserves_severity_and_no_way(self):
        self.spawns.extend([spawn(2, 102, 20, 12, 0), spawn(3, 103, 40, 14.9, 0)])
        self.steps[1, 0] = step('boss', 90, 0)
        rows = self.report(self.SHORT, ['--max-yd', '12'])
        self.assertEqual([(row['distance_yd'], row['severity']) for row in rows], [('12.00', 'hit'), ('', 'no-way')])

    def test_two_groups_are_hits_even_on_a_short_way(self):
        self.later_group(2, 20, 21)
        self.later_group(3, 40, 21)
        self.assertEqual([row['severity'] for row in self.approach(self.SHORT)], ['hit', 'hit'])

    def test_one_group_on_a_detour_is_a_hit(self):
        self.later_group(2, 0, 53)
        row, = self.approach(self.LOOP)
        self.assertEqual(row['severity'], 'hit')

    def test_group_killed_by_an_earlier_row_is_gone(self):
        self.steps[0, -1] = step('pull', 0, 53)
        self.units.append(unit(0, -1, 0, 102, 0, 53))
        self.spawns.append(spawn(2, 102, 0, 53, 0))
        self.assertEqual(self.approach(self.LOOP), [])

    def test_own_formation_is_excluded(self):
        self.spawns.append(spawn(2, 102, 0, 53, 0))
        self.formations.append((1, 2, 3))
        self.assertEqual(self.approach(self.LOOP), [])

    def test_other_floor_is_excluded(self):
        self.later_group(2, 0, 53, 7)
        self.assertEqual(self.approach(self.LOOP), [])

    def test_sloped_segment_checks_the_part_within_six_yards_of_the_spawn_height(self):
        self.steps[0, 1]['z'] = self.units[0]['z'] = self.spawns[0]['z'] = 60
        self.later_group(2, 15, 0, 34)
        row, = self.approach('full\t84.8528\t0,0,0\t60,0,60')
        self.assertEqual(row['point'], '28.00,0.00,28.00')

    def test_first_row_of_a_leg_has_no_start(self):
        self.steps[1, 0] = step('boss', 90, 0)
        row, = self.report(self.SHORT)
        self.assertEqual((row['leg'], row['seq'], row['severity']), ('1', '0', 'no-way'))
        self.assertEqual(row['straight_yd'], '')

    def test_stand_is_the_end_and_the_next_pull_starts_there(self):
        self.steps[0, 1]['flags'] = S.FLAG_STAND_PULL
        self.later_group(2, 80, 0)
        self.report(None)
        hops = (self.directory / 'hops').read_text(encoding='utf-8').splitlines()
        self.assertEqual([tuple(map(float, hop.split()[4:])) for hop in hops],
                         [(0, 0, 0, 0, 0, 0), (0, 0, 0, 80, 0, 0)])

    def test_faction_skips_rows_and_uses_the_previous_allowed_point(self):
        self.steps[0, 1]['flags'] = S.FLAG_HORDE
        self.later_group(3, 80, 0)
        self.report(None, ['--faction', 'alliance'])
        hop, = (self.directory / 'hops').read_text(encoding='utf-8').splitlines()
        self.assertEqual(hop.split()[2:4], ['0:0', '0:3'])
        self.assertEqual(tuple(map(float, hop.split()[4:])), (0, 0, 0, 80, 0, 0))

    def test_partial_and_missing_ways_are_findings(self):
        for status, way in [('partial', 'partial\t10\t0,0,0\t10,0,0'), ('none', 'none\t0')]:
            with self.subTest(status=status):
                row, = self.approach(way)
                self.assertEqual((row['severity'], row['status']), ('no-way', status))
                self.assertEqual(float(row['straight_yd']), 60)

    def test_missing_checker_exits_two(self):
        stderr = io.StringIO()
        with contextlib.redirect_stderr(stderr), self.assertRaises(SystemExit) as error:
            W.main(['--plan', 'blackrock_depths', '--mmaps', str(self.directory), '--checker', str(self.checker)])
        self.assertEqual(error.exception.code, 2)
        self.assertIn(str(self.checker), stderr.getvalue())


if __name__ == '__main__':
    unittest.main()
