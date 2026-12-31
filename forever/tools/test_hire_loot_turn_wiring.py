#!/usr/bin/env python3
"""Check the hired companion's Group Loot release on the world thread."""

import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text()
LOOT = (ROOT / "forever/src/host/TbLootHelpers.h").read_text()
TURN_HEADER = ROOT / "forever/src/host/TbHireLootTurn.h"
TURN_SOURCE = TURN_HEADER.with_suffix(".cpp")
CMAKE = (ROOT / "CMakeLists.txt").read_text()


class HireLootTurnWiring(unittest.TestCase):
    def test_scripts_use_only_the_loot_turn_declarations(self):
        includes = [line for line in SCRIPTS.splitlines() if line.startswith("#include ")]
        self.assertIn('#include "host/TbHireLootTurn.h"', includes)
        self.assertNotIn('#include "host/TbLootHelpers.h"', includes)
        header = TURN_HEADER.read_text()
        self.assertNotIn("#include", header)
        self.assertIn("void QueueHireLootTurn(Creature const* corpse);", header)
        self.assertIn("void ReleaseHireLootTurns();", header)

    def test_loot_window_helpers_do_not_depend_on_hire_loot_turn(self):
        for name in ("PlayerbotAIConfig.h", "HireLifecycle.h", "WorldThreadQueue.h", "QueueHireLootTurn"):
            self.assertFalse(name in LOOT, name)

    def test_loot_turn_source_is_slice_only(self):
        self.assertIn("/forever/src/*.cpp", CMAKE)
        slice_off = CMAKE.split("if(NOT TORTOISEBOTS_SLICE1)", 1)[1].split("\nelse()", 1)[0]
        self.assertIn("TbHireLootTurn", slice_off)

    def test_death_hook_queues_and_world_update_releases(self):
        death = SCRIPTS.split("void OnUnitDeath(", 1)[1].split("// P2: the group events", 1)[0]
        tick = SCRIPTS.split("void OnBeforeMapsUpdate(", 1)[1].split("void OnShutdownInitiate(", 1)[0]
        self.assertIn("QueueHireLootTurn(victim->ToCreature())", death)
        self.assertIn("ReleaseHireLootTurns()", tick)
        self.assertNotIn("ReleaseHireLootTurns()", death)

    def test_release_is_only_for_a_hired_group_loot_turn_with_looting_disabled(self):
        self.assertTrue(TURN_SOURCE.is_file())
        release = TURN_SOURCE.read_text().split("ReleaseHireLootTurns()", 1)[1]
        for guard in ("sPlayerbotAIConfig.hireLoot", "corpse->IsAlive()", "loot->loot_type != LOOT_CORPSE",
                      "loot->GetLootMethod() != GROUP_LOOT", "loot->isLooted()", "loot->roundRobinPlayer.IsEmpty()",
                      "ObjectAccessor::GetPlayer(*corpse, loot->roundRobinPlayer)", "IsHired(looter->GetGUID())"):
            self.assertLess(release.index(guard), release.index("DoLootRelease(loot)"), guard)

    def test_release_skips_opening_and_pickup(self):
        self.assertTrue(TURN_SOURCE.is_file())
        release = TURN_SOURCE.read_text().split("ReleaseHireLootTurns()", 1)[1]
        self.assertIn("looter->GetSession()->DoLootRelease(loot)", release)
        for call in ("SendLoot(", "OnLootOpened(", "HandleLootOpcode(", "LootMoney(", "StoreLootItem("):
            self.assertNotIn(call, release)
        self.assertNotIn("looter->IsAlive()", release)
        self.assertNotIn("IsWithinDist", release)


if __name__ == "__main__":
    unittest.main()
