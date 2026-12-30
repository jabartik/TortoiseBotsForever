"""Check the shipped route data and the shared follow and station hold."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_plan_rows_forever as plans


ROOT = Path(__file__).resolve().parents[2]


def hop_chains(rows):
    leg = None
    hops = []
    for (row_leg, seq), row in sorted(rows.items()):
        hop = row['kind'] == 'move_hop_exact'
        gather = row['kind'] == 'move' and int(row['flags']) & 64
        if row_leg != leg or not (hop or gather):
            if len(hops) >= 3:
                yield leg, hops
            leg, hops = row_leg, []
        if hop:
            hops.append(seq)
    if len(hops) >= 3:
        yield leg, hops


class HopChainWaitTest(unittest.TestCase):
    def test_shipped_plans_have_only_the_known_hop_chains(self):
        shipped = plans.shipped()
        self.assertTrue(shipped)
        chains = []
        for plan in sorted(shipped):
            rows, _ = plans.final_plan(plan)
            chains.extend(f'{plan}, leg {leg}, rows {hops}' for leg, hops in hop_chains(rows))
        self.assertEqual(chains, ['razorfen_kraul, leg 0, rows [26, 28, 30, 32, 34]',
                                  'razorfen_kraul, leg 0, rows [50, 52, 54, 56, 58]'], '\n'.join(chains))

    def test_follow_and_station_use_the_shared_hold(self):
        ai = (ROOT / 'ai/playerbot/PlayerbotAI.cpp').read_text()
        hold = ai.split('bool PlayerbotAI::PartyHoldFollow(', 1)[1].split('bool PlayerbotAI::PartyReturnMarkActive', 1)[0]
        self.assertIn('TortoiseBots::run::HopChainHoldsFollow(bot)', hold)
        self.assertIn('bool hold = hopChain ||', hold)
        self.assertIn('followShutDoor.pointSplineId', hold)
        host = (ROOT / 'forever/src/host/run/TbRun.cpp').read_text()
        gate = host.split('bool HopChainHoldsFollow(Player* bot)', 1)[1].split('\n}', 1)[0]
        for check in ('DungeonRun::HopChainHoldsFollow(rec->run)', '!PartyHasPlayer(', '!PartyInCombat('):
            self.assertIn(check, gate)
        follow = (ROOT / 'ai/playerbot/strategy/actions/FollowActions.cpp').read_text()
        for action in ('FollowAction', 'FormationStationAction'):
            useful = follow.split(f'bool {action}::isUseful()', 1)[1].split('\nbool ', 1)[0]
            self.assertIn('ai->PartyHoldFollow(', useful)


if __name__ == '__main__':
    unittest.main()
