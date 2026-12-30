#!/usr/bin/env python3
"""Tests for plan_scout.py (checks C1..C13, fixtures and a stub console)."""
import contextlib
import io
import json
import os
import stat
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import plan_scout as S  # noqa: E402

ALLIANCE = 2
HORDE = 4
STAND = 8192
WADE = 131072
SWIM = 524288


class FakeConsole:
    """A canned console: probe/los answers keyed by point, with an optional catch-all."""

    def __init__(self, probe_fn=None, los_fn=None):
        self.probe_fn = probe_fn or self._default_probe
        self.los_fn = los_fn or (lambda a, b: {'los': '1', 'reason': ''})
        self.calls = []

    @staticmethod
    def _default_probe(a, b=None):
        if b is None:
            return {'floor_z': f'{a[2]:.2f}', 'liquid': 'none'}
        return {'path': 'normal', 'path_len': '10.0', 'end_gap': '0.0', 'points': '2'}

    def probe(self, a, b=None):
        self.calls.append(('probe', a, b))
        return self.probe_fn(a, b)

    def los(self, a, b):
        self.calls.append(('los', a, b))
        return self.los_fn(a, b)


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
    t.update(assist_radius=10.0, radius_kills=False, ignore_entries=(), c4=True)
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
        for check, want in (('C1', 1), ('C2', 1), ('C3', 1), ('C4', 1), ('C6', 1)):
            self.assertEqual(len(by_check(findings, check)), want,
                             f'{check}: {[f.detail for f in by_check(findings, check)]}')
        self.assertEqual([f.severity for f in by_check(findings, 'C4')], ['info'])
        self.assertEqual(len(findings), 5)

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


class C13Tests(unittest.TestCase):
    def setUp(self):
        self.steps = {(0, 1): step('pull', 0, 0, radius=5)}
        self.units = [unit(0, 1, 0, 101, 0, 0)]
        self.spawns = [spawn(1, 101, 0, 0, 0)]

    def c13(self, x, z=0, role='pack', paths=None, formations=None, **movement):
        units = self.units + [unit(0, 1, 1, 102, x, 0, z, role)]
        spawns = self.spawns + [spawn(2, 102, x, 0, z, **movement)]
        findings, meta = run_scout(self.steps, units, spawns, paths, formations)
        return by_check(findings, 'C13'), meta

    def test_near_unit_at_both_limits(self):
        findings, _ = self.c13(15, z=10)
        self.assertEqual(findings, [])

    def test_far_unit_hits_at_the_row_point_on_a_stand_pull(self):
        self.steps[(0, 0)] = step('move', -10, 0)
        self.steps[(0, 1)]['flags'] = STAND
        findings, meta = self.c13(25)
        f, = findings
        self.assertEqual((f.severity, f.value_yd), ('hit', 25))
        self.assertIn('entry 102 25.0 yd', f.detail)
        self.assertIn('- C13: 1 (hit 1, info 0,', S.summary_text('fixture', findings, self.steps, meta))

    def test_later_row_covers_far_unit(self):
        self.steps[(0, 2)] = dict(step('pull', 40, 0, radius=5), comment='second group')
        self.steps[(0, 3)] = step('pull', 25, 0, z=11, radius=5)
        self.steps[(0, 4)] = step('pull', 25, 0, radius=5, flags=ALLIANCE)
        findings, _ = self.c13(25)
        f, = findings
        self.assertEqual(f.severity, 'info')
        self.assertIn('covered by later row at leg 0 seq 2 (second group)', f.detail)

    def test_earlier_boss_row_covers_far_unit(self):
        self.steps[(0, 0)] = dict(step('boss', 25, 0, radius=5), comment='boss fight')
        findings, _ = self.c13(25)
        f, = findings
        self.assertEqual(f.severity, 'info')
        self.assertIn('covered by earlier row at leg 0 seq 0 (boss fight)', f.detail)

    def test_dire_maul_east_approach_move_does_not_cover_far_units(self):
        plan, map_id, steps, units = S.load_plan_migrations('dire_maul_east')
        spawns = S.read_spawns_tsv(S.DATA, map_id)
        paths = S.read_paths_tsv(S.DATA, map_id)
        formations = S.read_formations_tsv(S.DATA, map_id)
        t = dict(S.DEFAULTS, assist_radius=S.read_conf_assist_radius(''))
        findings, _ = S.scout(plan, map_id, steps, units, spawns, paths, formations, t)
        f, = [f for f in by_check(findings, 'C13') if (f.leg, f.seq) == (0, 13)]
        self.assertEqual(f.severity, 'hit')

    def test_formation_partner_is_info(self):
        findings, _ = self.c13(35, formations=[(1, 2, 3)])
        f, = findings
        self.assertEqual(f.severity, 'info')
        self.assertIn('formation', f.detail)

    def test_walker_is_info(self):
        paths = {900: [(1, 35, 0, 0), (2, 0, 0, 0)]}
        findings, _ = self.c13(35, paths=paths, move=2, path=900)
        f, = findings
        self.assertEqual(f.severity, 'info')
        self.assertIn('walker', f.detail)

    def test_other_floor_hits_above_and_below(self):
        for z in (-11, 11):
            with self.subTest(z=z):
                findings, _ = self.c13(0, z=z)
                f, = findings
                self.assertEqual((f.severity, f.value_yd, f.z_gap_yd), ('hit', 0, 11))
                self.assertIn('11.0 yd vertically', f.detail)

    def test_one_hit_lists_units_farthest_first_even_if_first_is_info(self):
        self.units.append(unit(0, 1, 2, 103, 40, 0))
        self.spawns.append(spawn(3, 103, 40, 0, 0))
        findings, _ = self.c13(20, formations=[(1, 3, 3)])
        f, = findings
        self.assertEqual(f.severity, 'hit')
        self.assertLess(f.detail.index('entry 103 40.0 yd'), f.detail.index('entry 102 20.0 yd'))

    def test_unit_dead_before_row_is_info(self):
        self.steps[(0, 0)] = step('pull', 70, 0)
        self.units.append(unit(0, 0, 0, 103, 27, 0))
        self.spawns.append(spawn(3, 103, 27, 0, 0))
        findings, _ = self.c13(25)
        f, = [f for f in findings if f.seq == 1]
        self.assertEqual(f.severity, 'info')
        self.assertIn('dead before', f.detail)

    def test_boss_row_is_not_checked(self):
        self.steps[(0, 1)]['kind'] = 'boss'
        findings, _ = self.c13(35)
        self.assertEqual(findings, [])

    def test_other_faction_row_is_not_checked(self):
        self.steps[(0, 1)]['flags'] = ALLIANCE
        findings, _ = self.c13(35)
        self.assertEqual(findings, [])

    def test_non_pack_unit_is_not_checked(self):
        findings, _ = self.c13(35, role='patrol')
        self.assertEqual(findings, [])


