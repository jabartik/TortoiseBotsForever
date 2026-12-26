#!/usr/bin/env python3
"""Runner checks with small plans and a stand-in for the MySQL client."""
import contextlib
import csv
import io
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import plan_runners as R
import plan_scout as S
from test_plan_scout import spawn, step, unit


class PlanRunners(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory(dir=HERE)
        self.addCleanup(directory.cleanup)
        self.directory = Path(directory.name)
        self.steps, self.units, self.spawns = {}, [], []
        self.runners = {('entry', 101)}
        self.overrides = set()
        self.pull(1, 0, 0)
        self.pull(2, 29.9, 0)

    def pull(self, seq, x, y, z=0, flags=0, entry=None):
        if entry is None:
            entry = 100 + seq
        self.steps[0, seq] = step('pull', x, y, z, flags=flags)
        self.units.append(unit(0, seq, 0, entry, x, y, z))
        self.spawns.append(spawn(seq, entry, x, y, z))

    def findings(self, faction='horde'):
        return list(R.runner_findings('fixture', self.steps, self.units, self.spawns, (),
                                      faction, self.runners, self.overrides))

    def test_entry_and_distance_limits(self):
        self.pull(3, -30.1, 0)
        self.pull(4, 0, 35.1)
        row, info = self.findings()
        self.assertEqual((row['plan'], row['leg'], row['seq'], row['step']), ('fixture', 0, 1, 0))
        self.assertEqual((row['severity'], row['fleeing_entries'], row['group_entries']), ('hit', '101', '102'))
        self.assertEqual((row['distance_yd'], row['group_step']), (29.9, 1))
        self.assertEqual((info['severity'], info['distance_yd'], info['group_step']), ('info', 30.1, 2))

    def test_spawn_override_without_flee_replaces_entry(self):
        self.overrides.add(1)
        self.assertEqual(self.findings(), [])
        self.runners.add(('spawn', 1))
        self.assertEqual(len(self.findings()), 1)

    def test_stand_uses_firing_point_and_reports_home_only_groups(self):
        self.steps[0, 0] = step('move', -50, 0)
        self.steps[0, 1]['flags'] = S.FLAG_STAND_PULL
        self.pull(3, -70, 0)
        info, hit = self.findings()
        self.assertEqual((info['severity'], info['distance_yd'], info['group_step']), ('info', 29.9, 2))
        self.assertEqual((hit['severity'], hit['distance_yd'], hit['group_step']), ('hit', 20, 3))
        self.assertEqual(hit['fight_place'], '-50.00,0.00,0.00')

    def test_fight_back_uses_row_before_the_stand(self):
        self.steps[0, -1] = step('rest', -50, 0)
        self.steps[0, 0] = step('move', -90, 0)
        self.steps[0, 1]['flags'] = S.FLAG_STAND_PULL | 67108864
        self.pull(3, -62, 0)
        rows = self.findings()
        self.assertEqual([(row['severity'], row['fight_place'], row['distance_yd']) for row in rows],
                         [('info', '-50.00,0.00,0.00', 29.9), ('hit', '-50.00,0.00,0.00', 12)])

    def test_dead_group_is_gone_and_other_floor_ranks_last(self):
        self.pull(0, -25, 0)
        self.pull(3, 0, 15, 8.1)
        self.pull(4, 0, -25, 8)
        rows = sorted(self.findings(), key=R.finding_order)
        self.assertEqual([(row['group_entries'], row['floor']) for row in rows],
                         [('104', ''), ('102', ''), ('103', 'other floor')])

    def test_chain_of_three_counts_enemies_and_uses_nearest_spawn(self):
        self.pull(3, 55, 0)
        self.units.append(unit(0, 2, 1, 104, 27, 0))
        self.spawns.append(spawn(4, 104, 27, 0, 0, caster='1'))
        self.runners.add(('entry', 102))
        self.spawns[0].update(rank='1', caster='0')
        rows = self.findings()
        first, = (row for row in rows if row['step'] == 0)
        self.assertEqual((first['distance_yd'], first['group_spawn']), (27, 2))
        self.assertEqual((first['enemies'], first['group_enemies']), (1, 2))
        self.assertEqual((first['elites'], first['casters'], first['group_elites'], first['group_casters']),
                         (1, 0, '?', '?'))
        self.assertEqual((first['chain_length'], first['chain_enemies']), (3, 4))

    def test_ring_never_fetches_a_group_twice(self):
        hits = {1: {2}, 2: {3}, 3: {1}}
        self.assertEqual(R.longest_chain(1, hits, {1: 2, 2: 3, 3: 4}), (3, 9))

    def test_chain_stops_when_the_fetched_group_has_only_a_home_warning(self):
        self.steps[0, 3] = step('move', 100, 0)
        self.pull(4, 48, 0, flags=S.FLAG_STAND_PULL)
        self.pull(5, 70, 0)
        self.pull(6, 92, 0, 9)
        self.runners.update({('entry', 102), ('entry', 104), ('entry', 105)})
        first, = (row for row in self.findings() if row['step'] == 0)
        self.assertEqual((first['chain_length'], first['chain_enemies']), (3, 3))

    def test_spawn_metadata_overrides_template_and_missing_values_are_unknown(self):
        self.runner_export()
        (self.directory / 'creature-templates.tsv').write_text(
            'entry\trank\tcaster\n101\t1\t1\n102\t4\t1\n', encoding='utf-8')
        (self.directory / 'spawns-map1.tsv').write_text(
            '# Columns: guid entry x y z movetype kind path wander rank caster\n'
            '1\t101\t0\t0\t0\t0\tcreature\t0\t\t0\t\n'
            '2\t102\t29.9\t0\t0\t0\tcreature\t0\n', encoding='utf-8')
        self.spawns = S.read_spawns_tsv(self.directory, 1)
        report = self.directory / 'report.tsv'
        self.assertEqual(self.run_report('--write-known', '--accept-new', '--tsv-out', str(report))[0], 0)
        with report.open(encoding='utf-8') as file:
            row, = csv.DictReader(file, delimiter='\t')
        self.assertEqual((row['elites'], row['casters'], row['group_elites'], row['group_casters']),
                         ('0', '1', '0', '1'))

    def run_report(self, *args, stderr=None):
        output = io.StringIO()
        with (patch.object(S, 'DATA', self.directory),
              patch.object(S, 'load_plan_migrations', return_value=('fixture', 1, self.steps, self.units)),
              patch.object(S, 'read_spawns_tsv', return_value=self.spawns),
              patch.object(S, 'read_formations_tsv', return_value=[]),
              contextlib.redirect_stdout(output), contextlib.redirect_stderr(stderr if stderr is not None else output)):
            result = R.main(['--plan', 'fixture', *args])
        return result, output.getvalue()

    def runner_export(self):
        (self.directory / 'runners.tsv').write_text('kind\tid\thealth_pct\nentry\t101\t15\n', encoding='utf-8')
        (self.directory / 'runner-spawn-overrides.tsv').write_text('id\n', encoding='utf-8')

    def test_top_limits_display_only(self):
        self.runner_export()
        self.pull(3, -25, 0)
        report = self.directory / 'report.tsv'
        result, output = self.run_report('--write-known', '--accept-new', '--top', '1', '--tsv-out', str(report))
        self.assertEqual(result, 0)
        self.assertIn('1 more', output)
        self.assertIn('\t103\t25.00\t', output)
        self.assertNotIn('\t102\t29.90\t', output)
        self.assertEqual(len(report.read_text(encoding='utf-8').splitlines()), 3)

    def test_pinned_spawns_keep_rank_after_a_row_is_inserted(self):
        self.runner_export()
        self.pull(3, -25, 0)
        with patch.object(R, 'WIPE_AREA_PAIRS', {('fixture', 1, 2)}):
            for seq in (1, 2):
                with self.subTest(seq=seq):
                    result, output = self.run_report('--write-known', '--accept-new', '--top', '1')
                    self.assertEqual(result, 0)
                    rows = list(csv.DictReader(output.splitlines()[:2], delimiter='\t'))
                    self.assertEqual([(row['seq'], row['group_spawn']) for row in rows], [(str(seq), '2')])
                    self.assertNotIn('pinned place not found', output)
                if seq == 1:
                    for old in (3, 2, 1):
                        self.steps[0, old + 1] = self.steps.pop((0, old))
                    for member in self.units:
                        member['seq'] += 1
                    self.steps[0, 1] = step('move', 0, 0)

    def test_missing_pinned_spawn_warns_once(self):
        self.runner_export()
        with patch.object(R, 'WIPE_AREA_PAIRS', {('fixture', 1, 2), ('other_plan', 1, 2)}):
            self.assertEqual(self.run_report('--write-known', '--accept-new')[0], 0)
            self.spawns.pop()
            errors = io.StringIO()
            result, _ = self.run_report(stderr=errors)
        self.assertEqual(result, 0)
        self.assertEqual([line for line in errors.getvalue().splitlines() if line.startswith('pinned place')],
                         ['pinned place not found: fixture 1 -> 2'])

    def test_known_moves_and_keeps_better_distance_until_accepted(self):
        self.runner_export()
        known = self.directory / 'runners-known.tsv'
        self.assertEqual(self.run_report('--write-known', '--accept-new')[0], 0)
        self.steps[0, 3] = self.steps.pop((0, 1))
        self.units[0]['seq'] = 3
        self.steps[0, 4] = self.steps.pop((0, 2))
        self.units[1]['seq'] = 4
        result, output = self.run_report()
        self.assertEqual(result, 0)
        self.assertNotIn('NEW\t', output)
        self.assertNotIn('GONE\t', output)
        self.units[1]['x'] = self.spawns[1]['x'] = 27.9
        result, output = self.run_report('--write-known')
        self.assertEqual(result, 1)
        self.assertIn('WORSE\t', output)
        self.assertIn('3\t2\t29.90', known.read_text(encoding='utf-8'))
        self.pull(5, -28, 0)
        result, output = self.run_report('--write-known')
        self.assertEqual(result, 1)
        self.assertIn('NEW\t', output)
        self.assertNotIn('\t5\t28.00', known.read_text(encoding='utf-8'))
        self.assertEqual(self.run_report('--write-known', '--accept-new')[0], 0)
        self.assertEqual(self.run_report()[0], 0)
        self.spawns.pop()
        result, output = self.run_report()
        self.assertEqual(result, 0)
        self.assertIn('GONE\t', output)

    def test_faction_filters_pulls_and_simulated_deaths(self):
        self.pull(0, 30, 0, flags=S.FLAG_HORDE)
        self.assertEqual(self.findings(), [])
        row, = self.findings('alliance')
        self.assertEqual((row['group_step'], row['group_entries']), (2, '100,102'))
        self.steps[0, 1]['flags'] = S.FLAG_ALLIANCE
        self.assertEqual(self.findings(), [])
        self.assertEqual(self.findings('alliance'), [row])

    @classmethod
    def shipped_blackrock_depths(cls):
        plan, map_id, steps, units = S.load_plan_migrations('blackrock_depths')
        spawns = S.read_spawns_tsv(S.DATA, map_id)
        formations = S.read_formations_tsv(S.DATA, map_id)
        runners, overrides = R.read_runners(Path(S.DATA))
        return list(R.runner_findings(plan, steps, units, spawns, formations, 'horde', runners, overrides))

    def test_shipped_blackrock_depths_steps_586_to_588(self):
        rows = {(r['step'], r['group_step']): r for r in self.shipped_blackrock_depths()}
        # The passing run's route (2026_12_26_04) swapped pulls 586 and 587: the big pack is pulled first.
        hit = rows[586, 587]
        self.assertEqual(hit['severity'], 'hit')
        self.assertEqual(round(hit['distance_yd'], 1), 24.7)
        info = rows[586, 588]
        self.assertEqual(info['severity'], 'info')
        self.assertEqual(round(info['distance_yd'], 1), 32.0)
        after = rows[587, 588]
        self.assertEqual(after['severity'], 'hit')
        self.assertEqual(round(after['distance_yd'], 1), 15.2)
        self.assertEqual(rows[588, 589]['severity'], 'hit')

    def test_shipped_blackrock_depths_steps_586_to_588_rank_in_top_five(self):
        top = sorted(self.shipped_blackrock_depths(), key=R.finding_order)[:5]
        self.assertTrue({586, 587, 588} <= {row['step'] for row in top}, top)
        # Each pull of the wipe area with the group of the next pull.
        self.assertTrue({(586, 587), (587, 588), (588, 589)} <= {(row['step'], row['group_step']) for row in top}, top)

    def test_missing_file_explains_export(self):
        stderr = io.StringIO()
        with (patch.object(S, 'DATA', self.directory), contextlib.redirect_stderr(stderr),
              self.assertRaises(SystemExit) as error):
            R.main(['--plan', 'fixture'])
        self.assertEqual(error.exception.code, 2)
        self.assertIn('runners.tsv', stderr.getvalue())
        self.assertIn('--export-from', stderr.getvalue())

    def test_export_and_tsv_report(self):
        checker = self.directory / 'mysql.py'
        checker.write_text(
            'import sys\n'
            'assert sys.argv[1:4] == ["-B", "-N", "-e"]\n'
            'query = sys.argv[4]\n'
            'assert query.startswith("SELECT") and ";" not in query\n'
            'assert query.count("source_type = 0") == 2 and "action_type = 25" in query\n'
            'assert "event_type = 2" in query and "event_param2" in query\n'
            'print("entry", 101, 15, sep="\\t")\n'
            'print("spawn", 7, "", sep="\\t")\n'
            'print("override", 7, "", sep="\\t")\n'
            'print("override", 8, "", sep="\\t")\n',
            encoding='utf-8')
        report = self.directory / 'findings.tsv'
        output = io.StringIO()
        with (patch.object(S, 'DATA', self.directory),
              patch.object(S, 'load_plan_migrations', return_value=('fixture', 1, self.steps, self.units)),
              patch.object(S, 'read_spawns_tsv', return_value=self.spawns),
              patch.object(S, 'read_formations_tsv', return_value=[]),
              patch.object(R, 'shipped', return_value={'fixture': (None, 1)}),
              contextlib.redirect_stdout(output)):
            self.assertEqual(R.main(['--export-from', f'"{sys.executable}" "{checker}"']), 0)
            self.assertEqual(R.main(['--all', '--faction', 'alliance', '--tsv-out', str(report),
                                     '--write-known', '--accept-new']), 0)
        self.assertEqual((self.directory / 'runners.tsv').read_text(), 'kind\tid\thealth_pct\nentry\t101\t15\nspawn\t7\t\n')
        self.assertEqual((self.directory / 'runner-spawn-overrides.tsv').read_text(), 'id\n7\n8\n')
        with report.open(encoding='utf-8') as findings:
            row, = csv.DictReader(findings, delimiter='\t')
        self.assertEqual((row['severity'], row['distance_yd']), ('hit', '29.90'))
        self.assertIn('fixture: 1 hit', output.getvalue())


if __name__ == '__main__':
    unittest.main()
