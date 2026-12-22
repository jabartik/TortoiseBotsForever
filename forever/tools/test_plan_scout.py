#!/usr/bin/env python3
"""Tests for plan_scout.py (phase 1: C1, C3, C4, C6 on data-only fixtures)."""
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import plan_scout as S  # noqa: E402

ALLIANCE = 2
HORDE = 4
STAND = 8192


def spawn(guid, entry, x, y, z, **kw):
    d = dict(guid=guid, entry=entry, x=float(x), y=float(y), z=float(z), move=0, path=0,
             wander=0.0, kind='creature', npcflag=0, unit_flags=0, pooled=False)
    d.update(kw)
    return d


def step(kind, x, y, z=0.0, flags=0, entry=0, radius=0.0):
    return dict(kind=kind, x=float(x), y=float(y), z=float(z), flags=flags, entry=entry, radius=float(radius))


def unit(leg, seq, idx, entry, x, y, z=0.0, role='pack'):
    return dict(leg=leg, seq=seq, idx=idx, entry=entry, x=float(x), y=float(y), z=float(z), role=role)


def run_scout(steps, units, spawns, paths=None, formations=None, **kw):
    t = dict(S.DEFAULTS)
    t.update(assist_radius=10.0, radius_kills=False, ignore_entries=())
    t.update(kw)
    return S.scout('fixture', 1, steps, units, spawns, paths or {}, formations or [], t)


def by_check(findings, check):
    return [f for f in findings if f.check == check]


class CleanAndFiringFixture(unittest.TestCase):
    def clean(self):
        steps = {
            (0, 0): step('move', 0, 0),
            (0, 1): step('pull', 100, 100, entry=101),
            (0, 2): step('rest', 200, 200),
        }
        units = [unit(0, 1, 0, 101, 100, 100)]
        spawns = [spawn(1, 101, 100, 100, 0)]
        return steps, units, spawns, {}

    def test_clean_fixture_gives_zero_findings(self):
        steps, units, spawns, paths = self.clean()
        findings, _ = run_scout(steps, units, spawns, paths)
        self.assertEqual(findings, [])

    def test_fixture_each_check_fires_once(self):
        steps = {
            (0, 0): step('move', 0, 0),
            (0, 1): step('rest', 10, 0),
            (0, 2): step('pull', 100, 100, entry=101),
            (0, 3): step('move', 200, 200),
            (0, 4): step('pull', 300, 300, entry=102),
            (0, 5): step('rest', 405, 100),
        }
        units = [
            unit(0, 2, 0, 101, 100, 100),
            unit(0, 4, 0, 102, 300, 300),
        ]
        spawns = [
            spawn(1, 101, 100, 100, 0),
            spawn(10, 102, 330, 300, 0),     # 30 yd away: C1 missing
            spawn(11, 103, 15, 0, 0),        # 5 yd from rest (10,0): C3 hit
            spawn(12, 104, 400, 0, 0, path=900),  # patrol lane x=400
            spawn(13, 105, 105, 100, 0),     # 5 yd from pull target 101: C6 hit
            spawn(14, 106, 100, 150, 0),     # formation member of 101
        ]
        paths = {900: [(1, 400.0, 0.0, 0.0), (2, 400.0, 200.0, 0.0)]}
        formations = [(101, 106, 3)]
        findings, _ = run_scout(steps, units, spawns, paths, formations)
        for check, want in (('C1', 1), ('C3', 1), ('C4', 1), ('C6', 1)):
            self.assertEqual(len(by_check(findings, check)), want,
                             f'{check}: {[f.detail for f in by_check(findings, check)]}')
        self.assertEqual(len(findings), 4)

    def test_row_skipped_for_faction(self):
        steps = {(0, 0): step('rest', 10, 0, flags=ALLIANCE)}
        spawns = [spawn(11, 103, 15, 0, 0)]
        findings, _ = run_scout(steps, [], spawns, faction='horde')
        self.assertEqual(findings, [])
        findings, _ = run_scout(steps, [], spawns, faction='alliance')
        self.assertEqual(len(by_check(findings, 'C3')), 1)

    def test_stand_behind_pack_killed_earlier_gives_no_c3(self):
        steps = {
            (0, 0): step('pull', 0, 0, entry=201),
            (0, 1): step('move', 30, 0),
            (0, 2): step('pull', 80, 0, flags=STAND, entry=202),
        }
        units = [unit(0, 0, 0, 201, 0, 0), unit(0, 2, 0, 202, 80, 0)]
        spawns = [spawn(1, 201, 0, 0, 0), spawn(2, 202, 80, 0, 0)]
        findings, _ = run_scout(steps, units, spawns)
        self.assertEqual(by_check(findings, 'C3'), [])

    def test_pooled_spawn_is_pooled_not_hit(self):
        steps = {(0, 0): step('rest', 10, 0)}
        spawns = [spawn(11, 103, 15, 0, 0, pooled=True)]
        findings, _ = run_scout(steps, [], spawns)
        c3 = by_check(findings, 'C3')
        self.assertEqual([f.severity for f in c3], ['pooled'])