class C12Tests(unittest.TestCase):
    def setUp(self):
        self.steps = {(1, 4): step('move', 0, 0), (1, 5): step('boss', 60, 0, flags=STAND, entry=101)}
        self.units = [unit(1, 5, 0, 101, 60, 0)]
        self.boss = spawn(1, 101, 60, 0, 0)

    def c12(self, *spawns, **kw):
        findings, _ = run_scout(self.steps, self.units, [self.boss, *spawns], **kw)
        return by_check(findings, 'C12')

    def test_stand_hit_names_the_next_pull(self):
        self.steps[(1, 6)] = step('pull', 12, 0, entry=102)
        self.units.append(unit(1, 6, 0, 102, 12, 0))
        f, = self.c12(spawn(2, 102, 12, 0, 0))
        self.assertEqual((f.leg, f.seq, f.severity, f.value_yd), (1, 5, 'hit', 12.0))
        for text in ('tank stand', '12.0 yd', 'spawn 2', 'entry 102', 'leg 1 seq 6'):
            self.assertIn(text, f.detail)
        self.steps[(1, 5)]['kind'] = 'pull'
        self.assertEqual(self.c12(spawn(2, 102, 12, 0, 0)), [])

    def test_row_point_warn_boundaries_and_other_storey(self):
        self.steps[(1, 5)]['flags'] = 0
        findings = self.c12(spawn(2, 102, 80, 0, 0), spawn(3, 103, 88, 0, 0),
                            spawn(4, 104, 88.1, 0, 0), spawn(5, 105, 62, 0, 8.1))
        self.assertEqual([(f.severity, f.value_yd) for f in findings], [('warn', 20.0), ('warn', 28.0)])
        self.assertTrue(all('tank row point' in f.detail and 'never' in f.detail for f in findings))

    def test_already_dead_and_own_formation_are_excluded(self):
        self.steps[(1, 3)] = step('pull', 2, 0, entry=102)
        self.units.append(unit(1, 3, 0, 102, 2, 0))
        f, = self.c12(spawn(2, 102, 2, 0, 0), spawn(3, 103, 14, 0, 0),
                      spawn(4, 104, -10, 0, 0, npcflag=1), spawn(5, 105, -12, 0, 0, pooled=True),
                      formations=[(1, 3, 3)])
        self.assertEqual((f.severity, f.spawns), ('pooled', '5:105@12.0'))

    def test_next_pull_is_named_even_in_the_boss_home_assist_ring(self):
        self.steps[(1, 5)]['flags'] = 0
        self.steps[(1, 6)] = step('pull', 65, 0, entry=102)
        self.units.append(unit(1, 6, 0, 102, 65, 0))
        f, = self.c12(spawn(2, 102, 65, 0, 0))
        self.assertEqual(f.severity, 'hit')
        self.assertIn('leg 1 seq 6', f.detail)

    def test_same_fight_assist_is_info_without_a_later_pull(self):
        self.steps[(1, 5)]['flags'] = 0
        f, = self.c12(spawn(2, 102, 65, 0, 0))
        self.assertEqual(f.severity, 'info')
        self.assertIn('joins this fight by the assist estimate', f.detail)

    def test_stratholme_undead_black_guard_sentries(self):
        plan, map_id, steps, units = S.load_plan_migrations('stratholme_undead')
        spawns = S.read_spawns_tsv(S.DATA, map_id)
        self.assertFalse(any(s['entry'] == 10394 for s in spawns))
        t = dict(S.DEFAULTS, assist_radius=10.0)
        findings, _ = S.scout(plan, map_id, steps, units, spawns, {}, [], t)
        guards = [f for f in by_check(findings, 'C12') if 'entry 10394' in f.detail]
        self.assertEqual({(f.leg, f.seq) for f in guards}, {(4, 32)})
        f, = [f for f in guards if 'tank row point' in f.detail]
        self.assertEqual((f.severity, f.spawns), ('hit', ''))
        self.assertAlmostEqual(f.value_yd, 8.4, places=1)
        self.assertIn('summoned after this fight', f.detail)
        self.assertIn('planned pull at leg 4 seq 34', f.detail)

    def test_cli_limits_and_summary(self):
        args = S.make_parser().parse_args(['--fight-tank-yd', '9', '--fight-seat-yd', '7', '--fight-warn-yd', '3'])
        thresholds = S.thresholds_from_args(args)
        findings, meta = run_scout(self.steps, self.units, [self.boss, spawn(2, 102, 12, 0, 0)], **thresholds)
        f, = by_check(findings, 'C12')
        self.assertEqual(f.severity, 'warn')
        summary = S.summary_text('fixture', findings, self.steps, meta)
        self.assertIn('- C12: 1 (hit 0, info 0, warn 1,', summary)
        self.assertIn('fight_seat_yd 7', summary)
        help_text = S.make_parser().format_help()
        self.assertIn('a wall may be between', help_text)
        self.assertIn('boss rows only', help_text)
        self.assertIn('only listed scripted summons', help_text)

    def test_boss_seat_replay_with_route_upgrade_migrations(self):
        from test_plan_rows_forever import ROUTE_BACKUP_MIGRATIONS

        world = os.path.join(S.ROOT, 'sql', 'world')
        for name in ROUTE_BACKUP_MIGRATIONS:
            self.assertTrue(os.path.isfile(os.path.join(world, name)), name)
        S.load_boss_seats.cache_clear()
        self.assertEqual(len(S.load_boss_seats()[289, 10432]), 5)

    def test_committed_seat_rows_and_raid_map(self):
        seats = S.load_boss_seats()
        self.assertEqual(len(seats[289, 10432]), 5)
        self.assertNotIn((533, 15989), seats)
        raid_seats = seats[533, 16011]
        self.assertEqual({name.split()[0] for name, _ in raid_seats}, {'tank', 'melee', 'ranged', 'healer'})
        self.assertGreater(len(raid_seats), 4)
        tank = next(point for name, point in raid_seats if name.startswith('tank'))
        steps = {(1, 5): step('boss', 2909, -3997.41, 274.188, entry=16011)}
        units = [unit(1, 5, 0, 16011, 2909, -3997.41, 274.188)]
        spawns = [spawn(1, 16011, 2909, -3997.41, 274.188), spawn(2, 102, *tank)]
        t = dict(S.DEFAULTS, assist_radius=10.0)
        findings, _ = S.scout('raid_fixture', 533, steps, units, spawns, {}, [], t)
        f, = [f for f in by_check(findings, 'C12') if 'tank seat' in f.detail]
        self.assertEqual((f.severity, f.value_yd), ('hit', 0.0))
        findings, _ = S.scout('raid_fixture', 531, steps, units, spawns, {}, [], t)
        self.assertEqual(by_check(findings, 'C12'), [])
        spawns[1] = spawn(2, 102, tank[0] - 15.0, tank[1], tank[2])
        for seat_limit, severity in ((15.0, 'warn'), (16.0, 'hit')):
            with self.subTest(seat_limit=seat_limit):
                findings, _ = S.scout('raid_fixture', 533, steps, units, spawns, {}, [], dict(t, fight_seat_yd=seat_limit))
                f, = [f for f in by_check(findings, 'C12') if 'tank seat' in f.detail]
                self.assertEqual((f.severity, f.value_yd), (severity, 15.0))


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

    def test_cli_writes_outputs_with_stub_console(self):
        with tempfile.TemporaryDirectory() as d:
            tsv_dir = os.path.join(d, 'tsv')
            out_dir = os.path.join(d, 'out')
            os.makedirs(tsv_dir)
            open(os.path.join(tsv_dir, 'spawns-map1.tsv'), 'w').write(
                '# test\n1\t101\t110\t0\t20\t0\tcreature\t0\n')
            open(os.path.join(tsv_dir, 'paths-map1.tsv'), 'w').write('# test\n')
            open(os.path.join(tsv_dir, 'formations-map1.tsv'), 'w').write('# test\n')
            dump = os.path.join(d, 'dump.sql')
            open(dump, 'w').write(
                "INSERT INTO `ai_dungeon_plan` (`plan`, `map`) VALUES\n('fixture', 1);\n"
                "INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `param`, `flags`, `entries`) VALUES\n"
                "('fixture', 0, 0, 'move', 0, 0, 0, 0, 0, 0, 0, ''),\n"
                "('fixture', 0, 1, 'move', 0, 5, 0, 20, 0, 0, 0, ''),\n"
                "('fixture', 0, 2, 'pull', 101, 110, 0, 20, 8, 0, 8192, '101');\n"
                "INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`) VALUES\n"
                "('fixture', 0, 2, 0, 101, 110, 0, 20, 'pack');\n")
            stub = os.path.join(d, 'stub.py')
            open(stub, 'w').write(
                "#!/usr/bin/env python3\n"
                "import sys\n"
                "line = sys.argv[-1]\n"
                "tok = line.rsplit(' ', 1)[1]\n"
                "words = line.rsplit(' ', 1)[0].split()\n"
                "if words[:2] == ['.tb', 'probe']:\n"
                "    a = words[3]\n"
                "    if len(words) > 4:\n"
                "        b = words[4]\n"
                "        print(f'probe map=1 a={a} floor_z={a.split(\",\")[2]} liquid=none b={b} "
                "path=normal path_len=20.0 end={b} end_gap=0.0 points=2 {tok}')\n"
                "    else:\n"
                "        print(f'probe map=1 a={a} floor_z={a.split(\",\")[2]} liquid=none {tok}')\n"
                "elif words[:2] == ['.tb', 'los']:\n"
                "    print(f'los a={words[2]} b={words[3]} map=1 los=1 dist=10.0 same_map=1 in_world=1 {tok}')\n")
            os.chmod(stub, os.stat(stub).st_mode | stat.S_IXUSR)
            rc = S.main(['--plan', 'fixture', '--dump-plan', dump, '--tsv', tsv_dir,
                         '--out', out_dir, '--console', stub, '--character', 'Pacer',
                         '--query-interval', '0'])
            self.assertEqual(rc, 0)
            tsv = open(os.path.join(out_dir, 'fixture-scout.tsv')).read()
            self.assertTrue(tsv.startswith('plan\tleg\tseq\tstep\tkind\tcheck\tseverity\tvalue_yd\tz_gap_yd\tdetail\tunits\tspawns\n'))
            c5 = [line.split('\t') for line in tsv.splitlines()[1:] if '\tC5\t' in line]
            self.assertEqual(len(c5), 1)
            summary = open(os.path.join(out_dir, 'fixture-scout.txt')).read()
            self.assertNotIn('skipped: phase 2', summary)
            self.assertIn('console yes', summary)
            self.assertIn('C5: 1 (hit 1, info 0, warn 0, unproved 0, pooled 0)', summary)

    def test_cli_without_console_reports_mesh_skipped(self):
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
                "('fixture', 0, 0, 'move', 0, 0, 0, 0, 0, 0, 0, ''),\n"
                "('fixture', 0, 1, 'move', 0, 0, 0, 10, 0, 0, 0, '');\n")
            rc = S.main(['--plan', 'fixture', '--dump-plan', dump, '--tsv', tsv_dir, '--out', out_dir])
            self.assertEqual(rc, 0)
            summary = open(os.path.join(out_dir, 'fixture-scout.txt')).read()
            self.assertIn('console no', summary)
            self.assertIn('mesh skipped: no console', summary)
            self.assertIn('C5: 0 (hit 0, info 0, warn 0, unproved 0, pooled 0); skipped: no console', summary)
            self.assertIn('C7: 1 (hit 0, info 0, warn 0, unproved 1, pooled 0); paths unproved: no console', summary)


