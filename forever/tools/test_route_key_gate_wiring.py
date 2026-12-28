import unittest
from pathlib import Path

import test_plan_rows_forever as plans


ROOT = Path(__file__).resolve().parents[2]


class RouteKeyGateWiring(unittest.TestCase):
    def test_west_walks_across_the_same_lock_in_both_directions(self):
        rows, _ = plans.final_plan('dire_maul_west')
        points = [(float(rows[2, seq]['x']), float(rows[2, seq]['y'])) for seq in (4, 5, 14, 15)]
        self.assertEqual(points, [(47.281, 497.762), (49.133, 525.067), (49.133, 525.067), (47.281, 497.762)])
        host = (ROOT / 'forever/src/host/run/TbRunDoorWatch.cpp').read_text()
        self.assertIn('ReadRouteKeyGate(rec, lead, f, nowMs)', host)
        self.assertIn('DoorCrossedBySegment(door, lead->GetPhaseShift()', host)
        self.assertIn('tasks::WalkHeldGate(member, door, box', host)
        self.assertIn('tasks::ClickHeldGate(opener, door, lead, true)', host)

    def test_missing_key_pauses_the_bot_led_walk(self):
        source = (ROOT / 'runtime/DungeonRunPolicy.h').read_text()
        hold = source.split('inline bool ClickGateHoldTick(', 1)[1].split('TB_RUN_FN', 1)[0]
        self.assertIn('Pause(r, f.clickGateMissingKey)', hold)


if __name__ == '__main__':
    unittest.main()
