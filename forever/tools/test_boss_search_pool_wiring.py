#!/usr/bin/env python3
"""The boss search: an unspawned pool row is no unread spot, and a dead alternate spawn proves nothing from a partial search.
Run: python3 -m unittest forever/tools/test_boss_search_pool_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text()


class BossSearchPoolWiringTest(unittest.TestCase):
    def test_the_glue_marks_the_unspawned_pool_row(self):
        facts = text("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("o.inactive = sPoolMgr->IsPartOfAPool<Creature>(spawnId) != 0 && !c.map->GetPoolData().IsSpawnedObject<Creature>(spawnId);", facts)
        self.assertIn("if (!s.gridLoaded && !s.inactive)", text("forever/src/host/run/TbRunFactsPure.h"))

    def test_an_alternate_spawn_needs_a_complete_search(self):
        self.assertIn("if (f.bossSearchRead && f.bossSearchDead && !f.bossSearchUnloaded && BossBodyCounts(r, f, s))", text("runtime/DungeonRunPolicy.h"))

if __name__ == "__main__":
    unittest.main()
