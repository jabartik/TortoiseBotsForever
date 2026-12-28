import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from plan_lock_gaps import lock_gaps, shipped_lock_gaps


class PlanLockGaps(unittest.TestCase):
    def test_either_crossing_needs_an_opener_in_its_own_leg(self):
        found = [row for row in shipped_lock_gaps(['dire_maul_west']) if row[1] == 177221 and row[4] == 2]
        self.assertEqual(found, [
            ('dire_maul_west', 177221, 18249, 300, 2, 5),
            ('dire_maul_west', 177221, 18249, 300, 2, 15),
        ])

    def test_a_closed_door_after_a_wait_still_needs_an_opener(self):
        def row(kind, x=0, entry=0):
            return dict(kind=kind, x=x, y=0, z=0, entry=entry)

        rows = {(0, 0): row('move', -5), (0, 1): row('wait_object', entry=90), (0, 2): row('move', 5)}
        locks = {90: (11, 0)}
        objects = {90: [(0, 0, 0)]}
        self.assertEqual(lock_gaps('test', rows, objects, locks, ()), [('test', 90, 11, 0, 0, 2)])
        rows[0, 1]['kind'] = 'open'
        self.assertEqual(lock_gaps('test', rows, objects, locks, ()), [])

    def test_blackrock_gate_has_an_appended_key_rule(self):
        found = [row for row in shipped_lock_gaps(['blackrock_depths']) if row[1] == 170560 and row[4] == 5]
        self.assertEqual(found, [])


if __name__ == '__main__':
    unittest.main()