class C1Tests(unittest.TestCase):
    def test_contested_pair(self):
        steps = {(0, 1): step('pull', 0, 0, entry=7)}
        units = [unit(0, 1, 0, 7, 0, 0), unit(0, 1, 1, 7, 0, 3)]
        spawns = [spawn(1, 7, 0, 0, 0), spawn(2, 7, 0, 7.9, 0)]
        findings, _ = run_scout(steps, units, spawns)
        c1 = by_check(findings, 'C1')
        contested = [f for f in c1 if 'taken by' in f.detail]
        self.assertEqual(len(contested), 1)
        self.assertIn('spawn 1', contested[0].detail)
        self.assertIn('same_step=yes', contested[0].detail)

    def test_patrol_row_on_pack_members_spawn_pass3_no_finding(self):
        steps = {(2, 2): step('pull', 0, 0, entry=11318)}
        units = [unit(2, 2, 0, 11318, 0, 0, role='pack'),
                 unit(2, 2, 1, 11318, 0.5, 0, role='patrol')]
        spawns = [spawn(100, 11318, 0.4, 0, 0)]
        findings, _ = run_scout(steps, units, spawns)
        self.assertEqual(by_check(findings, 'C1'), [])

    def test_optional_entry(self):
        steps = {(6, 4): step('pull', 0, 0, entry=1)}
        units = [unit(6, 4, 0, 1, 0, 0), unit(6, 4, 1, 8996, 3, 0)]
        spawns = [spawn(10, 1, 0, 0, 0)]
        findings, meta = run_scout(steps, units, spawns)
        self.assertEqual(by_check(findings, 'C1'), [])
        self.assertEqual(meta['optional'], 1)
        self.assertEqual(meta['missing'], 1)


def spawns_by_entry(items):
    out = {}
    for s in items:
        out.setdefault(s['entry'], []).append(s)
    return out


