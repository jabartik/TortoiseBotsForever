#!/usr/bin/env python3
"""Tests for the offline boss door report."""
from contextlib import redirect_stderr, redirect_stdout
import csv
import io
import math
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import warnings

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import plan_boss_doors as B
import plan_scout as S


SCRIPT = """class Test : public InstanceMapScript {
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

FIGHT_SCRIPT = """enum {
    GO_FIRST = 900001, GO_SECOND = 900002, GO_EXIT = 900003, GO_LAST = 900004,
    DATA_TEST = 7, NPC_TEST = 777,
};
constexpr ObjectData gameObjectData[] = {{GO_LAST, DATA_LAST}};
void OnGameObjectCreate(GameObject* go) {
    switch (go->GetEntry()) {
        case GO_FIRST: firstGuid = go->GetGUID(); break;
        case GO_SECOND: secondGuid = go->GetGUID(); break;
        case GO_EXIT: exitGuid = go->GetGUID(); break;
    }
}
bool SetBossState(uint32 id, EncounterState state) {
    switch (id) {
        case DATA_TEST:
            if (state == IN_PROGRESS)
                HandleGameObject(firstGuid, false);
            else
                HandleGameObject(firstGuid, false);
            if (state == DONE)
                DoUseDoorOrButton(exitGuid);
            switch (state) {
                case IN_PROGRESS:
                    if (GameObject* door = instance->GetGameObject(secondGuid))
                        door->SetGoState(GO_STATE_READY);
                    break;
                default:
                    DoUseDoorOrButton(exitGuid);
                    break;
            }
    }
}
struct boss_test : BossAI {
    boss_test(Creature* creature) : BossAI(creature, DATA_TEST) {}
    void JustEngagedWith(Unit* who) override {
        instance->DoUseDoorOrButton(exitGuid);
        instance->GetGameObject(DATA_LAST)->SetGoState(GO_STATE_READY);
        instance->DoUseDoorOrButton(missingGuid);
    }
    void Reset() override {
        instance->DoUseDoorOrButton(exitGuid);
        instance->HandleGameObject(firstGuid, false);
        instance->GetGameObject(DATA_LAST)->SetGoState(GO_STATE_READY);
    }
};
void SetData(uint32 type, uint32 data) {
    if (type == DATA_TEST && IN_PROGRESS == data) {
        HandleGameObject(firstGuid, false);
    }
    if (GetBossState(DATA_MISSING) == IN_PROGRESS)
        HandleGameObject(firstGuid, false);
}
void ChangeDoors() {
    if (GetBossState(DATA_TEST) != IN_PROGRESS)
        HandleGameObject(firstGuid, true);
    else {
        HandleGameObject(firstGuid, false);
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
        self.folder = self.core / 'src/server/scripts/EasternKingdoms/Test'
        self.folder.mkdir(parents=True)
        (self.folder / 'instance_test.cpp').write_text(SCRIPT, encoding='utf-8')

    def report(self, rows, script=SCRIPT, known='', map_id=999, raid=False):
        instance = f'InstanceMapScript("test", {map_id})'
        (self.folder / 'instance_test.cpp').write_text(script.replace('InstanceMapScript("test", 999)', instance),
                                                     encoding='utf-8')
        data_dir = self.core / 'forever/data/plans'
        (data_dir / 'reference').mkdir(parents=True)
        header = 'plan\tdoor\tboss\tdistance_yd\treason\n'
        (data_dir / 'boss-doors-known.tsv').write_text(header + known, encoding='utf-8')
        if raid:
            (data_dir / 'reference/test.json').write_text(f'{{"group": "raid", "map": {map_id}}}', encoding='utf-8')
        out, err = io.StringIO(), io.StringIO()
        with patch.object(B, 'ROOT', self.core), patch.object(B, 'shipped', return_value={'test': (None, map_id)}), \
                patch.object(S, 'load_plan_migrations', return_value=('test', map_id, rows, [])), \
                patch.object(B, 'door_places', return_value={900001: [door(0)]}), \
                redirect_stdout(out), redirect_stderr(err), warnings.catch_warnings():
            warnings.simplefilter('ignore', ResourceWarning)
            code = B.main(['--plan', 'test', '--core', str(self.core)])
        return code, list(csv.DictReader(io.StringIO(out.getvalue()), delimiter='\t')), err.getvalue()

    def inspect(self, rows, doors, mesh=()):
        scripts = B.scan_core(self.core, {999})
        return B.inspect_plan('test', 999, rows, (), doors, scripts[999], mesh)

    def test_both_shapes_openers_and_unread(self):
        found = B.scan_core(self.core, {999})[999]
        self.assertEqual([(row.entry, row.boss) for row in found if not row.reason],
                         [(900001, 777), (900002, 777)])
        self.assertEqual([(row.entry, row.source.rsplit(':', 1)[1]) for row in found if row.reason],
                         [(None, '9'), (None, '24')])

    def test_fight_start_closes_doors(self):
        path = self.folder / 'boss_test.cpp'
        path.write_text(FIGHT_SCRIPT, encoding='utf-8')
        found = [row for row in B.scan_core(self.core, {999})[999] if '/boss_test.cpp:' in row.source]
        self.assertEqual([(row.entry, row.boss) for row in found if not row.reason],
                         [(900001, 777), (900002, 777), (900003, 777), (900004, 777), (900001, 777), (900001, 777)])
        self.assertEqual([(row.entry, row.boss, row.source.rsplit(':', 1)[1]) for row in found if row.reason],
                         [(None, 777, '38'), (900001, None, '51')])

    def test_known_closure_passes(self):
        known = 'test\t900001\t777\t8\tThe route skips this fight and door.\n'
        script = SCRIPT.replace('state != IN_PROGRESS', 'state == DONE')
        code, rows, summary = self.report(steps(step('move', 8), step('boss', 22, 778)), script, known)
        self.assertEqual([(r['door_entry'], r['detail']) for r in rows if r['verdict'] == 'known'],
                         [('900001', 'The route skips this fight and door. no matching fight row; entry rows: none')])
        self.assertEqual(code, 0)
        self.assertIn('1 known', summary)

    def test_known_closure_is_stale_when_the_boss_matches(self):
        known = 'test\t900001\t777\t8\tThe route skips this fight and door.\n'
        code, rows, _ = self.report(steps(step('move', 8), step('boss', 22, 777)), known=known)
        self.assertEqual(code, 1)
        self.assertEqual([(r['door_entry'], r['boss_entry']) for r in rows if r['verdict'] == 'stale known'],
                         [('900001', '777')])

    def test_known_distance_is_checked(self):
        script = SCRIPT.replace('state != IN_PROGRESS', 'state == DONE')
        known = 'test\t900001\t777\t40\tThe route skips this fight and door.\n'
        code, rows, _ = self.report(steps(step('move', 8), step('boss', 22, 778)), script, known)
        self.assertEqual(code, 1)
        self.assertEqual([(r['party_row'], r['door_yd']) for r in rows if r['verdict'] == 'stale known'],
                         [('0:0', '8.00')])

    def test_plan_without_doors_is_named(self):
        code, rows, summary = self.report(steps(step('boss', 22, 777)), SCRIPT.split('enum')[0])
        self.assertEqual((code, rows), (0, []))
        self.assertIn('no boss door found: test', summary)

    def test_raid_findings_do_not_fail(self):
        code, rows, _ = self.report(steps(step('move', -3), step('boss', 22, 777)), raid=True)
        self.assertIn('outside', [r['verdict'] for r in rows])
        self.assertEqual(code, 0)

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

    def test_hold_uses_listed_boss_and_its_unit_point(self):
        hold = dict(step('hold', 22, 7), entries='778,777', flags=S.FLAG_DONE_DATA)
        units = [dict(step('boss', 24, 777), leg=0, seq=1)]
        closures = B.scan_core(self.core, {999})[999]
        rows = steps(step('move', -3), hold)
        found = B.inspect_plan('test', 999, rows, units, {900001: [door(0)], 900002: [door(10)]}, closures)
        self.assertEqual([(row['boss_row'], row['boss_entry'], row['boss_point'], row['verdict']) for row in found],
                         [('0:1', 777, '24.000,0.000,0.000', 'outside')] * 2)

    def test_pull_matches_listed_and_pack_entries(self):
        pull = dict(step('pull', 14, 778), entries='777', flags=S.FLAG_STAND_PULL)
        rows = steps(step('move', 8), pull)
        places = {900001: [door(0)]}
        self.assertEqual(self.inspect(rows, places)[0]['boss_row'], '0:1')
        pull['entries'] = ''
        units = [dict(step('boss', 18, 777), leg=0, seq=1, role='pack')]
        found = B.inspect_plan('test', 999, rows, units, places, [B.Closure(900001, 777, 'fixture')])
        self.assertEqual((found[0]['boss_row'], found[0]['boss_point']), ('0:1', '18.000,0.000,0.000'))

    def test_unmatched_summon_lists_nearby_rows(self):
        path = self.folder / 'instance_test.cpp'
        script = SCRIPT + '\nvoid Use() { player->SummonCreature(777, 20.f, 0.f, 0.f, 1.f); }\n'
        path.write_text(script, encoding='utf-8')
        rows = steps(step('move', 22), step('stand', 24, 777))
        found = self.inspect(rows, {900001: [door(0)]})
        self.assertEqual((found[0]['verdict'], found[0]['boss_point']), ('not checked', '20.000,0.000,0.000'))
        self.assertIn('0:0 move', found[0]['detail'])
        self.assertIn('entry rows: 0:1 stand', found[0]['detail'])

    def test_unmatched_closures_are_not_checked_and_fail(self):
        rows = steps(step('move', -3), step('boss', 22, 778))
        out, err = io.StringIO(), io.StringIO()
        with patch.object(B, 'shipped', return_value={'test': (None, 999)}), \
                patch.object(S, 'load_plan_migrations', return_value=('test', 999, rows, [])), \
                redirect_stdout(out), redirect_stderr(err), warnings.catch_warnings():
            warnings.simplefilter('ignore', ResourceWarning)
            code = B.main(['--plan', 'test', '--core', str(self.core)])
        data = list(csv.DictReader(io.StringIO(out.getvalue()), delimiter='\t'))
        self.assertEqual([(row['boss_entry'], row['door_entry']) for row in data if row['verdict'] == 'not checked'],
                         [('777', '900001'), ('777', '900002')])
        self.assertEqual(code, 1)
        self.assertIn('2 not checked', err.getvalue())

    def test_boss_row_without_entry_is_not_checked(self):
        rows = steps(step('move', -3), step('boss', 22))
        found = B.inspect_plan('test', 999, rows, (), {}, [])
        self.assertEqual([(row['boss_row'], row['verdict'], row['detail']) for row in found],
                         [('0:1', 'not checked', 'no boss entry on row')])

    def test_crossing_move_and_following_rest(self):
        rows = steps(step('move', -4), step('move', 9), step('boss', 22, 777))
        places = {900001: [door(0)]}
        found = self.inspect(rows, places)
        self.assertEqual((found[0]['party_row'], found[0]['verdict']), ('0:0', 'outside'))
        self.assertEqual(found[0]['suggestion_source'], 'row 0:1')
        rows = steps(step('move', -4), step('move', 9), step('rest', 9), step('boss', 22, 777))
        found = self.inspect(rows, places)
        self.assertEqual((found[0]['party_row'], found[0]['verdict']), ('0:2', 'ok'))

    def test_estimate_uses_recorded_move_crossing(self):
        places = {900001: [dict(x=0, y=0, z=0)]}
        rows = steps(step('move', -4), step('boss', 22, 777))
        self.assertEqual(self.inspect(rows, places)[0]['verdict'], 'unknown')
        rows = steps(step('move', -4), step('move', 9), step('rest', 9), step('boss', 22, 777))
        row = self.inspect(rows, places)[0]
        self.assertEqual((row['verdict'], row['party_row']), ('ok', '0:2'))
        self.assertIn('estimated from rows 0:0 and 0:1', row['detail'])
        rows = steps(step('move', -4), step('move', 0), step('move', 9), step('rest', 9), step('boss', 22, 777))
        row = self.inspect(rows, places)[0]
        self.assertEqual((row['verdict'], row['party_row']), ('ok', '0:3'))
        self.assertIn('estimated from rows 0:0 and 0:2', row['detail'])

    def test_other_floor_requires_last_party_point_on_boss_floor(self):
        places = {900001: [dict(x=0, y=0, z=0)]}
        for party_z, expected in ((8, 'other floor'), (0, 'unknown')):
            with self.subTest(party_z=party_z):
                rows = steps(step('move', 9, z=party_z), step('boss', 22, 777, z=8))
                row = self.inspect(rows, places)[0]
                self.assertEqual((row['verdict'], row['party_row']), (expected, '0:0'))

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
        plan, map_id, rows, units = S.load_plan_migrations('stratholme_undead')
        closures = [B.Closure(175796, 10440, 'fixture')]
        found = B.inspect_plan(plan, map_id, rows, units, B.door_places(map_id), closures)
        row = next(row for row in found if row['door_entry'] == 175796)
        # The gathering point (leg 5 seq 6) is past the door and beside it: the straight line from seq 5 misses the
        # doorway, so the check cannot read the side of the point. The boss's side of this door is north of it.
        self.assertEqual((row['verdict'], row['party_row'], row['boss_row']), ('unknown', '5:6', '5:7'))
        self.assertEqual(row['detail'], 'no door angle and no recorded move crosses the doorway')
        door = B.point(B.door_places(map_id)[175796][0])
        self.assertGreaterEqual(B.point(rows[5, 6])[1] - door[1], 6)
        self.assertGreater(B.point(rows[5, 7])[1], door[1])

    def test_shipped_approach_leaves_room_to_hold_pets(self):
        _, _, rows, _ = S.load_plan_migrations('stratholme_undead')
        self.assertGreater(math.dist(B.point(rows[5, 5]), B.point(rows[5, 7])), 37.5)


if __name__ == '__main__':
    unittest.main()
