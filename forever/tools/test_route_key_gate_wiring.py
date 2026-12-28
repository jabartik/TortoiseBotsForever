import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import test_plan_rows_forever as plans
from test_door_watch_wiring import function_body


ROOT = Path(__file__).resolve().parents[2]
HOST = 'forever/src/host/run/TbRunDoorWatch.cpp'
POLICY = 'runtime/DungeonRunPolicy.h'
REACH = 'ai/playerbot/strategy/actions/ReachTargetActions.cpp'


def body(path, signature):
    return function_body((ROOT / path).read_text(), signature)


class RouteKeyGateWiring(unittest.TestCase):
    def test_wipe_drops_the_door_until_the_next_walk(self):
        recovery = body(POLICY, r'bool ClickGateRecoveryDue\(')
        for reason in ('f.dead > f.absentNames.size()', 'r.regroup', 'r.walkBack', 'r.walkBackDue',
                       'WipeReturnInFlight(r)'):
            self.assertIn(reason, recovery)
        hold = body(POLICY, r'bool ClickGateHoldTick\(')
        self.assertRegex(hold, r'ClickGateRecoveryDue\(r, f\)[^\{]*\{[^}]*if \(r.clickGateHeld\)')
        self.assertLess(hold.index('r.clickGateHeld = r.clickGateStayed = false'), hold.index('r.clickGateHeld = true'))
        read_hold = body(HOST, r'void ReadClickGateHold\(')
        recovery_check = read_hold.index('ClickGateRecoveryDue(rec.run, f)')
        reset = read_hold.index('rec.routeKeyGate.reset()', recovery_check)
        self.assertLess(reset, read_hold.index('ReadRouteKeyGate('))
        host_gate = body(HOST, r'bool ReadRouteKeyGate\(')
        far = host_gate.index('> kRouteKeyGateRangeYd')
        self.assertLess(host_gate.index('gate.reset()', far), host_gate.index('gate = FindRouteKeyGate('))

    def test_resume_clears_the_timed_out_door_before_the_walk_back(self):
        resume = body(POLICY, r'bool Resume\(Run&')
        self.assertLess(resume.index('BeginRegroup(r)'), resume.index('r.walkBackDue ='))
        read_hold = body(HOST, r'void ReadClickGateHold\(')
        self.assertLess(read_hold.index('TakeRouteKeyGateVeto('), read_hold.index('ClickGateRecoveryDue(rec.run, f)'))
        self.assertRegex(read_hold, r'if \(DungeonRun::ClickGateRecoveryDue\(rec.run, f\)\)\s*\{\s*'
                         r'rec\.routeKeyGate\.reset\(\);\s*return;')

    def test_offline_or_distant_member_does_not_block_opening(self):
        facts = body('forever/src/host/run/TbRunFactsPure.h', r'void RollUpParty\(')
        self.assertIn('++f.dead;', facts)
        self.assertIn('f.absentNames.push_back(e.name)', facts)
        host_gate = body(HOST, r'bool ReadRouteKeyGate\(')
        self.assertNotIn('if (f.dead ||', host_gate)
        self.assertRegex(host_gate, r'if \(!GateMemberHere\(member, lead\)[\s\S]*?> kRouteKeyGateRangeYd\)\s*'
                         r'\{\s*allRead = false;\s*continue;')
        self.assertIn('if (expired && !allRead)', host_gate)
        self.assertLess(host_gate.index('if (expired && !allRead)'), host_gate.index('f.clickGateName ='))
        self.assertIn('if (!rec.run.clickGateStayed || f.clickGateExpired)', host_gate)

    def test_side_door_needs_a_refusal_on_the_walked_route(self):
        find = body(HOST, r'std::optional<RouteKeyGate> FindRouteKeyGate\(')
        self.assertNotIn('row.x', find)
        self.assertIn('GetGameObject(refused)', find)
        scan = body(REACH, r'bool WalkCrossesShutDoor\(')
        self.assertIn('crosses(route[i - 1], route[i])', scan)
        veto = body(REACH, r'static bool RunRouteDoorVetoed\(')
        self.assertIn('FirstShutDoorOnRoute(bot, gates, route', veto)
        self.assertIn('NoteRunRouteDoorVeto(ai, bot, *spot, action, recover && running)', veto)
        note = body(REACH, r'void NoteRunRouteDoorVeto\(')
        self.assertIn('walk == "return to stay position" || walk == "come"', note)
        self.assertIn('ai->RunHoldActive()', note)
        take = body(HOST, r'ObjectGuid TakeRouteKeyGateVeto\(')
        self.assertIn('routeRow != rec.run.step', take)

    def test_west_walks_across_the_same_lock_in_both_directions(self):
        rows, _ = plans.final_plan('dire_maul_west')
        points = [(float(rows[2, seq]['x']), float(rows[2, seq]['y'])) for seq in (4, 5, 14, 15)]
        self.assertEqual(points, [(47.281, 497.762), (49.133, 525.067), (49.133, 525.067), (47.281, 497.762)])
        host = (ROOT / 'forever/src/host/run/TbRunDoorWatch.cpp').read_text()
        self.assertIn('ReadRouteKeyGate(rec, lead, f, nowMs, refused)', host)
        self.assertIn('GetGameObject(refused)', host)
        self.assertIn('tasks::WalkHeldGate(member, door, box', host)
        self.assertIn('tasks::ClickHeldGate(opener, door, lead, true)', host)

    def test_missing_key_pauses_the_bot_led_walk(self):
        source = (ROOT / 'runtime/DungeonRunPolicy.h').read_text()
        hold = source.split('inline bool ClickGateHoldTick(', 1)[1].split('TB_RUN_FN', 1)[0]
        self.assertIn('Pause(r, f.clickGateMissingKey)', hold)


if __name__ == '__main__':
    unittest.main()
