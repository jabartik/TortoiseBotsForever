#!/usr/bin/env python3
"""Check the hired companion's Group Loot release on the world thread."""

import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text()
LOOT = (ROOT / "forever/src/host/TbLootHelpers.h").read_text()


class HireLootTurnWiring(unittest.TestCase):
    def test_death_hook_queues_and_world_update_releases(self):
        death = SCRIPTS.split("void OnUnitDeath(", 1)[1].split("// P2: the group events", 1)[0]
        tick = SCRIPTS.split("void OnBeforeMapsUpdate(", 1)[1].split("void OnShutdownInitiate(", 1)[0]
        self.assertIn("QueueHireLootTurn(victim->ToCreature())", death)
        self.assertIn("ReleaseHireLootTurns()", tick)
        self.assertNotIn("ReleaseHireLootTurns()", death)

    def test_release_is_only_for_a_hired_group_loot_turn_with_looting_disabled(self):
        self.assertIn("inline void ReleaseHireLootTurns()", LOOT)
        release = LOOT.split("inline void ReleaseHireLootTurns()", 1)[1].split("\n}\n", 1)[0]
        for guard in ("sPlayerbotAIConfig.hireLoot", "corpse->IsAlive()", "loot->loot_type != LOOT_CORPSE",
                      "loot->GetLootMethod() != GROUP_LOOT", "loot->isLooted()", "loot->roundRobinPlayer.IsEmpty()",
                      "ObjectAccessor::GetPlayer(*corpse, loot->roundRobinPlayer)", "IsHired(looter->GetGUID())"):
            self.assertLess(release.index(guard), release.index("DoLootRelease(loot)"), guard)

    def test_release_skips_opening_and_pickup(self):
        self.assertIn("inline void ReleaseHireLootTurns()", LOOT)
        release = LOOT.split("inline void ReleaseHireLootTurns()", 1)[1].split("\n}\n", 1)[0]
        self.assertIn("looter->GetSession()->DoLootRelease(loot)", release)
        for call in ("SendLoot(", "OnLootOpened(", "HandleLootOpcode(", "LootMoney(", "StoreLootItem("):
            self.assertNotIn(call, release)


if __name__ == "__main__":
    unittest.main()
