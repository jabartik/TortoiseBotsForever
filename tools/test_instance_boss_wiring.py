"""One rule for "is this a boss of its instance" (ai/playerbot/InstanceBoss.h).

Creature::IsDungeonBoss() answers false for every creature: the core strips the dungeon-boss flag from creature_template
when it loads it. The dashboard and the raid chat's boss-down line ask our rule instead: the boss rank, or our boss
list (`ai_dungeon_boss` and the plans' boss steps).

Run: python3 -m unittest tools/test_instance_boss_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text()


class InstanceBossWiring(unittest.TestCase):
    def test_the_rule_is_the_rank_or_our_boss_list(self):
        rule = read("ai/playerbot/InstanceBoss.h")
        self.assertIn("creature->isWorldBoss()", rule)
        self.assertIn("DungeonPlanSnapshot()->IsBossEntry(creature->GetMapId(), creature->GetEntry())", rule)
        self.assertNotIn("->IsDungeonBoss()", rule)

    def test_dashboard_asks_the_rule_and_stays_buildable_without_the_engine(self):
        text = read("forever/src/TbDashboard.cpp")
        self.assertNotIn("->IsDungeonBoss()", text)
        self.assertEqual(text.count("DashBoss("), 4)  # the helper and its three users
        start = text.index('#include "ai/playerbot/InstanceBoss.h"')
        self.assertIn("#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1", text[start - 80:start])
        body = text[text.index("bool DashBoss(Creature const* creature)"):]
        body = body[:body.index("\n}\n")]
        self.assertIn("#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1", body)
        self.assertIn("ai::IsInstanceBoss(creature)", body)
        self.assertIn("creature->isWorldBoss()", body)

    def test_raid_chat_calls_a_dungeon_boss_down(self):
        text = read("forever/src/host/TbHostRaidChat.cpp")
        self.assertNotIn("->IsDungeonBoss()", text)
        self.assertIn("if (!ai::IsInstanceBoss(victim))", text)


if __name__ == "__main__":
    unittest.main()
