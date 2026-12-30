#!/usr/bin/env python3
"""Offline far-walker audit checks with a small route and core tree."""
import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plan_far_walkers as F
import plan_doors as D
import plan_scout as S
from plan_doors import CoreScripts
from test_plan_scout import spawn, step, unit


class FarWalkers(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.core = Path(tmp.name)
        scripts = self.core / 'src/server/scripts/Custom/Classic/instances'
        for directory, map_id in (('fixture', 999), ('other', 1000)):
            folder = scripts / directory
            folder.mkdir(parents=True)
            (folder / 'instance.cpp').write_text(f'InstanceMapScript("fixture", {map_id}) {{}}\n', encoding='utf-8')
        (scripts / 'fixture/creature.cpp').write_text(
            'enum Entries { NPC_WALKER = 0x2BC, NPC_BOSS = 701 };\n'
            'void OnUnitDeath() { SetData(NPC_WALKER, DONE); }\n'
            'constexpr ClassicDungeonBossEntry Bosses[] = { { DATA_BOSS, NPC_BOSS } };\n'
            'RegisterCreatureAI(fixture_creature);\n', encoding='utf-8')
        (scripts / 'other/other.cpp').write_text('enum Entries { NPC_OTHER = 702 };\n', encoding='utf-8')
        self.rows = {(0, 0): step('pull', 0, 0, entry=700, radius=10)}
        self.spawns = [spawn(10, 700, 0, 0, 0, move=2, path=10)]
        self.paths = {10: [(0, 0, 0, 0), (1, 60, 0, 0)]}

    def audit(self, units=(), formations=(), **kwargs):
        return F.audit('fixture', 999, self.rows, units, self.spawns, self.paths, formations, **kwargs)

    def test_shipped_metadata_with_route_upgrade_migrations(self):
        bosses, kill_first = F.load_shipped_metadata(F.ROOT / 'forever/sql/world')
        self.assertIn(11502, bosses[409])
        self.assertIn('molten_core', kill_first)

    def test_script_names_the_file_and_missing_core_is_unknown(self):
        [row] = self.audit(core=CoreScripts(self.core))
        self.assertEqual((row['spawn'], row['far_yd'], row['verdict']), (10, 60, 'script'))
        self.assertTrue(row['reason'].endswith('fixture/creature.cpp'))
        self.assertEqual(self.audit()[0]['verdict'], 'unknown')

    def test_free_when_entry_only_appears_in_another_map(self):
        self.spawns[0]['entry'] = self.rows[(0, 0)]['entry'] = 702
        self.assertEqual(self.audit(core=CoreScripts(self.core))[0]['verdict'], 'free')

    def test_mysql_script_binding_for_a_creature(self):
        self.spawns[0]['entry'] = self.rows[(0, 0)]['entry'] = 702
        core = CoreScripts(self.core, {'fixture_creature': [(702, '', 'creature'), (703, '', 'gameobject')]})
        self.assertEqual(self.audit(core=core)[0]['verdict'], 'script')
        self.spawns[0]['entry'] = self.rows[(0, 0)]['entry'] = 703
        self.assertEqual(self.audit(core=core)[0]['verdict'], 'free')

    def test_kept_reasons_with_plan_data(self):
        for reason, kwargs in (
            ('boss table', {'boss_entries': {700}}),
            ('kill-first', {'kill_first': {700}}),
            ('needed loot', {'needs': [{'leg': 1, 'item': 400}], 'loot': {400: {700}}}),
        ):
            with self.subTest(reason=reason):
                [row] = self.audit(**kwargs)
                self.assertEqual(row['verdict'], 'kept')
                self.assertIn(reason, row['reason'])

    def test_boss_row_and_core_boss_table_take_precedence(self):
        self.rows[(0, 2)] = dict(step('boss', 100, 0), entries='700')
        self.assertIn('boss row', self.audit(core=CoreScripts(self.core))[0]['reason'])
        self.rows[(0, 0)]['kind'] = 'boss'
        self.assertEqual(self.audit(), [])
        self.rows[(0, 0)] = step('pull', 0, 0, entry=701, radius=10)
        self.spawns[0]['entry'] = 701
        [row] = self.audit(core=CoreScripts(self.core))
        self.assertEqual(row['verdict'], 'kept')
        self.assertIn('boss table', row['reason'])

    def test_gate_before_next_fight_and_faction(self):
        self.rows[(1, 0)] = step('open_proof', 150, 0, flags=S.FLAG_HORDE)
        self.rows[(1, 1)] = step('pull', 160, 0, entry=800)
        self.assertIn('gate before next fight', self.audit()[0]['reason'])
        self.assertEqual(self.audit(faction='alliance')[0]['verdict'], 'unknown')
        self.rows[(0, 1)] = step('pull', 110, 0, entry=800)
        self.assertEqual(self.audit()[0]['verdict'], 'unknown')

    def test_nearby_hold_uses_loaded_default_radius(self):
        self.rows[(0, 1)] = step('hold', 39, 0)
        self.assertIn('nearby hold', self.audit()[0]['reason'])

    def test_no_defer_and_later_named_row(self):
        self.rows[(0, 0)]['flags'] = F.NO_DEFER
        self.assertEqual(self.audit()[0]['reason'], 'row cannot be deferred')
        self.rows[(0, 0)]['flags'] = 0
        self.rows[(1, 0)] = step('gossip', 150, 0, entry=700)
        self.assertIn('named by later gossip', self.audit()[0]['reason'])

    def test_standing_partner_does_not_hide_scripted_walker(self):
        self.rows[(0, 0)]['entries'] = '701'
        self.spawns.append(spawn(11, 701, 3, 0, 0))
        [row] = self.audit(core=CoreScripts(self.core))
        self.assertEqual((row['entry'], row['verdict']), (700, 'script'))
        self.assertEqual(self.audit()[0]['verdict'], 'unknown')

    def test_core_without_map_sources_is_unknown(self):
        [row] = F.audit('fixture', 1001, self.rows, (), self.spawns, self.paths, (), core=CoreScripts(self.core))
        self.assertEqual((row['verdict'], row['reason']), ('unknown', 'no core sources found for map 1001'))

    def test_later_row_owns_its_walker_once(self):
        self.rows[(0, 1)] = step('pull', 40, 0, entry=700, radius=10)
        self.spawns[0]['x'] = 40
        for units in ([], [unit(0, 1, 0, 700, 40, 0)]):
            with self.subTest(units=units):
                [row] = self.audit(units=units)
                self.assertEqual((row['leg'], row['seq'], row['step'], row['spawn']), (0, 1, 1, 10))

    def test_formation_follower_uses_leaders_path(self):
        self.spawns[0] = spawn(10, 700, 0, 0, 0)
        self.spawns.append(spawn(11, 701, 0, 0, 0, move=2, path=10))
        [row] = self.audit(formations=[(11, 10, S.FORMATION_FOLLOW)])
        self.assertEqual((row['entry'], row['spawn'], row['far_yd']), (700, 10, 60))

    def test_cli_summary_counts_unresolved_walkers(self):
        self.rows[(0, 0)]['entries'] = '702'
        self.spawns.append(spawn(11, 702, 3, 0, 0, move=2, path=10))
        summary = io.StringIO()
        with patch.object(F, 'load_plan_migrations', return_value=('fixture', 999, self.rows, [])), \
                patch.object(F, 'load_shipped_metadata', return_value=({}, {})), \
                patch.object(F, 'load_leg_needs', return_value=[]), \
                patch.object(F, 'read_spawns_tsv', return_value=self.spawns), \
                patch.object(F, 'read_paths_tsv', return_value=self.paths), \
                patch.object(F, 'read_formations_tsv', return_value=[]), \
                patch.object(F, 'load_spawns_mysql', return_value=(self.spawns, self.paths, [])), \
                patch.object(F, 'load_loot_mysql', return_value={}), \
                patch.object(D, '_mysql_query') as query, contextlib.redirect_stdout(summary):
            F.main(['--plan', 'fixture'])
            F.main(['--plan', 'fixture', '--core', str(self.core)])
            self.spawns[0]['entry'] = self.rows[(0, 0)]['entry'] = 702
            self.rows[(0, 0)]['entries'] = ''
            F.main(['--plan', 'fixture', '--core', str(self.core)])
            query.side_effect = SystemExit('query failed')
            F.main(['--plan', 'fixture', '--core', str(self.core), '--mysql', 'fixture'])
            query.side_effect = None
            query.return_value = [('creature', '702', '', 'fixture_creature')]
            F.main(['--plan', 'fixture', '--core', str(self.core), '--mysql', 'fixture'])
            self.rows[(0, 0)]['flags'] = F.NO_DEFER
            F.main(['--plan', 'fixture'])
        unknown, scripted, free, failed, bound, kept = [
            line.split('\t', 2)[-1] for line in summary.getvalue().splitlines() if line.startswith('# ')]
        read = '(read: rows, spawns, paths; not read: '
        no_mysql = read + 'script bindings, smart_scripts)'
        self.assertEqual(unknown, 'not proven: script 0, unknown 2, free 0; entries 700, 702 '
                         + read + 'core sources, script bindings, smart_scripts)')
        self.assertEqual(scripted, 'not proven: script 1, unknown 0, free 1; entries 700, 702 ' + no_mysql)
        self.assertEqual(free, 'not proven: script 0, unknown 0, free 2; entries 702 ' + no_mysql)
        self.assertEqual(failed, free)
        self.assertEqual(bound, 'not proven: script 2, unknown 0, free 0; entries 702 ' + read + 'smart_scripts)')
        self.assertEqual(kept, 'no walker found that would be left '
                         + read + 'core sources, script bindings, smart_scripts)')


if __name__ == '__main__':
    unittest.main()