class C2C5C7Tests(unittest.TestCase):
    def test_c2_floor_liquid_path_and_flags(self):
        steps = {
            (0, 0): step('move', 0, 0, 10),
            (0, 1): step('move', 10, 0, 10),
        }
        def probe(a, b=None):
            if b is None:
                if abs(a[0] - 10) < 0.01:
                    return {'floor_z': '12.5', 'liquid': 'water'}
                return {'floor_z': '10.00', 'liquid': 'none'}
            return {'path': 'normal', 'path_len': '10.0', 'end_gap': '6.0', 'points': '3'}
        findings, _ = run_scout(steps, [], [], console=FakeConsole(probe))
        c2 = by_check(findings, 'C2')
        details = ' | '.join(f.detail for f in c2)
        self.assertIn('floor_z=12.5', details)
        self.assertIn('liquid=water', details)
        self.assertIn('end_gap=6.0', details)
        self.assertEqual(len(c2), 3)
        # Wade and swim flags excuse the liquid; the floor and path checks stay.
        for flag in (WADE, SWIM):
            steps2 = dict(steps)
            steps2[(0, 1)] = step('move', 10, 0, 10, flags=flag)
            findings, _ = run_scout(steps2, [], [], console=FakeConsole(probe))
            self.assertNotIn('liquid=water', ' | '.join(f.detail for f in by_check(findings, 'C2')))

    def test_c2_no_floor_held_and_flags(self):
        steps = {(0, 0): step('move', 0, 0)}
        spawns = [spawn(1, 103, 5, 0, 0), spawn(2, 104, 6, 0, 0, pooled=True)]
        console = FakeConsole(lambda a, b=None: {'floor_z': 'none', 'liquid': 'none'} if b is None else None)
        findings, _ = run_scout(steps, [], spawns, console=console, held_yd=10.0)
        c2 = by_check(findings, 'C2')
        self.assertEqual(len(c2), 3)
        sevs = sorted(f.severity for f in c2)
        self.assertEqual(sevs, ['hit', 'hit', 'pooled'])
        self.assertTrue(any('no floor' in f.detail for f in c2))
        # held_yd is a flag: a 5 yd hostiler is clear at 4 yd.
        findings, _ = run_scout(steps, [], spawns[:1], console=console, held_yd=4.0)
        self.assertEqual(len([f for f in by_check(findings, 'C2') if 'held' in f.detail]), 0)

    def test_c2_offline_still_checks_held(self):
        steps = {(0, 0): step('move', 0, 0)}
        spawns = [spawn(1, 103, 5, 0, 0)]
        findings, meta = run_scout(steps, [], spawns)
        self.assertEqual(len(by_check(findings, 'C2')), 1)
        text = S.summary_text('fixture', findings, steps, meta)
        self.assertIn('mesh skipped: no console', text)

    def test_c5_los_shot_range_and_dead_zone(self):
        steps = {
            (0, 0): step('move', 0, 0),
            (0, 1): step('pull', 10, 0, flags=STAND, entry=501),
        }
        units = [unit(0, 1, 0, 501, 10, 0, 0)]
        spawns = [spawn(1, 501, 10, 0, 0)]
        los_no = FakeConsole(los_fn=lambda a, b: {'los': '0'})
        findings, _ = run_scout(steps, units, spawns, console=los_no)
        self.assertEqual([f.severity for f in by_check(findings, 'C5')], ['hit'])
        self.assertIn('no line of sight', by_check(findings, 'C5')[0].detail)
        # Over the shot limit 30 - 5 = 25 yd.
        steps[(0, 1)] = step('pull', 26, 0, flags=STAND, entry=501)
        units = [unit(0, 1, 0, 501, 26, 0, 0)]
        spawns = [spawn(1, 501, 26, 0, 0)]
        findings, _ = run_scout(steps, units, spawns, console=FakeConsole())
        c5 = by_check(findings, 'C5')
        self.assertEqual(len(c5), 1)
        self.assertIn('over shot', c5[0].detail)
        self.assertEqual(c5[0].value_yd, 26.0)
        # Under dead zone 10 + 5 = 15 yd.
        steps[(0, 1)] = step('pull', 12, 0, flags=STAND, entry=501)
        units = [unit(0, 1, 0, 501, 12, 0, 0)]
        spawns = [spawn(1, 501, 12, 0, 0)]
        findings, _ = run_scout(steps, units, spawns, console=FakeConsole(), dead_zone_yd=10.0)
        self.assertEqual(len(by_check(findings, 'C5')), 1)
        self.assertIn('under dead zone', by_check(findings, 'C5')[0].detail)
        # shot_yd is a flag.
        steps[(0, 1)] = step('pull', 26, 0, flags=STAND, entry=501)
        findings, _ = run_scout(steps, units, spawns, console=FakeConsole(), shot_yd=40.0)
        self.assertEqual(by_check(findings, 'C5'), [])

    def test_c5_offline_skips(self):
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('pull', 10, 0, flags=STAND, entry=501)}
        units = [unit(0, 1, 0, 501, 10, 0, 0)]
        spawns = [spawn(1, 501, 10, 0, 0)]
        findings, meta = run_scout(steps, units, spawns)
        self.assertEqual(by_check(findings, 'C5'), [])
        self.assertIn('skipped: no console', S.summary_text('fixture', findings, steps, meta))

    def test_c7_floor_change_and_detour(self):
        steps = {
            (0, 0): step('move', 0, 0, 0),
            (0, 1): step('move', 10, 0, 20),
        }
        findings, _ = run_scout(steps, [], [])
        c7 = by_check(findings, 'C7')
        self.assertEqual(len(c7), 1)
        self.assertEqual(c7[0].severity, 'unproved')
        self.assertIn('no probe', c7[0].detail)
        console = FakeConsole(probe_fn=lambda a, b=None: (
            {'floor_z': '0.00', 'liquid': 'none'} if b is None else
            {'path': 'nopath', 'path_len': '0.0', 'end_gap': '22.4', 'points': '1'}))
        findings, _ = run_scout(steps, [], [], console=console)
        c7 = by_check(findings, 'C7')
        self.assertEqual(len(c7), 1)
        self.assertEqual(c7[0].severity, 'hit')
        self.assertIn('path=nopath', c7[0].detail)
        # Straight line is 22.36 yd; a 70 yd path is over 3x, a 60 yd path is not.
        console = FakeConsole(probe_fn=lambda a, b=None: (
            {'floor_z': '0.00', 'liquid': 'none'} if b is None else
            {'path': 'normal', 'path_len': '70.0', 'end_gap': '0.0', 'points': '5'}))
        findings, _ = run_scout(steps, [], [], console=console)
        self.assertEqual([f.severity for f in by_check(findings, 'C7')], ['hit'])
        console = FakeConsole(probe_fn=lambda a, b=None: (
            {'floor_z': '0.00', 'liquid': 'none'} if b is None else
            {'path': 'normal', 'path_len': '60.0', 'end_gap': '0.0', 'points': '5'}))
        findings, _ = run_scout(steps, [], [], console=console)
        self.assertEqual(by_check(findings, 'C7'), [])
        # Flags: floor_gap_yd 30 clears the 20 yd gap; detour_x 2 makes 60 yd over 2x.
        console = FakeConsole(probe_fn=lambda a, b=None: (
            {'floor_z': '0.00', 'liquid': 'none'} if b is None else
            {'path': 'normal', 'path_len': '60.0', 'end_gap': '0.0', 'points': '5'}))
        findings, _ = run_scout(steps, [], [], console=console, floor_gap_yd=30.0)
        self.assertEqual(by_check(findings, 'C7'), [])
        findings, _ = run_scout(steps, [], [], console=console, detour_x=2.0)
        self.assertEqual([f.severity for f in by_check(findings, 'C7')], ['hit'])

    def test_c3_storey_skip_needs_no_sight(self):
        steps = {(0, 0): step('rest', 0, 0, 0)}
        spawns = [spawn(1, 103, 10, 0, 20)]
        findings, _ = run_scout(steps, [], spawns)
        self.assertEqual(len(by_check(findings, 'C3')), 1)
        console = FakeConsole(los_fn=lambda a, b: {'los': '0'})
        findings, _ = run_scout(steps, [], spawns, console=console)
        self.assertEqual(by_check(findings, 'C3'), [])
        console = FakeConsole(los_fn=lambda a, b: {'los': '1'})
        findings, _ = run_scout(steps, [], spawns, console=console)
        self.assertEqual(len(by_check(findings, 'C3')), 1)

    def test_each_check_fires_once_with_console(self):
        steps = {
            (0, 0): step('pull', 0, 0, 0, entry=100),
            (0, 1): step('move', 0, 10, 0),
            (0, 2): step('move', 0, 20, 20),
            (0, 3): step('rest', 500, 500, 20),
            (1, 0): step('move', 600, 600, 20),
            (1, 1): step('pull', 600, 600, 20, flags=STAND, entry=102),
        }
        units = [
            unit(0, 0, 0, 100, 0, 0, 0),
            unit(0, 0, 1, 999, 900, 900, 0),     # no spawn: C1 missing
            unit(1, 1, 0, 102, 631, 600, 20),
        ]
        spawns = [
            spawn(1, 100, 0, 0, 0),
            spawn(5, 201, 8, 0, 0),              # within assist of pull 100: C6
            spawn(30, 300, 515, 500, 20, path=900),  # 15 yd from rest: C3 hit and C4 lane
            spawn(40, 102, 631, 600, 20),        # stand-pull target 31 yd: C5 over shot
            spawn(99, 999, 1000, 900, 0),        # entry exists, unit 100 yd away: C1 missing
        ]
        paths = {900: [(1, 515.0, 480.0, 20.0), (2, 515.0, 520.0, 20.0)]}
        def probe(a, b=None):
            if b is None:
                if abs(a[0]) < 0.01 and abs(a[1] - 10) < 0.01:
                    return {'floor_z': 'none', 'liquid': 'none'}
                return {'floor_z': f'{a[2]:.2f}', 'liquid': 'none'}
            if abs(a[1] - 10) < 0.01 and abs(b[1] - 20) < 0.01:
                return {'path': 'normal', 'path_len': '100.0', 'end_gap': '0.0', 'points': '4'}
            return {'path': 'normal', 'path_len': '10.0', 'end_gap': '0.0', 'points': '2'}
        console = FakeConsole(probe_fn=probe, los_fn=lambda a, b: {'los': '1'})
        findings, meta = run_scout(steps, units, spawns, paths, console=console)
        for check in ('C1', 'C2', 'C3', 'C4', 'C5', 'C6', 'C7', 'C8'):
            self.assertEqual(len(by_check(findings, check)), 1,
                             f'{check}: {[(f.severity, f.detail) for f in by_check(findings, check)]}')
        self.assertEqual([f.check for f in findings], ['C6', 'C1', 'C13', 'C13', 'C8', 'C2', 'C5', 'C7', 'C3', 'C4'])
        text = S.summary_text('fixture', findings, steps, meta, meta=dict(
            map_id=1, step_count=len(steps), matched=meta['matched'], near=meta['near'],
            missing=meta['missing'], optional=meta['optional']))
        self.assertIn('warn total:', text)

    def test_mysql_spawn_loader_requires_columns(self):
        calls = []
        def fake_query(cmd, sql):
            calls.append(sql)
            if 'SHOW COLUMNS FROM `creature_addon`' in sql:
                return [['guid'], ['PathId']]
            if sql.startswith('SHOW COLUMNS'):
                table = sql.split('`')[1]
                cols = {
                    'creature': ['guid', 'id', 'map', 'position_x', 'position_y', 'position_z', 'MovementType',
                                 'wander_distance', 'spawnDifficulties', 'npcflag', 'unit_flags'],
                    'creature_template': ['entry', 'npcflag', 'unit_flags'],
                    'creature_template_addon': ['entry', 'PathId'],
                    'waypoint_path_node': ['PathId', 'NodeId', 'PositionX', 'PositionY', 'PositionZ'],
                    'creature_formations': ['leaderGUID', 'memberGUID', 'groupAI'],
                    'pool_members': ['type', 'spawnId', 'poolSpawnId'],
                }[table]
                return [[c] for c in cols]
            if 'FROM `creature` c' in sql and 'creature_addon` a' not in sql:
                return [['1', '100', '1.0', '2.0', '3.0', '0', '0.0', '0', '0']]
            if 'creature_addon` a' in sql:
                return [['1', '900']]
            if 'waypoint_path_node' in sql:
                return [['900', '1', '1.0', '2.0', '3.0'], ['900', '2', '4.0', '5.0', '6.0']]
            if 'creature_formations' in sql:
                return [['1', '1', '3']]
            if 'pool_members' in sql:
                return [['1']]
            return []
        old_query = S._mysql_query
        S._mysql_query = fake_query
        try:
            spawns, paths, formations = S.load_spawns_mysql('mysql', 230, 1)
            self.assertEqual(spawns[0]['guid'], 1)
            self.assertEqual(spawns[0]['path'], 900)
            self.assertTrue(spawns[0]['pooled'])
            self.assertEqual(len(paths[900]), 2)
            self.assertEqual(formations, [(1, 1, 3)])
            self.assertIn("spawnDifficulties", calls[0] + ' '.join(calls))
            old_cols = S._mysql_columns
            S._mysql_columns = lambda cmd, table: {'guid'} if table == 'creature' else set()
            try:
                with self.assertRaises(SystemExit) as cm:
                    S.load_spawns_mysql('mysql', 230, 1)
                self.assertIn('creature is missing column', str(cm.exception))
            finally:
                S._mysql_columns = old_cols
        finally:
            S._mysql_query = old_query


