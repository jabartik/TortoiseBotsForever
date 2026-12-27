"""Wiring pins for AiPlayerbot.SharedEnemyScan: the pure rule (ai/playerbot/SharedEnemyScanPolicy.h, exercised by
tools/test_shared_enemy_scan.cpp) keeps a scan on its own map and instance copy only if the live code stamps both. The stored
scan is one per bot, not one per party.

Run: python3 -m unittest tools/test_shared_enemy_scan_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
AI = ROOT / "ai/playerbot"
ACTIVITY = (AI / "PlayerbotAIActivity.cpp").read_text()
ENGINE = (AI / "PlayerbotAI.cpp").read_text()
HEADER = (AI / "PlayerbotAI.h").read_text()
VALUE = (AI / "strategy/values/PossibleTargetsValue.cpp").read_text()


def body(text, start):
    i = text.index(start)
    return text[i:text.index("\n}\n", i)]


class SharedEnemyScanWiring(unittest.TestCase):
    def test_a_read_says_where_the_bot_is(self):
        read = body(ACTIVITY, "ai::EnemyScanRead PlayerbotAI::NewEnemyScanRead(")
        for fact in ("read.mapId = bot->GetMapId();", "read.instanceId = bot->GetInstanceId();",
                     "read.transition = transitionGeneration;"):
            self.assertIn(fact, read)

    def test_the_stored_scan_keeps_that_place(self):
        units = body(VALUE, "void PossibleTargetsValue::SharedUnits(")
        self.assertIn("EnemyScanStamp{ read.nowMs, read.update, read.mapId, read.instanceId, sharedRange, read.transition }",
                      units)

    def test_the_store_is_the_bots_own(self):
        self.assertRegex(HEADER, r"(?m)^\s+EnemyScanStore m_enemyScan;")
        self.assertNotRegex(HEADER, r"static\s+EnemyScanStore")

    def test_a_stored_unit_is_checked_again(self):
        units = body(VALUE, "void PossibleTargetsValue::SharedUnits(")
        stored = units[units.index("plan == EnemyScanPlan::UseStored"):units.index("return;")]
        self.assertIn("ai->GetUnit(guid)", stored)
        self.assertIn("bot->GetPhaseShift()", stored)
        self.assertIn("inRange, targets", stored)

    def test_an_acknowledged_teleport_forgets_the_scan(self):
        acked = body(ENGINE, "void PlayerbotAI::NoteTeleportAcked()")
        self.assertIn("++transitionGeneration;", acked)
        self.assertIn("m_enemyScan.stamp = {};", acked)


if __name__ == "__main__":
    unittest.main()