class C1ParityWithCpp(unittest.TestCase):
    def test_matcher_order(self):
        rows = [unit(2, 2, 0, 11318, 0, 0, role='pack'),
                unit(2, 2, 1, 11318, 0.5, 0, role='patrol')]
        sp = spawns_by_entry([spawn(100, 11318, 0.4, 0, 0)])
        units, tally = S.match_plan_units(rows, sp)
        self.assertEqual(units[0]['result'], 'matched')
        self.assertEqual(units[0]['spawn_id'], 100)
        self.assertEqual(units[1]['result'], 'matched')
        self.assertEqual(units[1]['spawn_id'], 100)
        self.assertEqual((tally['matched'], tally['missing'], tally['steps'], tally['steps_ok'], tally['steps_short']),
                         (2, 0, 1, 1, 0))

    def test_patrol_takes_a_free_spawn(self):
        rows = [unit(5, 1, 0, 11321, -111.34, 52.05, -18.69, role='pack'),
                unit(5, 1, 1, 11321, -111.0, 56.9, -18.69, role='patrol')]
        sp = spawns_by_entry([spawn(1, 11321, -111.34, 52.05, -18.69),
                              spawn(2, 11321, -111.0, 57.0, -18.69)])
        units, _ = S.match_plan_units(rows, sp)
        self.assertEqual(units[0]['spawn_id'], 1)
        self.assertEqual(units[1]['spawn_id'], 2)
        self.assertEqual(units[1]['result'], 'matched')

    def test_patrol_never_takes_another_members_spawn(self):
        sp = spawns_by_entry([spawn(1, 7, 0, 0, 0), spawn(2, 7, 0, 40, 0)])
        rows = [unit(1, 1, 0, 7, 0, 0, role='pack'),
                unit(1, 1, 1, 7, 0, 40, role='pack'),
                unit(1, 1, 2, 7, 0, 20, role='patrol')]
        units, tally = S.match_plan_units(rows, sp)
        self.assertEqual((units[0]['spawn_id'], units[1]['spawn_id']), (1, 2))
        self.assertEqual(units[2]['result'], 'missing')
        self.assertFalse(units[2]['optional'])
        self.assertEqual(tally['steps_short'], 1)
        rows[2] = unit(1, 1, 2, 7, 0, 33, role='patrol')
        units, _ = S.match_plan_units(rows, sp)
        self.assertEqual(units[2]['spawn_id'], 2)
        self.assertEqual(units[2]['result'], 'near')

    def test_patrol_of_another_step_or_entry_does_not_share(self):
        sp = spawns_by_entry([spawn(1, 7, 0, 0, 0), spawn(9, 8, 0, 0, 0)])
        rows = [unit(1, 1, 0, 7, 0, 0, role='pack'),
                unit(1, 2, 0, 7, 0.2, 0, role='patrol')]
        units, _ = S.match_plan_units(rows, sp)
        self.assertEqual(units[1]['result'], 'missing')
        rows = [unit(1, 1, 0, 8, 0, 0, role='pack'),
                unit(1, 1, 1, 7, 0.2, 0, role='patrol')]
        units, _ = S.match_plan_units(rows, sp)
        self.assertEqual(units[1]['spawn_id'], 1)
        none = spawns_by_entry([spawn(1, 7, 500, 500, 0)])
        rows = [unit(1, 1, 0, 7, 0, 0, role='pack'),
                unit(1, 1, 1, 7, 0.2, 0, role='patrol')]
        units, _ = S.match_plan_units(rows, none)
        self.assertEqual(units[0]['result'], 'missing')
        self.assertEqual(units[1]['result'], 'missing')

    def test_optional_and_tally(self):
        sp = spawns_by_entry([spawn(10, 1, 0, 0, 0)])
        rows = [unit(6, 4, 0, 1, 0, 0), unit(6, 4, 1, 8996, 3, 0)]
        units, tally = S.match_plan_units(rows, sp)
        self.assertTrue(units[1]['optional'])
        self.assertEqual(units[1]['result'], 'missing')
        self.assertEqual((tally['matched'], tally['missing'], tally['optional'], tally['steps_ok'], tally['steps_short']),
                         (1, 1, 1, 1, 0))
        units2, _ = S.match_plan_units(rows, sp)
        self.assertEqual([u['spawn_id'] for u in units], [u['spawn_id'] for u in units2])
        far = spawns_by_entry([spawn(10, 1, 100, 0, 0)])
        _units, tally = S.match_plan_units([unit(0, 1, 0, 1, 0, 0)], far)
        self.assertEqual((tally['missing'], tally['steps_short'], tally['steps_ok']), (1, 1, 0))


