#!/usr/bin/env python3
"""Tests for the offline boss door report."""
from contextlib import redirect_stderr, redirect_stdout
import csv
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import warnings

import plan_boss_doors as B
import plan_scout as S


SCRIPT = """+class Test : public InstanceMapScript {
    Test() : InstanceMapScript("test", 999) {}
};
enum { GO_FIRST = 900001, GO_SECOND = 900002, GO_EXIT = 900003, DATA_TEST = 7 };
constexpr ClassicDungeonBossEntry BossEntries[] = { { DATA_TEST, 777 } };
constexpr DoorData Doors[] = {
    { GO_FIRST, DATA_TEST, EncounterDoorBehavior::OpenWhenNotInProgress },
    { GO_EXIT, DATA_TEST, EncounterDoorBehavior::OpenWhenDone },
    { FindDoor(), DATA_TEST, EncounterDoorBehavior::OpenWhenNotInProgress },
};
void OnGameObjectCreate(GameObject* go) {
    switch (go->GetEntry()) {
        case GO_SECOND: secondGuid = go->GetGUID(); break;
        case GO_EXIT: exitGuid = go->GetGUID(); break;
    }
}
bool SetBossState(uint32 id, EncounterState state) {
    switch (id) {
        case DATA_TEST:
            HandleGameObject(secondGuid,
                GetBossState(DATA_OTHER) == DONE && state != IN_PROGRESS);
            HandleGameObject(exitGuid, state == DONE);
            HandleGameObject(exitGuid, state == IN_PROGRESS);
            HandleGameObject(missingGuid, GetBossState(DATA_TEST) != IN_PROGRESS);
            break;
    }
}
"""


def step(kind, x, entry=0, y=0, z=0):
    return dict(kind=kind, x=x, y=y, z=z, entry=entry, flags=0)


def steps(*rows):
    return {(0, seq): row for seq, row in enumerate(rows)}


def door(x, **fields):
    return dict(x=x, y=0, z=0, orient=0, **fields)


class BossDoorTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=Path(__file__).parent)
        self.addCleanup(tmp.cleanup)
        self.core = Path(tmp.name)
        folder = self.core / 'src/server/scripts/EasternKingdoms/Test'
        folder.mkdir(parents=True)
        (folder / 'instance_test.cpp').write_text(SCRIPT, encoding='utf-8')

    def inspect(self, rows, doors, mesh=()):
        scripts = B.scan_core(self.core, {999})
        return B.inspect_plan('test', 999, rows, (), doors, scripts[999], mesh)

    def test_both_shapes_openers_and_unread(self):
        found = B.scan_core(self.core, {999})[999]
        self.assertEqual([(row.entry, row.boss) for row in found if not row.reason],
                         [(900001, 777), (900002, 777)])
        self.assertEqual([(row.entry, row.source.rsplit(':', 1)[1]) for row in found if row.reason],
                         [(None, '9'), (None, '24')])

    def test_two_doors_and_suggestions(self):
        rows = steps(step('move', 9), step('rest', 3), step('open', 20), step('boss', 22, 777))
        mesh = [((8, 0, 0), 'mesh'), ((7, 0, 9), 'other floor'), ((16, 0, 0), 'mesh')]
        found = self.inspect(rows, {900001: [door(0)], 900002: [door(10)]}, mesh)
        self.assertEqual([(row['door_entry'], row['verdict'], row['door_yd']) for row in found],
                         [(900001, 'margin', '3.00'), (900002, 'outside', '7.00')])
        self.assertEqual([(row['party_row'], row['suggestion'], row['suggestion_boss_yd']) for row in found],
                         [('0:1', '8.000,0.000,0.000', '14.00'), ('0:1', '16.000,0.000,0.000', '6.00')])
        self.assertEqual([row['side'] for row in found], ['inside', 'outside'])

    def test_ok_missing_place_and_no_point(self):
        found = self.inspect(steps(step('stand', 6), step('boss', 30, 777)), {900001: [door(0)]})
        self.assertEqual([row['verdict'] for row in found], ['ok', 'unknown'])
        self.assertEqual(found[1]['detail'], 'no door place')
        found = self.inspect(steps(step('fight', -1), step('boss', 30, 777)), {900001: [door(0)]})
        self.assertEqual(found[0]['party_kind'], 'fight')
        self.assertEqual(found[0]['suggestion_source'], 'no point known')

    def test_crossing_move_and_following_rest(self):
        rows = steps(step('move', -4), step('move', 9), step('boss', 22, 777))
        places = {900001: [door(0)]}
        found = self.inspect(rows, places)
        self.assertEqual((found[0]['party_row'], found[0]['verdict']), ('0:0', 'outside'))
        self.assertEqual(found[0]['suggestion_source'], 'row 0:1')
        rows = steps(step('move', -4), step('move', 9), step('rest', 9), step('boss', 22, 777))
        found = self.inspect(rows, places)
        self.assertEqual((found[0]['party_row'], found[0]['verdict']), ('0:2', 'ok'))

    def test_tsv_summary_and_exit(self):
        rows = steps(step('move', -3), step('boss', 22, 777))
        out, err = io.StringIO(), io.StringIO()
        with patch.object(B, 'shipped', return_value={'test': (None, 999)}), \
                patch.object(S, 'load_plan_migrations', return_value=('test', 999, rows, [])), \
                patch.object(B, 'door_places', return_value={900001: [door(0)]}), \
                redirect_stdout(out), redirect_stderr(err), warnings.catch_warnings():
            warnings.simplefilter('ignore', ResourceWarning)
            code = B.main(['--plan', 'test', '--core', str(self.core)])
        self.assertEqual(code, 1)
        data = list(csv.DictReader(io.StringIO(out.getvalue()), delimiter='\t'))
        self.assertEqual([row['verdict'] for row in data], ['not read', 'not read', 'outside', 'unknown'])
        self.assertEqual(len(err.getvalue().splitlines()), 1)

    def test_missing_script_data(self):
        rows = steps(step('move', -3), step('boss', 22, 777))
        found = B.inspect_plan('test', 999, rows, (), {}, None)
        self.assertEqual((found[0]['verdict'], found[0]['detail']), ('unknown', 'no script data for map'))

    def test_shipped_stratholme_undead(self):
        core = Path.home() / 'ForeverCore'
        if not (core / 'src/server/scripts/EasternKingdoms/Stratholme/instance_stratholme.cpp').is_file():
            self.skipTest('local ForeverCore scripts unavailable')
        plan, map_id, rows, units = S.load_plan_migrations('stratholme_undead')
        scripts = B.scan_core(core, {map_id})
        found = B.inspect_plan(plan, map_id, rows, units, B.door_places(map_id), scripts[map_id])
        row = next(row for row in found if row['door_entry'] == 175796)
        self.assertEqual((row['verdict'], row['party_row'], row['boss_row']), ('outside', '5:5', '5:7'))


if __name__ == '__main__':
    unittest.main()
