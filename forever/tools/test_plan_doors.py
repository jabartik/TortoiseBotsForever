#!/usr/bin/env python3
"""Unit tests for plan_doors.py: synthetic shut/open/script/other-floor doors and the real Scholomance Viewing Room Door."""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import plan_doors as PD  # noqa: E402
import test_plan_rows_forever as T  # noqa: E402


def door(entry=900001, x=0.0, y=0.0, z=0.0, statement=1, lock=0, name='Test Door', orient=0.0):
    return dict(guid=1, map=999, entry=entry, name=name, type=0, x=x, y=y, z=z, orient=orient,
                q=(0.0, 0.0, 0.0, 1.0), state=statement, size=1.0, display=0, lock=lock,
                script='', flags=0)


def step(kind, x, y, z=0.0, entry=0, flags=0, comment=''):
    return dict(leg=0, seq=0, kind=kind, x=x, y=y, z=z, entry=entry, flags=flags, comment=comment,
                entries='', item=0)


def steps(*rows):
    return {(0, i): dict(r, seq=i) for i, r in enumerate(rows)}


class PlanDoors(unittest.TestCase):
    def test_opening_gap_uses_previous_stand_and_reports_missing_opener(self):
        plan = steps(step('move', -34, 0), step('move', 6, 0))
        needs = [dict(plan='syn', leg=0, item=555, mode=2, object=900001)]
        found = PD.evaluate_plan('syn', 999, plan, [door()], leg_needs=needs, opening_gaps=True)
        self.assertEqual([(f['row_from'], f['row_to'], f['opening_distance'], f['plan_opener']) for f in found],
                         [(1, 2, 34, True)])
        found = PD.evaluate_plan('syn', 999, plan, [door()], opening_gaps=True)
        self.assertEqual([f['plan_opener'] for f in found], [False])
        plan[(0, 0)]['x'] = -25
        self.assertEqual(PD.evaluate_plan('syn', 999, plan, [door()], opening_gaps=True), [])
        plan[(0, 0)]['x'] = -34
        self.assertEqual(PD.evaluate_plan('syn', 999, plan, [door(statement=0)], opening_gaps=True), [])

    def test_opening_gap_can_check_the_first_step_and_ignores_touch_and_return(self):
        plan = steps(step('move', 6, 0))
        found = PD.evaluate_plan('syn', 999, plan, [door()], opening_gaps=True, start=(-34, 0, 0))
        self.assertEqual([(f['row_from'], f['row_to']) for f in found], [(0, 1)])
        plan = steps(step('move', -34, 0), step('move', -4, 0))
        hops = {(0, 1): [(-34, 0, 0), (0, 0, 0), (-4, 0, 0)]}
        self.assertEqual(PD.evaluate_plan('syn', 999, plan, [door()], hops=hops, opening_gaps=True), [])

    def test_opening_gap_ignores_a_door_opened_by_an_earlier_step(self):
        plan = steps(step('open', 0, 0, entry=900001), step('move', -34, 0), step('move', 6, 0))
        self.assertEqual(PD.evaluate_plan('syn', 999, plan, [door()], opening_gaps=True), [])
        plan = steps(step('pull', -34, 0, entry=777), step('move', 6, 0))
        openers = {900001: dict(kind='kill', kills=[(777, 'Boss', 'test script')])}
        self.assertEqual(PD.evaluate_plan('syn', 999, plan, [door()], script_openers=openers, opening_gaps=True), [])

    def test_shut_door_is_hit(self):
        found = PD.evaluate_plan('syn', 999, steps(step('move', -5, 0), step('move', 5, 0)), [door()])
        self.assertEqual([f['door_entry'] for f in found], [900001])
        self.assertEqual(found[0]['verdict'], 'NO WAY FOUND')

    def test_open_row_before_is_not_hit(self):
        plan = steps(step('open', 0, 0, entry=900001), step('move', -5, 0), step('move', 5, 0))
        self.assertEqual(PD.evaluate_plan('syn', 999, plan, [door()]), [])

    def test_wait_object_before_is_not_hit(self):
        plan = steps(step('wait_object', 0, 0, entry=900001), step('move', -5, 0), step('move', 5, 0))
        self.assertEqual(PD.evaluate_plan('syn', 999, plan, [door()]), [])

    def test_script_opened_door(self):
        plan = steps(step('pull', 0, 0, entry=777), step('move', -5, 5), step('move', 5, 5))
        openers = {900001: dict(kind='kill', kills=[(777, 'Boss', 'test script')])}
        # walk crosses the door line at y=5 through the center after the kill row
        d = door(y=5.0)
        found = PD.evaluate_plan('syn', 999, plan, [d], script_openers=openers)
        self.assertEqual(len(found), 1)
        self.assertEqual(found[0]['verdict'], 'OPENED BY SCRIPT')
        self.assertIn('777', found[0]['detail'])
        # without the earlier kill the same crossing is not script-opened
        plan2 = steps(step('move', -5, 5), step('move', 5, 5))
        found2 = PD.evaluate_plan('syn', 999, plan2, [d], script_openers=openers)
        self.assertEqual(found2[0]['verdict'], 'UNSURE')

    def test_need_row_doors_list_covers_the_named_door(self):
        stmt = (" (`plan`, `leg`, `item`, `mode`, `pick`, `object`, `name`, `how`, `comment`) SELECT "
                "'blackrock_depths',1,11000,2,250,170570,'Shadowforge Key',"
                "'Dark Iron Legacy quest | doors: 170560','c'")
        needs = PD._parse_leg_need_stmt(stmt, 'blackrock_depths')
        self.assertEqual(sorted(n['object'] for n in needs), [170560, 170570])

    def test_need_row_opens_the_door_on_later_legs(self):
        # a Door row on leg 0 covers a re-crossing of the same key door on leg 2
        plan = {(0, 0): dict(step('move', -5, 0), seq=0), (0, 1): dict(step('move', 5, 0), seq=1),
                (2, 0): dict(step('move', -5, 0), seq=0), (2, 1): dict(step('move', 5, 0), seq=1)}
        d = door(entry=900002, lock=42)
        lock = {42: dict(key_item=555, key_items=[555], pick=150, quick=False)}
        needs = [dict(plan='syn', leg=0, item=555, mode=2, object=900002)]
        self.assertEqual(PD.evaluate_plan('syn', 999, plan, [d], leg_needs=needs, locks=lock), [])

    def test_other_floor_is_ignored(self):
        plan = steps(step('move', -5, 0, z=0), step('move', 5, 0, z=0))
        self.assertEqual(PD.evaluate_plan('syn', 999, plan, [door(z=20.0)]), [])

    def test_trace_points_find_a_corner_the_straight_line_misses(self):
        # both row points lie south of the door's 6 yd line; the walked route goes round to y=0 and crosses it
        plan = steps(step('move', -5, -4), step('move', 5, -4))
        doors = [door()]
        self.assertEqual(PD.evaluate_plan('syn', 999, plan, doors), [])
        found = PD.evaluate_points('syn', 999, [(-5, -4, 0), (-2, -4, 0), (-2, 0, 0), (2, 0, 0)], doors)
        self.assertEqual([(f['door_entry'], f['verdict'], f['source']) for f in found],
                         [(900001, 'NO WAY FOUND', 'points')])

    def test_read_points_hop_and_trace_shapes(self):
        with tempfile.TemporaryDirectory() as tmp:
            hop = os.path.join(tmp, 'plan-hops.tsv')
            with open(hop, 'w') as fh:
                fh.write('# comment\n0\t2\tcomplete\t8.9\t0.0\t1,2,3 4,5,6\n')
            self.assertEqual(PD.read_points(hop),
                             ('hops', {(0, 2): [(1.0, 2.0, 3.0), (4.0, 5.0, 6.0)]}))
            trace = os.path.join(tmp, 'walk.txt')
            with open(trace, 'w') as fh:
                fh.write('1 2 3\n4 5 6\n')
            self.assertEqual(PD.read_points(trace), ('trace', [(1.0, 2.0, 3.0), (4.0, 5.0, 6.0)]))

    def test_key_needed_reports_dropper(self):
        plan = steps(step('move', -5, 0), step('move', 5, 0))
        lock = {42: dict(key_item=555, key_items=[555], pick=150, quick=False)}
        loot = {555: [dict(kind='creature', entry=777, name='Key Boss', chance=100.0, quest=0)]}
        found = PD.evaluate_plan('syn', 999, plan, [door(lock=42)], locks=lock, loot=loot,
                                 item_names={555: 'Test Key'})
        self.assertEqual(found[0]['verdict'], 'KEY NEEDED')
        self.assertIn('Test Key', found[0]['detail'])
        self.assertIn('777 not killed earlier', found[0]['detail'])

    def test_core_script_scanner(self):
        with tempfile.TemporaryDirectory() as root:
            d = os.path.join(root, 'src', 'server', 'scripts', 'Custom', 'Classic', 'instances', 'testmap')
            os.makedirs(d)
            open(os.path.join(d, 'classic_testmap.cpp'), 'w').write('''
enum TestData { TYPE_TEST = 7, GO_TEST_DOOR = 900001 };
constexpr ClassicDungeonBossEntry TestBossEntries[] =
{
    { TYPE_TEST, 777 } // Test Boss
};
class classic_instance_testmap : public InstanceMapScript {
    classic_instance_testmap() : InstanceMapScript("classic_instance_testmap", 999) {}
    void OnGameObjectCreate(GameObject* go) override {
        switch (go->GetEntry()) {
            case GO_TEST_DOOR:
                if (GetData(TYPE_TEST) == DONE)
                    go->UseDoorOrButton();
                break;
        }
    }
};
''')
            core = PD.CoreScripts(root, {})
            ops = core.openers(999, [900001])
            self.assertIn(900001, ops)
            self.assertEqual(ops[900001]['kind'], 'kill')
            self.assertEqual(ops[900001]['kills'][0][0], 777)

    def test_scholomance_viewing_room_door(self):
        # The brief's RED check: the plan's rows 261-265 (base plan file lines; leg 2 seq 50-54)
        # cross the Viewing Room Door 175167.  Read the committed base plan rows directly.
        base = T.shipped()['scholomance'][0]
        raw = T.read_plan(base)['ai_dungeon_step'][1]
        base_steps = {(int(r['leg']), int(r['seq'])): r for r in raw}
        d = dict(entry=175167, guid=30043192, map=289, name='Viewing Room Door', type=0,
                 x=174.378, y=77.9398, z=104.802, orient=-3.12414, q=(0.0, 0.0, 0.999962, -0.008727),
                 state=1, size=2.1507, display=413, lock=1199, script='classic_go_viewing_room_door', flags=34)
        locks = {1199: dict(key_item=13873, key_items=[13873], pick=0, quick=False)}
        found = PD.evaluate_plan('scholomance', 289, base_steps, [d], locks=locks)
        hit = [f for f in found if f['door_entry'] == 175167 and f['leg'] == 2 and
               f['seq_from'] in (50, 51) and f['seq_to'] == f['seq_from'] + 1]
        self.assertTrue(hit, [(f['leg'], f['seq_from'], f['seq_to']) for f in found])
        self.assertEqual(hit[0]['verdict'], 'KEY NEEDED')
        # the current plan opens it with the Viewing Room Key 13873 looted from Rattlegore
        rows, units = T.final_plan('scholomance')
        box = {413: (-0.266954, -0.465986, 0.0, 0.266972, 3.49338, 5.05367)}
        found2 = PD.evaluate_plan('scholomance', 289, rows, [d], units=units, boxes=box, locks=locks)
        self.assertFalse(any(f['door_entry'] == 175167 for f in found2))
        self.assertTrue(any(r['kind'] == 'open' and int(r['entry']) == 175167 and int(r['item']) == 13873
                            for r in rows.values()))


if __name__ == '__main__':
    unittest.main()