class RangeAndWalkTests(unittest.TestCase):
    def stand_plan(self, unit_x, walk_spawns=()):
        steps = {
            (1, 0): step('move', 0, 0),
            (1, 1): step('move', 100, 0),                 # the stand
            (1, 2): step('pull', 100, 0, flags=STAND, entry=101),
        }
        units = [unit(1, 2, 0, 101, unit_x, 0), unit(1, 2, 1, 101, 100 + 10, 0)]
        spawns = [spawn(1, 101, unit_x, 0, 0), spawn(2, 101, 110, 0, 0)] + list(walk_spawns)
        return steps, units, spawns

    def test_range_hit_warn_and_quiet(self):
        for x, sev in ((134.0, 'hit'), (127.5, 'warn'), (126.0, None)):
            steps, units, spawns = self.stand_plan(x)
            findings, _ = run_scout(steps, units, spawns)
            got = [f.severity for f in by_check(findings, 'C8')]
            self.assertEqual(got, [sev] if sev else [], f'x={x}')

    def test_range_measures_from_the_move_before_the_stand(self):
        steps, units, spawns = self.stand_plan(120.0)
        steps[(1, 1)] = step('move', 90, 0)      # stand moved 10 yd back: unit now 30 yd away
        findings, _ = run_scout(steps, units, spawns)
        f = by_check(findings, 'C8')
        self.assertEqual(len(f), 1)
        self.assertAlmostEqual(f[0].value_yd, 30.0)

    def test_walk_passes_a_foreign_pack(self):
        steps, units, spawns = self.stand_plan(120.0, [spawn(50, 300, 50, 12, 0)])
        findings, _ = run_scout(steps, units, spawns)
        f = by_check(findings, 'C9')
        self.assertEqual([x.severity for x in f], ['hit'])
        self.assertAlmostEqual(f[0].value_yd, 12.0)
        # the row's own units, and a pack 25 yd off the line, stay quiet
        steps, units, spawns = self.stand_plan(120.0, [spawn(50, 300, 50, 25, 0)])
        findings, _ = run_scout(steps, units, spawns)
        self.assertEqual(by_check(findings, 'C9'), [])

    def test_walk_ignores_a_dead_pack(self):
        steps = {(0, 0): step('pull', 50, 12, entry=300), (1, 0): step('move', 0, 0), (1, 1): step('move', 100, 0),
                 (1, 2): step('pull', 100, 0, flags=STAND, entry=101)}
        units = [unit(0, 0, 0, 300, 50, 12), unit(1, 2, 0, 101, 120, 0)]
        spawns = [spawn(50, 300, 50, 12, 0), spawn(1, 101, 120, 0, 0)]
        findings, _ = run_scout(steps, units, spawns)
        self.assertEqual(by_check(findings, 'C9'), [])

    def test_walk_ignores_an_in_place_rest(self):
        steps, units, spawns = self.stand_plan(120.0, [spawn(50, 300, 50, 12, 0)])
        steps[1, 0] = step('move', 75, 0)
        steps[1, 3] = steps.pop((1, 2))
        steps[1, 2] = steps[1, 1]
        steps[1, 1] = step('rest', 0, 0)
        units = [dict(u, seq=3) for u in units]
        findings, _ = run_scout(steps, units, spawns)
        self.assertEqual(by_check(findings, 'C9'), [])

    def test_c4_is_off_by_default(self):
        steps = {(0, 0): step('move', 0, 0), (0, 1): step('rest', 10, 0)}
        spawns = [spawn(12, 104, 12, 0, 0, path=900)]
        paths = {900: [(1, 12.0, -50.0, 0.0), (2, 12.0, 50.0, 0.0)]}
        t = dict(S.DEFAULTS)
        t.update(assist_radius=10.0, radius_kills=False, ignore_entries=())
        findings, _ = S.scout('fixture', 1, steps, [], spawns, paths, [], t)
        self.assertEqual(by_check(findings, 'C4'), [])
        t['c4'] = True
        findings, _ = S.scout('fixture', 1, steps, [], spawns, paths, [], t)
        self.assertGreaterEqual(len(by_check(findings, 'C4')), 1)

