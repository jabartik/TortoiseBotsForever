#!/usr/bin/env python3
"""Check that pool selection and the walk's path reach the existing run readers."""
import unittest
from pathlib import Path

RUN = Path(__file__).resolve().parents[1] / 'src' / 'host' / 'run'
HOST = (RUN / 'TbRunFacts.cpp').read_text()
FACTS = (RUN / 'TbRunFactsPure.h').read_text()
INDEX = (RUN / 'TbPlanUnits.cpp').read_text()


class RunSpawnPools(unittest.TestCase):
    def test_configured_formation_alternates_do_not_make_its_read_unknown(self):
        formation = HOST.split('FormationStealth ReadFormationStealth(', 1)[1].split('void RestoreRangedOpener(', 1)[0]
        self.assertIn('!UnselectedRandomSpawn(map, spawnId)', formation)

    def test_stand_pool_absence_is_known_before_formation_read(self):
        stand = HOST.split('bool StandPullOwn(ai::PlanStep const& step', 1)[1].split('bool AwayRoute(', 1)[0]
        slot = stand.split('for (std::uint32_t spawnId : spawnIds)', 1)[1]
        condition = 'standPullRow && !creature && !respawnPending && UnselectedRandomSpawn(_c.map, spawnId)'
        self.assertIn(condition, slot)
        absent = slot.split(condition, 1)[1].split('continue;', 1)[0]
        self.assertIn('kFormationSpawnTag', absent)
        self.assertNotIn('o.unread', absent)
        self.assertLess(slot.index(condition), slot.index('noteFormation('))

    def test_walk_only_adds_random_pool_members_on_a_complete_path(self):
        hop = HOST.split('void HopCandidates(', 1)[1].split('bool GroundUnder(', 1)[0]
        self.assertIn('IsRandomCreaturePool(', hop)
        self.assertIn('!walk->incomplete', hop)
        self.assertIn('DungeonRun::SegmentDistance(', hop)
        self.assertIn('!nearPoint && !nearLead && !h.onPoolWalk', FACTS)
        self.assertIn('pool->MaxLimit == 1', INDEX)
        self.assertIn('count->second > 1', INDEX)


if __name__ == '__main__':
    unittest.main()
