#!/usr/bin/env python3
"""Every bot talent build obeys the class trees the server validates (talent_builds.py), and the checker catches each rule.

    python3 forever/tools/test_talent_builds.py
"""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import talent_builds as tb  # noqa: E402
import talent_trees_extract as extract  # noqa: E402


class TalentBuildsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.trees = tb.load_trees()
        cls.builds = tb.builds_by_spec(tb.read_csv(tb.BUILDS))

    def node(self, cls, name):
        hits = [n for n in self.trees[cls].values() if n['name'] == name]
        self.assertEqual(len(hits), 1, name)
        return hits[0]

    def step_id(self, node):
        return node['talent_id'] or node['node']

    def test_every_build_passes(self):
        self.assertEqual(tb.check_all(), [])

    def test_every_spec_has_a_build(self):
        for cls, specs in tb.SPEC_TABS.items():
            for spec in specs:
                self.assertIn((cls, spec), self.builds)

    def test_header_matches_csv(self):
        self.assertEqual(tb.header_steps(open(tb.HEADER).read()), tb.table_steps(tb.read_csv(tb.BUILDS)))

    def test_every_build_leads_in_its_own_tree(self):
        """From its first point to its last, each build's own tree holds the most points (PickSpecTabForBot's tie goes to the lower
        tab), so once a role hire's first point is spent the points alone keep it in its tree (SpendForcedTab)."""
        names = {v: k for k, v in tb.CLASS_IDS.items()}
        plans = {}
        for cls_id, tab, step_id, rank, variant in tb.header_steps(open(tb.HEADER).read()):
            plans.setdefault((cls_id, tab, variant), []).extend([step_id] * rank)
        self.assertEqual(len(plans), 28)  # 27 specs + the druid's bear build
        for (cls_id, tab, variant), points in plans.items():
            tree = self.trees[names[cls_id]]
            counts = [0, 0, 0]
            for i, step_id in enumerate(points, 1):
                node = tb.resolve(tree, step_id)
                self.assertIsNotNone(node, (names[cls_id], tab, step_id))
                counts[node['tab']] += 1
                leader = max(range(3), key=lambda t: (counts[t], -t))
                self.assertEqual(leader, tab, '%s tab %d point %d: %s' % (names[cls_id], tab, i, counts))

    def test_every_build_is_learnable_at_every_level(self):
        """Level L holds L - 9 points (10..60): each build's first L - 9 are a talent set the server's trees take."""
        for (cls, spec), steps in self.builds.items():
            points = [(step_id, 1) for step_id, rank in steps for _ in range(rank)]
            for level in range(10, 61):
                errors, _ = tb.check_build(self.trees[cls], points[:level - 9], level - 9)
                self.assertEqual(errors, [], '%s %s level %d' % (cls, spec, level))

    def test_subtlety_finishes_with_death_mark_and_boot_knife(self):
        steps = self.builds[('rogue', 'subtlety')]
        self.assertEqual(steps[-1], (self.step_id(self.node('rogue', 'Death Mark')), 1))
        self.assertIn((self.step_id(self.node('rogue', 'Boot Knife')), 2), steps)
        self.assertIn((self.step_id(self.node('rogue', 'Improved Slice and Dice')), 2), steps)
        self.assertNotIn(self.step_id(self.node('rogue', 'Improved Gouge')), [step_id for step_id, _ in steps])

    def test_survival_finishes_with_lacerating_strikes(self):
        steps = self.builds[('hunter', 'survival')]
        self.assertEqual(steps[-1], (self.step_id(self.node('hunter', 'Lacerating Strikes')), 1))
        self.assertIn((self.step_id(self.node('hunter', 'Improved Stings')), 2), steps)

    def test_tree_file_carries_the_server_hotfixes(self):
        """The Balance rework of 25 November is a hotfix over client 70959: a tree from the client files alone would let the
        build ask for 5 ranks of Improved Starfire."""
        self.assertEqual(self.node('druid', 'Improved Starfire')['max'], 2)
        self.assertEqual(self.node('druid', 'Dreamstate')['talent_id'], 0)
        self.assertEqual(self.node('warrior', 'Iron Will')['max'], 3)
        steps = list(self.builds[('druid', 'balance')])
        starfire = self.step_id(self.node('druid', 'Improved Starfire'))
        steps = [(i, 5 if i == starfire else r) for i, r in steps]
        errors, _ = tb.check_build(self.trees['druid'], steps)
        self.assertTrue(any('Improved Starfire' in e and 'over the max 2' in e and 'at level' in e for e in errors), errors)

    def test_hotfix_rows_override_and_remove_client_records(self):
        db = {'TraitNodeEntry': {1: {'ID': 1, 'MaxRanks': 5}}, 'TraitEdge': {7: {'ID': 7, 'Type': 2}}, 'SpellName': {}}
        sql = """-- a comment
DELETE FROM `trait_node_entry` WHERE `ID` IN (1);
INSERT INTO `trait_node_entry` (`ID`,`MaxRanks`,`VerifiedBuild`) VALUES
(1,2,71091);
INSERT INTO `spell_name` (`ID`,`Name`,`VerifiedBuild`) VALUES (9,'Nature''s; Focus',71091);
INSERT INTO `hotfix_data` (`Id`,`UniqueId`,`TableHash`,`RecordId`,`Status`,`VerifiedBuild`) VALUES
(10,1,0x2A,7,2,71091),
(9,1,42,7,1,70000);
"""
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, '2026_01_01_00_hotfixes.sql'), 'w') as f:
                f.write(sql)
            extract.apply_hotfixes(db, d, {42: 'TraitEdge'})
            self.assertEqual(db['TraitNodeEntry'][1]['MaxRanks'], 2)
            self.assertEqual(db['SpellName'][9]['Name'], "Nature's; Focus")
            self.assertEqual(db['TraitEdge'], {})  # removed by the highest hotfix_data Id of the record
            with open(os.path.join(d, '2026_01_02_00_hotfixes.sql'), 'w') as f:
                f.write('UPDATE `trait_node_entry` SET `MaxRanks` = 3 WHERE `ID` = 1;\n')
            with self.assertRaises(SystemExit):
                extract.apply_hotfixes(db, d, {42: 'TraitEdge'})

    def test_rank_over_max_is_caught(self):
        steps = list(self.builds[('warrior', 'arms')])
        itm = self.step_id(self.node('warrior', 'Improved Tactical Mastery'))  # max 3 on Forever, 5 in Talent.db2
        steps = [(i, r + 2 if i == itm else r) for i, r in steps]
        errors, _ = tb.check_build(self.trees['warrior'], steps)
        self.assertTrue(any('over the max 3' in e for e in errors), errors)

    def test_gate_is_caught(self):
        # Mortal Strike (row 6) as the first point.
        ms = self.step_id(self.node('warrior', 'Mortal Strike'))
        steps = [(ms, 1)] + [s for s in self.builds[('warrior', 'arms')] if s[0] != ms]
        errors, _ = tb.check_build(self.trees['warrior'], steps)
        self.assertTrue(any('Mortal Strike' in e and 'row needs 30' in e for e in errors), errors)

    def test_parent_is_caught(self):
        # Impale needs Deep Wounds full.
        dw = self.step_id(self.node('warrior', 'Deep Wounds'))
        steps = [(i, 2 if i == dw else r) for i, r in self.builds[('warrior', 'arms')]] + [(self.step_id(self.node('warrior', 'Improved Hamstring')), 1)]
        errors, _ = tb.check_build(self.trees['warrior'], steps)
        self.assertTrue(any('Impale' in e and 'parent not filled' in e for e in errors), errors)

    def test_short_build_is_caught(self):
        steps = list(self.builds[('mage', 'frost')])
        steps[-1] = (steps[-1][0], steps[-1][1] - 1)
        errors, _ = tb.check_build(self.trees['mage'], steps)
        self.assertIn('spends 50 points, not 51', errors)

    def test_unknown_id_is_caught(self):
        errors, _ = tb.check_build(self.trees['rogue'], [(132, 1)])  # Talent.db2 Weaponmaster: no rogue node
        self.assertTrue(any('not a node of this class tree' in e for e in errors), errors)

    def test_forever_only_talents_are_named_by_node(self):
        wm = self.node('warrior', 'Weaponmaster')
        self.assertEqual(wm['talent_id'], 0)
        self.assertGreaterEqual(wm['node'], tb.TRAIT_NODE_ID_MIN)
        self.assertIn((wm['node'], 5), self.builds[('warrior', 'arms')])


if __name__ == '__main__':
    unittest.main()
