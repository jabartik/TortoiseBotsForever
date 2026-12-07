"""Opt-in dev baseline requirements; no network, credentials, or game process."""
import argparse
import contextlib
import csv
import io
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sampler
import score
from dungeon_catalog import DUNGEONS_EXTENDED, DEV_BASELINE_REVISION, dev_baselines
from test_dungeon_catalog import FakeTransport

# Exact dev boss order, independently listed rather than derived from exclusions.
BASELINES = {
    'mara_orange': ('Noxxion Razorlash Landslide Gizlock Rotgrip Theradras', [0,1,5,2,6,7], {'Celebras'}),
    'brd': ('Gerstahn Grebmar Baelgar Angerforge Argelmach Incendius Fineous Flamelash Magmus Thaurissan', [0,2,8,9,10,5,7,16,18,20], {'Plugger','Phalanx','Seven'}),
    'lbrs': ('Omokk Voshgajin Voone Smolderweb Zigris Halycon Wyrmthalak', [0,1,2,3,5,6,8], {'Gizrul'}),
    'strat_live': ('Galford Balnazzar Willey', [4,5,3], {'Timmy'}),
    'strat_ud': ('Barthilas Nerubenkan Maleki Anastari Rivendare', [10,8,9,7,12], {'Ramstein'}),
    'scholo': ('Malicia Ravenian Polkelt Illucia Jandice Rattlegore Vectus Ras Krastinov Alexei', [7,10,9,12,1,2,4,6,8,11], {'Gandling'}),
}


class DevBaselines(unittest.TestCase):
    def check_baseline(self, key, expected):
        names, ids, omitted = expected
        alias = key + '_dev'
        spec = sampler.DUNGEONS[alias]
        default = sampler.DUNGEONS[key]
        self.assertEqual([b[0] for b in spec['bosses']], names.split())
        self.assertEqual([spec['encounter_ids'][b[0]] for b in spec['bosses']], ids)
        self.assertEqual(spec['final'], names.split()[-1])
        self.assertEqual(spec['baseline_revision'], DEV_BASELINE_REVISION)
        self.assertEqual(spec['map'], default['map'])
        self.assertTrue(omitted <= {b[0] for b in spec['optional']})
        self.assertTrue(omitted <= {b[0] for b in default['bosses']})
        self.assertEqual(dict(sampler.polled_encounters(spec)), dict(sampler.polled_encounters(default)))
        polls = sampler.polled_encounters(spec)
        self.assertEqual(len(polls), len({n for n, _ in polls}))
        for side in ('a','b'):
            transport = FakeTransport(spec['map'])
            args = argparse.Namespace(side=side, dungeon=alias, members='Tank', tank='Tank', tag='baseline fixture')
            row, errors = sampler.sample(args, transport, 0)
            self.assertEqual(errors, [])
            self.assertEqual(transport.commands[1:], [f'.instance getbossstate {i} Tank' for _,i in polls])
            self.assertEqual(row['map'], spec['map'])
        # The SAME capture clears only the explicit dev baseline when the extra
        # reviewed-fix requirements remain alive. No scorer formula changes.
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'capture.csv')
            with open(path,'w',newline='') as f:
                writer=csv.DictWriter(f,fieldnames=sampler.make_header(['Tank'],[n for n,_ in polls]))
                writer.writeheader()
                for t in (0,20):
                    row=dict(time_utc='',elapsed_s=t,map=spec['map'],tag=alias,Tank_x=1,Tank_y=2,Tank_z=3,Tank_alive=1,Tank_combat=1)
                    row.update({n+'_alive': 0 if t==20 and n in names.split() else 1 for n,_ in polls})
                    writer.writerow(row)
            result=score.score(path,alias)
            self.assertTrue(result['cleared'])
            self.assertEqual(result['clear_time_s'],20)
            self.assertEqual(result['bosses_killed'],len(ids))
            self.assertEqual(result['dungeon'],alias)
            self.assertFalse(score.score(path,key)['cleared'])

    def test_default_catalogue_and_fresh_profiles_are_independent(self):
        for key, source in DUNGEONS_EXTENDED.items():
            for field in ('bosses','optional','final','name','map'):
                self.assertEqual(sampler.DUNGEONS[key][field],source[field])
        profiles=dev_baselines()
        profiles['scholo_dev']['bosses'].clear()
        profiles['scholo_dev']['optional'].clear()
        self.assertEqual(len(dev_baselines()['scholo_dev']['bosses']),10)
        self.assertEqual(len(sampler.DUNGEONS['scholo']['bosses']),11)

    def test_dev_aliases_are_explicit_cli_choices_in_both_tools(self):
        for module in (sampler,score):
            with self.subTest(tool=module.__name__), contextlib.redirect_stdout(io.StringIO()) as output:
                with self.assertRaises(SystemExit) as exit:
                    module.main(['--help'])
                self.assertEqual(exit.exception.code,0)
                for key in BASELINES:
                    self.assertIn(key+'_dev',output.getvalue())

    def test_demoted_boss_failure_is_optional_only_in_selected_baseline(self):
        for key, (_,_,omitted) in BASELINES.items():
            for label in omitted:
                index=sampler.DUNGEONS[key]['encounter_ids'][label]
                args=argparse.Namespace(side='a',dungeon=key+'_dev',members='Tank',tank='Tank',tag='')
                warnings=[]
                row, errors=sampler.sample(args,FakeTransport(sampler.DUNGEONS[key]['map'],unknown=index),0,warnings)
                self.assertEqual(errors,[])
                self.assertEqual(row[label+'_alive'],-1)
                self.assertTrue(warnings)
                args.dungeon=key
                _, errors=sampler.sample(args,FakeTransport(sampler.DUNGEONS[key]['map'],unknown=index),0)
                self.assertTrue(errors)


for key, expected in BASELINES.items():
    def check(self, key=key, expected=expected):
        self.check_baseline(key, expected)
    setattr(DevBaselines, 'test_'+key+'_dev_requirements_polling_and_scoring', check)


if __name__ == '__main__':
    unittest.main()
