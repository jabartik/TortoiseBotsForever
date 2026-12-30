#!/usr/bin/env python3
"""A fall-back pull (flag 67108864) fights at the row before its stand. A row in between (an 'open' of a gate, 25 Dec 2026,
Scholomance) takes the fight point away and the party fights at the stand, beside the next pack."""
import contextlib
import glob
import io
import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import test_plan_rows_forever as plans  # noqa: E402

FIGHT_BACK = 67108864
WALKS = ('move', 'move_direct')
_PLAN_HEADER = re.compile(r'^-- ([a-z_]+): map \d+, \d+ legs', re.M)


def lost_fight_points(steps):
    """(leg, seq, kinds of the two rows before) of each fall-back pull without a stand or a fight point."""
    legs, lost = {}, []
    for s in steps:
        legs.setdefault(s['leg'], []).append(s)
    for leg, rows in sorted(legs.items()):
        rows.sort(key=lambda s: s['seq'])
        for i, s in enumerate(rows):
            if s['kind'] != 'pull' or not int(s['flags']) & FIGHT_BACK:
                continue
            before = [p['kind'] for p in rows[max(0, i - 2):i]]
            if len(before) < 2 or before[1] not in WALKS or before[0] not in WALKS + ('rest',):
                lost.append((leg, s['seq'], before))
    return lost


def plan_names():
    root = os.path.dirname(HERE)
    names = set()
    for path in glob.glob(os.path.join(root, 'sql', 'world', '*_plan_*.sql')):
        with open(path, encoding='utf-8') as f:
            names.update(_PLAN_HEADER.findall(f.read()))
    return sorted(names)


class FightBackRows(unittest.TestCase):
    def test_every_fall_back_pull_has_its_fight_point(self):
        seen, pulls = 0, 0
        for name in plan_names():
            with contextlib.redirect_stdout(io.StringIO()):
                steps = plans.final_plan(name)[0]
            rows = list(steps.values())
            self.assertTrue(rows, name)
            seen += 1
            pulls += sum(1 for s in rows if s['kind'] == 'pull' and int(s['flags']) & FIGHT_BACK)
            self.assertEqual(lost_fight_points(rows), [], name)
        self.assertGreaterEqual(seen, 34)
        self.assertGreaterEqual(pulls, 100)

    def test_a_gate_row_between_is_found(self):
        def row(seq, kind, flags=0):
            return {'leg': 0, 'seq': seq, 'kind': kind, 'flags': flags}
        good = [row(0, 'open'), row(1, 'rest'), row(2, 'move'), row(3, 'pull', FIGHT_BACK)]
        self.assertEqual(lost_fight_points(good), [])
        gate = [row(0, 'rest'), row(1, 'open'), row(2, 'move'), row(3, 'pull', FIGHT_BACK)]
        self.assertEqual(lost_fight_points(gate), [(0, 3, ['open', 'move'])])
        late = [row(0, 'rest'), row(1, 'move'), row(2, 'open'), row(3, 'pull', FIGHT_BACK)]
        self.assertEqual(lost_fight_points(late), [(0, 3, ['move', 'open'])])


if __name__ == '__main__':
    sys.exit(plans.run_counted_tests())
