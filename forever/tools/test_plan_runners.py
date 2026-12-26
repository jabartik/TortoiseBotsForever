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

    def test_dead_group_and_other_floor_are_gone(self):
        self.pull(0, -25, 0)
        self.pull(3, 0, 25, 6.1)
        row, = self.findings()
        self.assertEqual(row['group_entries'], '102')

    def test_faction_filters_pulls_and_simulated_deaths(self):
        self.pull(0, 30, 0, flags=S.FLAG_HORDE)
        self.assertEqual(self.findings(), [])
        row, = self.findings('alliance')
        self.assertEqual((row['group_step'], row['group_entries']), (2, '100,102'))
        self.steps[0, 1]['flags'] = S.FLAG_ALLIANCE
        self.assertEqual(self.findings(), [])
        self.assertEqual(self.findings('alliance'), [row])

    def test_shipped_blackrock_depths_steps_586_to_588(self):
        plan, map_id, steps, units = S.load_plan_migrations('blackrock_depths')
        spawns = S.read_spawns_tsv(S.DATA, map_id)
        formations = S.read_formations_tsv(S.DATA, map_id)
        runners = {('entry', entry) for entry in (8896, 8914, 8913, 8894, 8897)}
        rows = {(r['step'], r['group_step']): r for r in
                R.runner_findings(plan, steps, units, spawns, formations, 'horde', runners, set())}
        hit = rows[586, 587]
        self.assertEqual(hit['severity'], 'hit')
        self.assertEqual(round(hit['distance_yd'], 1), 24.7)
        info = rows[587, 588]
        self.assertEqual(info['severity'], 'info')
        self.assertEqual(round(info['distance_yd'], 1), 32.0)
        self.assertEqual(rows[588, 589]['severity'], 'hit')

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
            self.assertEqual(R.main(['--all', '--faction', 'alliance', '--tsv-out', str(report)]), 0)
        self.assertEqual((self.directory / 'runners.tsv').read_text(), 'kind\tid\thealth_pct\nentry\t101\t15\nspawn\t7\t\n')
        self.assertEqual((self.directory / 'runner-spawn-overrides.tsv').read_text(), 'id\n7\n8\n')
        with report.open(encoding='utf-8') as findings:
            row, = csv.DictReader(findings, delimiter='\t')
        self.assertEqual((row['severity'], row['distance_yd']), ('hit', '29.90'))
        self.assertIn('fixture: 1 hit', output.getvalue())


if __name__ == '__main__':
    unittest.main()
