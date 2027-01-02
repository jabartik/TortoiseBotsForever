#!/usr/bin/env python3
"""Offline fixtures for the pooled pull report."""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from plan_spawn_pools import pool_places, pull_places


class SpawnPoolReport(unittest.TestCase):
    def test_changed_entry_at_same_point_and_distinct_alternate(self):
        sql = """
        INSERT INTO `creature` (`guid`,`id`,`map`,`position_x`,`position_y`,`position_z`) VALUES
        (1,10,329,0,0,0),(2,10,329,30,0,0),(5,10,329,90,0,0),(6,10,329,100,0,0);
        INSERT INTO `creature` (`guid`,`id`,`map`,`position_x`,`position_y`,`position_z`)
          SELECT 3,11,`map`,`position_x`,`position_y`,`position_z` FROM `creature` WHERE `guid`=1 AND `id`=10;
        INSERT INTO `pool_template` VALUES (20,1,'one'),(21,1,'removed');
        INSERT INTO `pool_members` VALUES (0,1,20,0,'a'),(0,2,20,0,'b'),(0,3,20,0,'c'),
          (0,5,21,0,'a'),(0,6,21,0,'b');
        DELETE FROM `pool_members` WHERE `type`=0 AND `spawnId` IN (5,6);
        """
        pools = pool_places([sql], {329})
        self.assertEqual(list(pools), [20])
        steps = {
            (0, 0): dict(kind='pull', entry=10, x=0, y=0, z=0, radius=5),
            (0, 1): dict(kind='move', x=26, y=0, z=0),
            (0, 2): dict(kind='pull', entry=10, x=32, y=0, z=0, radius=5),
        }
        rows = list(pull_places(329, steps, [], pools.values()))
        self.assertEqual([(r[0], r[5], r[7], r[8], r[9], r[10]) for r in rows[:3]], [
            ('0/0', 2, 0, 'yes', '-', '0/1'),
            ('0/0', 2, 30, 'no', '0/2', '0/1'),
            ('0/0', 2, 0, 'yes', '-', '0/1'),
        ])
        self.assertEqual([r[-3:] for r in rows[:3]], [
            ('10', 'yes', '-'), ('10', 'no', '-'), ('10', 'no', 'loose pack'),
        ])

    def test_one_parent_roll_counts_locations_in_two_child_pools(self):
        sql = """
        INSERT INTO `creature` (`guid`,`id`,`map`,`position_x`,`position_y`,`position_z`) VALUES
        (1,10,189,0,0,0),(2,10,189,30,0,0);
        INSERT INTO `pool_template` VALUES (20,1,'first'),(21,1,'second'),(22,1,'parent');
        INSERT INTO `pool_members` VALUES (0,1,20,0,'a'),(0,2,21,0,'b'),(2,20,22,0,'a'),(2,21,22,0,'b');
        """
        self.assertEqual(pool_places([sql], {189}), {
            22: [(22, 1, 10, 189, (0, 0, 0)), (22, 2, 10, 189, (30, 0, 0))],
        })

    def test_stacked_alternate_keeps_its_original_spawn_id(self):
        sql = """
        INSERT INTO `creature` (`guid`,`id`,`map`,`position_x`,`position_y`,`position_z`) VALUES
        (1,10,329,0,0,0),(2,11,329,0,0,0),(30,11,329,0,0,0);
        INSERT INTO `pool_template` VALUES (20,1,'one');
        INSERT INTO `pool_members` VALUES (0,1,20,0,'a'),(0,30,20,0,'b');
        INSERT INTO `dlrand_stack_30` (`copy`,`old`)
          SELECT n.`guid`, MIN(o.`guid`) FROM `creature` n WHERE n.`guid` BETWEEN 30 AND 39;
        """
        self.assertEqual([p[1] for p in pool_places([sql], {329})[20]], [1, 2])


if __name__ == '__main__':
    unittest.main()