class FlagTests(unittest.TestCase):
    def test_defaults_and_conf_assist(self):
        ap = S.make_parser()
        args = ap.parse_args(['--plan', 'x', '--out', 'o'])
        t = S.thresholds_from_args(args)
        self.assertEqual(t['shot_yd'], 30.0)
        self.assertEqual(t['aggro_yd'], 20.0)
        self.assertEqual(t['held_yd'], 10.0)
        self.assertEqual(t['assist_radius'], 10.0)
        self.assertEqual(t['assist_radius'] + t['assist_margin_yd'], 10.5)
        with tempfile.TemporaryDirectory() as d:
            conf = os.path.join(d, 'w.conf')
            open(conf, 'w').write('CreatureFamilyAssistanceRadius = 14\n')
            args = ap.parse_args(['--plan', 'x', '--out', 'o', '--conf', conf])
            self.assertEqual(S.thresholds_from_args(args)['assist_radius'], 14.0)
            args = ap.parse_args(['--plan', 'x', '--out', 'o', '--conf', conf, '--assist-radius', '8'])
            self.assertEqual(S.thresholds_from_args(args)['assist_radius'], 8.0)

    def test_assist_flag_changes_c6(self):
        steps = {(0, 0): step('pull', 100, 100, entry=101)}
        units = [unit(0, 0, 0, 101, 100, 100)]
        spawns = [spawn(1, 101, 100, 100, 0), spawn(2, 105, 112, 100, 0)]
        findings, _ = run_scout(steps, units, spawns)
        self.assertEqual(by_check(findings, 'C6'), [])
        findings, _ = run_scout(steps, units, spawns, assist_radius=15.0)
        self.assertEqual(len(by_check(findings, 'C6')), 1)

    def test_aggro_and_spread_flags_change_c3(self):
        steps = {(0, 0): step('rest', 10, 0)}
        spawns = [spawn(11, 103, 30, 0, 0)]  # 20 yd away
        findings, _ = run_scout(steps, [], spawns, aggro_yd=10, spread_yd=4)  # hit 14, warn 20.5
        self.assertEqual([f.severity for f in by_check(findings, 'C3')], ['warn'])
        findings, _ = run_scout(steps, [], spawns, aggro_yd=20, spread_yd=4)
        self.assertEqual([f.severity for f in by_check(findings, 'C3')], ['hit'])

    def test_radius_kills_flag_and_ignore_entries(self):
        steps = {
            (0, 0): step('pull', 0, 0, entry=201, radius=20),
            (0, 1): step('rest', 30, 0),
        }
        units = [unit(0, 0, 0, 201, 0, 0)]
        spawns = [spawn(1, 201, 0, 0, 0), spawn(2, 203, 18, 0, 0)]
        findings, _ = run_scout(steps, units, spawns)  # 203 alive at rest (30,0): 12 yd -> C3 hit
        self.assertEqual(len(by_check(findings, 'C3')), 1)
        findings, _ = run_scout(steps, units, spawns, radius_kills=True)  # 203 killed by radius
        self.assertEqual(by_check(findings, 'C3'), [])
        findings, _ = run_scout(steps, units, spawns, ignore_entries=(203,))
        self.assertEqual(by_check(findings, 'C3'), [])

    def test_cli_writes_outputs_and_skips_phase2(self):
        with tempfile.TemporaryDirectory() as d:
            tsv_dir = os.path.join(d, 'tsv')
            out_dir = os.path.join(d, 'out')
            os.makedirs(tsv_dir)
            open(os.path.join(tsv_dir, 'spawns-map1.tsv'), 'w').write(
                '# test\n1\t101\t100\t100\t0\t0\tcreature\t0\n')
            open(os.path.join(tsv_dir, 'paths-map1.tsv'), 'w').write('# test\n')
            open(os.path.join(tsv_dir, 'formations-map1.tsv'), 'w').write('# test\n')
            dump = os.path.join(d, 'dump.sql')
            open(dump, 'w').write(
                "INSERT INTO `ai_dungeon_plan` (`plan`, `map`) VALUES\n('fixture', 1);\n"
                "INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `param`, `flags`, `entries`) VALUES\n"
                "('fixture', 0, 0, 'pull', 101, 100, 100, 0, 0, 0, 0, '');\n"
                "INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`) VALUES\n"
                "('fixture', 0, 0, 0, 101, 100, 100, 0, 'pack');\n")
            rc = S.main(['--plan', 'fixture', '--dump-plan', dump, '--tsv', tsv_dir,
                         '--out', out_dir, '--console', 'stub'])
            self.assertEqual(rc, 0)
            tsv = open(os.path.join(out_dir, 'fixture-scout.tsv')).read()
            self.assertTrue(tsv.startswith('plan\tleg\tseq\tstep\tkind\tcheck\tseverity\tvalue_yd\tz_gap_yd\tdetail\tunits\tspawns\n'))
            summary = open(os.path.join(out_dir, 'fixture-scout.txt')).read()
            self.assertIn('C2: skipped: phase 2', summary)
            self.assertIn('C5: skipped: phase 2', summary)
            self.assertIn('C7: skipped: phase 2', summary)


if __name__ == '__main__':
    unittest.main()