class WanderTests(unittest.TestCase):
    """C10: a pull row names a standing pack and also a creature that walks far (Dire Maul West, row 0/77)."""

    SPEEDS = {'formations': [], 'wander': {}, 'speeds': {102: (1.0, 1.14286)}, 'paths': {}, 'delays': {}}

    # a walk round the pack, 5-57 yd out: almost all of it outside the 10 yd radius, all inside the 70 yd the run reads
    LAP = [(0.0, 5.0), (40.0, 5.0), (40.0, 40.0), (-40.0, 40.0), (-40.0, -40.0), (40.0, -40.0), (40.0, 5.0)]

    def lap(self, **row):
        steps, units, spawns, _ = self.plan(**row)
        return steps, units, spawns, {900: [(i + 1, x, y, 0.0) for i, (x, y) in enumerate(self.LAP)]}

    def plan(self, far=130.0, radius=10.0, home=(0.0, 5.0), **row):
        steps = {(0, 0): dict(step('pull', 0, 0, entry=101, radius=radius), entries='101,102', **row)}
        units = [unit(0, 0, 0, 101, 0, 0), unit(0, 0, 1, 101, 3, 0)]
        spawns = [spawn(1, 101, 0, 0, 0), spawn(2, 101, 3, 0, 0),
                  spawn(9, 102, home[0], home[1], 0, move=2, path=900)]
        paths = {900: [(1, home[0], home[1], 0.0), (2, 0.0, far, 0.0)]}
        return steps, units, spawns, paths

    def c10(self, steps, units, spawns, paths, formations=None, movement=None, **kw):
        findings, _ = run_scout(steps, units, spawns, paths, formations, c4=False,
                                movement=movement or self.SPEEDS, **kw)
        return by_check(findings, 'C10')

    def test_standing_pack_and_far_wanderer_is_a_hit(self):
        f = self.c10(*self.lap())
        self.assertEqual([(x.severity, x.leg, x.seq) for x in f], [('hit', 0, 0)])
        self.assertAlmostEqual(f[0].value_yd, 56.6, delta=0.2)      # farthest from the row point
        self.assertIn('round=160s', f[0].detail)                     # 400 yd at 2.5 yd/s
        self.assertIn('patrol_wait=none', f[0].detail)
        self.assertIn('9:102', f[0].spawns)

    def test_pooled_walker_cannot_turn_a_fixed_walker_into_a_hit(self):
        steps, units, spawns, paths = self.plan()
        spawns += [spawn(guid, 102, 0, 5, 0, move=2, path=900, pooled=True) for guid in (10, 11)]
        findings = self.c10(steps, units, spawns, paths)
        self.assertEqual({f.spawns: f.severity for f in findings}, {'9:102': 'warn', '10:102': 'pooled', '11:102': 'pooled'})
        t = S.wander_hits('fixture', steps, units, [], spawns, paths, [], self.SPEEDS)
        self.assertEqual(S.wander_table(t)[0]['severity'], 'warn')

    def test_walker_who_leaves_the_read_band_at_once_cannot_pause_the_run(self):
        # Straight out to 130 yd and back: away 96 s, with 20 s in the patrol band after the pack-clear margin.
        f = self.c10(*self.plan())
        self.assertEqual([x.severity for x in f], ['warn'])
        self.assertIn('away=96s', f[0].detail)
        self.assertIn('read=20s', f[0].detail)

    def test_delay_in_pack_clear_band_does_not_exhaust_patrol_wait(self):
        steps, units, spawns, _ = self.plan(patrol_wait_s=30)
        paths = {900: [(1, 0.0, 5.0, 0.0), (2, 0.0, 15.0, 0.0), (3, 0.0, 130.0, 0.0)]}
        movement = dict(self.SPEEDS, delays={900: {2: 60000}})
        for flags in (0, STAND):
            with self.subTest(flags=flags):
                steps[(0, 0)]['flags'] = flags
                f = self.c10(steps, units, spawns, paths, movement=movement)
                self.assertEqual([x.severity for x in f], ['warn'])
                self.assertIn('read=20s', f[0].detail)
                upper_path = {900: [paths[900][0], (2, 0.0, 15.0, 11.0), paths[900][2]]}
                f = self.c10(steps, units, spawns, upper_path, movement=movement)
                self.assertEqual([x.severity for x in f], ['hit'])

    def test_one_wait_clock_for_all_walkers_of_the_row(self):
        # Each counts for 20 s, but the step's wait adds up over all of them: four reach 80 s of the 60.
        steps, units, spawns, paths = self.plan()
        spawns += [spawn(guid, 102, 0, 5, 0, move=2, path=900) for guid in (10, 11, 12)]
        f = self.c10(steps, units, spawns, paths)
        self.assertEqual([x.severity for x in f], ['hit'] * 4)
        self.assertIn('row_read=80s', f[0].detail)

    def test_wanderer_in_the_packs_formation_is_fine(self):
        f = self.c10(*self.lap(), formations=[(1, 1, 3), (1, 9, 3)])
        self.assertEqual([x.severity for x in f], ['info'])
        self.assertIn('formation=yes', f[0].detail)

    def test_row_with_patrol_wait_longer_than_the_absence_is_only_a_warn(self):
        f = self.c10(*self.lap(patrol_wait_s=180))
        self.assertEqual([x.severity for x in f], ['warn'])
        self.assertIn('patrol_wait=180', f[0].detail)
        f = self.c10(*self.lap(patrol_wait_s=30))
        self.assertEqual([x.severity for x in f], ['hit'])

    def test_wanderer_inside_the_radius_is_quiet(self):
        # 30 yd from the pack's middle, but the row's 40 yd radius holds the whole walk
        self.assertEqual(self.c10(*self.plan(far=30.0, radius=40.0)), [])

    def test_short_walk_is_quiet(self):
        self.assertEqual(self.c10(*self.plan(far=20.0)), [])

    def test_wanderer_alone_has_no_standing_pack(self):
        steps, _units, spawns, paths = self.plan()
        steps[(0, 0)]['entries'] = '102'
        steps[(0, 0)]['entry'] = 102
        self.assertEqual(self.c10(steps, [], spawns[2:], paths), [])

    def test_entry_only_walker_spawned_far_whose_loop_passes_by_is_a_warn(self):
        steps, units, spawns, paths = self.plan(home=(0.0, 100.0))
        paths = {900: [(1, 0.0, 100.0, 0.0), (2, 0.0, 30.0, 0.0)]}
        f = self.c10(steps, units, spawns, paths)
        self.assertEqual([x.severity for x in f], ['warn'])      # the run waits, then goes on without him
        self.assertIn('named=entry', f[0].detail)
        # a loop that never comes within radius + 30 is not read at all
        paths = {900: [(1, 0.0, 100.0, 0.0), (2, 0.0, 60.0, 0.0)]}
        self.assertEqual(self.c10(steps, units, spawns, paths), [])

    def test_walker_from_elsewhere_is_read_only_30_yd_outside_the_radius(self):
        # The patrol band starts at 20 yd and ends at 40 yd on plain rows or 70 yd on stand-pull rows.
        steps, units, spawns, _ = self.plan(home=(0.0, 100.0))
        paths = {900: [(1, 0.0, 100.0, 0.0), (2, 0.0, 12.0, 0.0)]}
        f = self.c10(steps, units, spawns, paths)
        self.assertIn('read=8s', f[0].detail)
        steps[(0, 0)]['flags'] = STAND                           # a stand-pull row reads him to radius + 60
        f = self.c10(steps, units, spawns, paths)
        self.assertIn('read=20s', f[0].detail)

    def test_unit_rows_bind_their_entry_to_their_spawns(self):
        steps, units, spawns, paths = self.plan()
        units.append(unit(0, 0, 2, 102, 6, 0))
        spawns.append(spawn(8, 102, 6, 0, 0))      # the standing 102 the unit row names; the walker 9 is not the row's
        self.assertEqual(self.c10(steps, units, spawns, paths), [])

    def test_walker_killed_by_an_earlier_row_is_quiet(self):
        steps, units, spawns, paths = self.plan()
        steps[(0, 1)] = steps.pop((0, 0))
        for u in units:
            u['seq'] = 1
        steps[(0, 0)] = step('pull', 0, 130, entry=102, radius=5)
        units.append(unit(0, 0, 0, 102, 0, 5))     # an earlier row's own unit is the walker
        self.assertEqual(self.c10(steps, units, spawns, paths), [])

    def test_random_mover_needs_its_wander_distance(self):
        steps, units, spawns, _ = self.plan()
        spawns[2] = spawn(9, 102, 0, 5, 0, move=1)
        self.assertEqual(self.c10(steps, units, spawns, {}), [])
        movement = dict(self.SPEEDS, wander={9: 40.0})
        f = self.c10(steps, units, spawns, {}, movement=movement)
        self.assertEqual([x.severity for x in f], ['hit'])
        self.assertAlmostEqual(f[0].value_yd, 45.0)

    def test_follower_of_a_walking_leader_walks(self):
        steps, units, spawns, paths = self.lap()
        spawns[2] = spawn(9, 102, 0, 5, 0)                       # stands in the spawn list ...
        spawns.append(spawn(30, 103, 0, 8, 0, move=2, path=900))  # ... but follows this leader (groupAI 515)
        movement = dict(self.SPEEDS, formations=[(30, 30, 515), (30, 9, 515)])
        f = self.c10(steps, units, spawns, paths, movement=movement)
        self.assertEqual([x.severity for x in f], ['hit'])

    def test_follower_of_a_standing_leader_keeps_its_own_path(self):
        steps, units, spawns, paths = self.lap()
        spawns.append(spawn(30, 103, 0, 8, 0))                   # its formation leader stands
        movement = dict(self.SPEEDS, formations=[(30, 30, 515), (30, 9, 515)])
        f = self.c10(steps, units, spawns, paths, movement=movement)
        self.assertEqual([x.severity for x in f], ['hit'])

    def test_cli_wanderers_refuses_mysql_it_would_not_read(self):
        with tempfile.TemporaryDirectory() as d, self.assertRaises(SystemExit):
            S.main(['--wanderers', '--mysql', 'false', '--out', d])

    def test_no_speeds_means_no_round_time(self):
        movement = dict(self.SPEEDS, speeds={})
        f = self.c10(*self.lap(), movement=movement)
        self.assertEqual([x.severity for x in f], ['hit'])
        self.assertIn('round=unknown', f[0].detail)

    def test_movement_export_and_read(self):
        with tempfile.TemporaryDirectory() as d:
            fake = os.path.join(d, 'fake_mysql')
            with open(fake, 'w', encoding='utf-8') as f:
                f.write('#!/usr/bin/env python3\nimport sys\nq = sys.argv[-1]\n'
                        "rows = {'/*F*/': ['30\\t9\\t515'], '/*W*/': ['9\\t40'], '/*S*/': ['102\\t1\\t1.14286'],\n"
                        "        '/*P*/': ['900\\t0\\t1\\t0'], '/*D*/': ['900\\t2\\t5000']}\n"
                        'for tag, out in rows.items():\n'
                        '    if tag in q:\n'
                        "        print('\\n'.join(out))\n")
            os.chmod(fake, os.stat(fake).st_mode | stat.S_IXUSR)
            out = os.path.join(d, 'movement.tsv')
            S.export_movement(fake, [1], [900], out)
            m = S.read_movement_tsv(out)
        self.assertEqual(m['formations'], [(30, 9, 515)])
        self.assertEqual(m['wander'], {9: 40.0})
        self.assertEqual(m['speeds'], {102: (1.0, 1.14286)})
        self.assertEqual(m['paths'], {900: (0, 1, 0.0)})
        self.assertEqual(m['delays'], {900: {2: 5000}})

    WARNING = 'no movement data: C10 is not reliable, see --movement'

    def cli(self, d, out, *extra):
        dump = os.path.join(d, 'plan.sql')
        with open(dump, 'w', encoding='utf-8') as f:
            f.write("INSERT INTO `ai_dungeon_plan` (`plan`,`map`) VALUES\n('fx',1);\n"
                    "INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`flags`,"
                    "`entries`,`patrol_wait_s`) VALUES\n('fx',0,0,'pull',101,0,0,0,10,0,'101,102',NULL);\n"
                    "INSERT INTO `ai_dungeon_step_unit` (`plan`,`leg`,`seq`,`idx`,`entry`,`x`,`y`,`z`,`role`) VALUES\n"
                    "('fx',0,0,0,101,0,0,0,'pack');\n")
        with open(os.path.join(d, 'spawns-map1.tsv'), 'w', encoding='utf-8') as f:
            f.write('1\t101\t0\t0\t0\t0\tcreature\t0\n9\t102\t0\t5\t0\t2\tcreature\t900\n')
        with open(os.path.join(d, 'paths-map1.tsv'), 'w', encoding='utf-8') as f:
            f.write(''.join(f'900\t{i + 1}\t{x}\t{y}\t0\n' for i, (x, y) in enumerate(self.LAP)))
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            self.assertEqual(S.main(['--plan', 'fx', '--dump-plan', dump, '--tsv', d, '--out', out, *extra]), 0)
        return printed.getvalue().splitlines()

    @staticmethod
    def read(*parts):
        with open(os.path.join(*parts), encoding='utf-8') as f:
            return f.read().splitlines()

    def test_scout_without_movement_says_c10_is_not_reliable(self):
        with tempfile.TemporaryDirectory() as d:
            out = os.path.join(d, 'out')
            self.assertEqual(self.cli(d, out)[0], self.WARNING)
            self.assertEqual(self.read(out, 'fx-scout.txt')[0], self.WARNING)
            c10 = [line for line in self.read(out, 'fx-scout.tsv') if '\tC10\t' in line]
            self.assertEqual(len(c10), 1)
            self.assertIn('[no movement data]', c10[0])
            self.assertEqual(self.cli(d, out, '--wanderers')[0], self.WARNING)
            self.assertEqual(self.read(out, 'wanderers.md')[0], self.WARNING)
            head, row = self.read(out, 'wanderers.tsv')
            self.assertEqual(dict(zip(head.split('\t'), row.split('\t')))['movement'], 'none')

    def test_scout_with_movement_has_no_warning(self):
        with tempfile.TemporaryDirectory() as d:
            out, movement = os.path.join(d, 'out'), os.path.join(d, 'movement.tsv')
            with open(movement, 'w', encoding='utf-8') as f:
                f.write('S\t102\t1\t1.14286\n')
            printed = self.cli(d, out, '--movement', movement)
            self.assertNotIn(self.WARNING, printed)
            self.assertNotIn('[no movement data]', '\n'.join(self.read(out, 'fx-scout.tsv')))
            self.assertNotIn(self.WARNING, self.cli(d, out, '--movement', movement, '--wanderers'))
            head, row = self.read(out, 'wanderers.tsv')
            self.assertEqual(dict(zip(head.split('\t'), row.split('\t')))['movement'], 'yes')

    def test_cli_wanderers_writes_one_line_per_row_and_entry(self):
        with tempfile.TemporaryDirectory() as d:
            dump = os.path.join(d, 'plan.sql')
            with open(dump, 'w', encoding='utf-8') as f:
                f.write("INSERT INTO `ai_dungeon_plan` (`plan`,`map`) VALUES\n('fx',1);\n"
                        "INSERT INTO `ai_dungeon_step` (`plan`,`leg`,`seq`,`kind`,`entry`,`x`,`y`,`z`,`radius`,`flags`,"
                        "`entries`,`patrol_wait_s`) VALUES\n('fx',0,0,'pull',101,0,0,0,10,0,'101,102',NULL);\n"
                        "INSERT INTO `ai_dungeon_step_unit` (`plan`,`leg`,`seq`,`idx`,`entry`,`x`,`y`,`z`,`role`) VALUES\n"
                        "('fx',0,0,0,101,0,0,0,'pack');\n")
            with open(os.path.join(d, 'spawns-map1.tsv'), 'w', encoding='utf-8') as f:
                f.write('1\t101\t0\t0\t0\t0\tcreature\t0\n'
                        '9\t102\t0\t5\t0\t2\tcreature\t900\n'
                        '10\t102\t0\t6\t0\t2\tcreature\t900\n')
            with open(os.path.join(d, 'paths-map1.tsv'), 'w', encoding='utf-8') as f:
                f.write(''.join(f'900\t{i + 1}\t{x}\t{y}\t0\n' for i, (x, y) in enumerate(self.LAP)))
            out = os.path.join(d, 'out')
            self.assertEqual(S.main(['--wanderers', '--plan', 'fx', '--dump-plan', dump, '--tsv', d, '--out', out]), 0)
            with open(os.path.join(out, 'wanderers.tsv'), encoding='utf-8') as f:
                lines = f.read().splitlines()
            with open(os.path.join(out, 'wanderers.md'), encoding='utf-8') as f:
                md = f.read()
        self.assertEqual(len(lines), 2, lines)
        row = dict(zip(lines[0].split('\t'), lines[1].split('\t')))
        self.assertEqual((row['plan'], row['leg'], row['seq'], row['entry'], row['spawns'], row['severity']),
                         ('fx', '0', '0', '102', '2', 'hit'))
        self.assertIn('| fx | 0/0 |', md)


