#!/usr/bin/env python3
"""A walking enemy leaves a standing pack's list when the next pull already kills it."""
from collections import defaultdict
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))

import plan_scout as scout
from test_route_guard import Replay

PLAN = 'shadowfang_keep'
FILE = '2026_12_31_02_tortoisebots_plan_shadowfang_keep_wanderer.sql'
BEFORE = '2026_12_31_01_tortoisebots_party_chat_water.sql'
SQL = Path(scout.ROOT) / 'sql' / 'world' / FILE
ENTRY = 3854
SPAWN = 20300842
PACK = (2, 1)
WALKER_PULL = (2, 2)


def movement():
    data = scout.read_movement_tsv('')
    data['speeds'][ENTRY] = (1.0, 1.14286)
    data['paths'][803008420] = (0, 0, 0)
    return data


class ShadowfangKeepPackList(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, cls.map_id, cls.steps, cls.units = scout.load_plan_migrations(PLAN, upto=BEFORE)
        cls.spawns = scout.read_spawns_tsv(scout.DATA, cls.map_id)
        cls.paths = scout.read_paths_tsv(scout.DATA, cls.map_id)
        cls.formations = scout.read_formations_tsv(scout.DATA, cls.map_id)
        cls.by_entry = defaultdict(list)
        for spawn in cls.spawns:
            cls.by_entry[spawn['entry']].append(spawn)

    def hits(self, steps, units):
        matched, _ = scout.match_plan_units(units, self.by_entry)
        return [(h['leg'], h['seq'], h['guid'], h['named'])
                for h in scout.wander_hits(PLAN, steps, units, matched, self.spawns, self.paths, self.formations,
                                           movement())
                if h['severity'] == 'hit']

    def replay(self):
        replay = Replay()
        self.addCleanup(replay.db.close)
        for table, rows in (('ai_dungeon_step', self.steps.values()), ('ai_dungeon_step_unit', self.units)):
            for row in rows:
                columns = ', '.join(f'`{name}`' for name in row)
                placeholders = ', '.join('?' for _ in row)
                replay.db.execute(f'INSERT INTO `{table}` ({columns}) VALUES ({placeholders})', tuple(row.values()))
        other = dict(self.steps[PACK], plan='other_plan')
        columns = ', '.join(f'`{name}`' for name in other)
        placeholders = ', '.join('?' for _ in other)
        replay.db.execute(f'INSERT INTO `ai_dungeon_step` ({columns}) VALUES ({placeholders})', tuple(other.values()))
        return replay

    def snapshot(self, replay):
        return replay.rows('ai_dungeon_step'), replay.rows('ai_dungeon_step_unit')

    def test_pack_hit_today(self):
        self.assertEqual(self.hits(self.steps, self.units), [(2, 1, SPAWN, 'spawn')])
        matched, _ = scout.match_plan_units(self.units, self.by_entry)
        self.assertEqual([(m['leg'], m['seq'], m['result']) for m in matched if m['spawn_id'] == SPAWN],
                         [(*WALKER_PULL, 'matched')])

    def test_one_guarded_update_removes_the_duplicate_entry(self):
        self.assertTrue(SQL.is_file(), f'{FILE} is missing')
        replay = self.replay()
        before_steps, before_units = self.snapshot(replay)
        wrong = replay.apply(FILE, SQL.read_text(encoding='utf-8'))
        self.assertEqual(wrong, [])
        after_steps, after_units = self.snapshot(replay)
        by_key = {(row['leg'], row['seq']): row for row in after_steps if row['plan'] == PLAN}
        self.assertEqual(by_key[PACK]['entries'], '3875,3857,2110')
        for row in before_steps:
            key = (row['leg'], row['seq'])
            if row['plan'] == PLAN and key != PACK:
                self.assertEqual(by_key[key], row)
            elif row['plan'] != PLAN:
                self.assertEqual(next(r for r in after_steps if r['plan'] != PLAN), row)
        self.assertEqual(after_units, before_units)
        self.assertEqual(self.hits(by_key, after_units), [])
        replay.apply(FILE, SQL.read_text(encoding='utf-8'))
        self.assertEqual(self.snapshot(replay), (after_steps, after_units))

    def test_changed_row_blocks_the_update(self):
        self.assertTrue(SQL.is_file(), f'{FILE} is missing')
        replay = self.replay()
        replay.db.execute(
            "UPDATE `ai_dungeon_step` SET `entries` = '3875,3857,2110,3854,1' "
            "WHERE `plan` = ? AND `leg` = ? AND `seq` = ?", (PLAN, *PACK))
        before = self.snapshot(replay)
        wrong = replay.apply(FILE, SQL.read_text(encoding='utf-8'))
        self.assertTrue(wrong)
        self.assertEqual(self.snapshot(replay), before)

    def test_loaded_plan_has_the_new_pack_list(self):
        self.assertTrue(SQL.is_file(), f'{FILE} is missing')
        _, _, steps, units = scout.load_plan_migrations(PLAN)
        self.assertEqual(steps[PACK]['entries'], '3875,3857,2110')
        self.assertEqual(self.hits(steps, units), [])
        matched, _ = scout.match_plan_units(units, self.by_entry)
        self.assertIn((*WALKER_PULL, SPAWN, 'matched'),
                      [(m['leg'], m['seq'], m['spawn_id'], m['result']) for m in matched])


if __name__ == '__main__':
    unittest.main()