class C11Tests(unittest.TestCase):
    def setUp(self):
        self.steps = {(1, 4): dict(step('pull', 10, 0, radius=10), entries='101')}

    def c11(self, units=(), spawns=()):
        findings, _ = run_scout(self.steps, units, spawns)
        return by_check(findings, 'C11')

    def test_unit_row_with_no_fixed_spawn(self):
        units = [unit(1, 4, 0, 101, 10, 0), unit(1, 4, 1, 101, 11, 0)]
        findings = self.c11(units=units)
        self.assertEqual(len(findings), 1)
        f = findings[0]
        self.assertEqual((f.leg, f.seq, f.severity), (1, 4, 'info'))
        self.assertIn('unit rows', f.detail)
        self.assertIn('101', f.detail)
        self.assertIn('no fixed spawn', f.detail)
        self.steps[(1, 4)]['entries'] = '101,102'
        mixed = self.c11(units=units, spawns=[spawn(1, 102, 10, 0, 0)])
        self.assertEqual([g.severity for g in mixed], ['info'])

    def test_pull_can_pass_empty_before_targets_arrive(self):
        self.steps[(1, 3)] = step('wait_clear', 10, 0, radius=10)
        self.steps[(1, 2)] = step('wait_object', 10, 0, entry=900)
        findings = self.c11()
        self.assertEqual(len(findings), 1)
        f = findings[0]
        self.assertEqual((f.leg, f.seq, f.severity), (1, 4, 'info'))
        self.assertIn('no fixed spawn', f.detail)
        self.assertIn('may pass empty', f.detail)

    def test_boss_loader_refusals_are_not_reported(self):
        self.steps[(1, 3)] = step('move', 10, 0)
        for flag in (128, 1048576, 16777216, 67108864, 536870912, 2147483648):
            with self.subTest(flag=flag):
                self.steps[(1, 4)] = step('boss', 15, 0, flags=STAND | flag, entry=101)
                self.assertEqual(self.c11(), [])
        self.steps[(1, 4)]['flags'] = STAND
        self.assertEqual(self.c11(), [])

    def test_loot_immediately_before_pull_keeps_it_quiet(self):
        self.steps[(1, 2)] = step('move', 10, 0)
        self.steps[(1, 3)] = step('loot', 10, 0, entry=900)
        self.assertEqual(self.c11(), [])
        self.steps[(1, 1)] = self.steps[(1, 3)]
        self.steps[(1, 3)] = step('move', 10, 0)
        self.assertEqual(len(self.c11()), 1)

    def test_next_units_hold_for_same_targets_keeps_pull_quiet(self):
        hold = dict(step('hold', 10, 0), entries='101')
        self.steps[(1, 5)] = hold
        self.assertEqual(self.c11(), [])
        self.steps[(1, 4)]['entries'] = '101,102'
        self.assertEqual(len(self.c11()), 1)
        self.steps[(1, 4)]['entries'] = '101'
        for flag in (8, 16, 32768, 1073741824):
            with self.subTest(flag=flag):
                self.steps[(1, 5)] = dict(hold, flags=flag)
                self.assertEqual(len(self.c11()), 1)
        self.steps[(1, 5)] = step('move', 10, 0)
        self.steps[(1, 6)] = hold
        self.assertEqual(len(self.c11()), 1)

    def test_same_finding_is_reported_once_with_seq_list(self):
        self.steps[(1, 7)] = dict(self.steps[(1, 4)])
        self.steps[(2, 0)] = dict(self.steps[(1, 4)])
        self.steps[(1, 8)] = dict(self.steps[(1, 4)], entries='102')
        findings, meta = run_scout(self.steps, (), ())
        summary = S.summary_text('fixture', findings, self.steps, meta)
        self.assertIn('- C11: 2 (', summary)
        self.assertIn('leg 1 seq 4, 7; leg 2 seq 0', summary)
        self.assertTrue(summary.endswith('## Step ranges with no finding\n(none)\n'))
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, 'scout.tsv')
            S.write_tsv(path, findings)
            with open(path, encoding='utf-8') as f:
                rows = [line for line in f if '\tC11\t' in line]
        self.assertEqual(len(rows), 2)
        self.assertIn('leg 1 seq 4, 7; leg 2 seq 0', rows[0])

    def test_other_checks_hits_rank_above_c11_hints(self):
        findings, meta = run_scout(self.steps, (), ())
        for check in ('C10', 'C8', 'C9', 'C2'):
            findings.append(findings[0]._replace(check=check, severity='hit', margin=1.0))
        summary = S.summary_text('fixture', findings, self.steps, meta)
        ranked = [line.split()[8:10] for line in summary.splitlines() if line.startswith('- step ')]
        self.assertEqual(ranked, [['C10', 'hit'], ['C8', 'hit'], ['C9', 'hit'], ['C2', 'hit'], ['C11', 'info']])

    def test_fixed_spawn_keeps_pull_quiet(self):
        self.assertEqual(self.c11(spawns=[spawn(1, 101, 10, 0, 0)]), [])

    def test_fixed_targets_do_not_hide_unbound_targets(self):
        self.steps[(1, 4)]['entries'] = '101,102'
        spawns = [spawn(1, 101, 10, 0, 0)]
        f, = self.c11(spawns=spawns)
        self.assertIn('entries 102 have no fixed spawn or unit rows', f.detail)
        self.assertIn('may finish before these targets appear', f.detail)
        self.steps[(1, 5)] = dict(step('hold', 10, 0), entries='102')
        self.assertEqual(self.c11(spawns=spawns), [])

    def test_wait_before_pull_keeps_it_quiet(self):
        self.steps[(1, 3)] = step('move', 10, 0)
        attackable = S.FLAG_DONE_ATTACKABLE
        waits = [dict(step('hold', 10, 0), entries='101'), step('hold', 10, 0, flags=attackable, entry=101)]
        for wait in waits:
            with self.subTest(wait=wait):
                self.steps[(1, 2)] = wait
                self.assertEqual(self.c11(), [])
        self.steps[(1, 2)] = step('hold', 10, 0, flags=ALLIANCE | attackable, entry=101)
        self.assertEqual(len(self.c11()), 1)

    def test_unrelated_event_before_pull_does_not_hide_hint(self):
        self.steps[(1, 3)] = step('move', 10, 0)
        waits = [step('hold', 10, 0, flags=S.FLAG_DONE_DATA), step('hold', 10, 0, flags=S.FLAG_DONE_OBJECT, entry=900),
                 step('hold', 10, 0, flags=S.FLAG_DONE_ATTACKABLE, entry=900), step('wait_object', 10, 0, entry=900),
                 dict(step('open_proof', 10, 0, entry=900), entries='901'), step('use_item_at', 10, 0, entry=900)]
        for wait in waits:
            with self.subTest(wait=wait):
                self.steps[(1, 2)] = wait
                f, = self.c11()
                self.assertIn('entries 101 have no fixed spawn or unit rows', f.detail)

    def test_spawn_group_keeps_pull_quiet(self):
        units = [unit(1, 4, 0, 101, 10, 0)]
        self.assertEqual(self.c11(units=units, spawns=[spawn(1, 101, 10, 0, 0, pooled=True)]), [])
        self.assertEqual(len(self.c11(units=units)), 1)


if __name__ == '__main__':
    unittest.main()
