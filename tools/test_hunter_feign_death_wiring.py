"""One Feign Death check for every Feign Death a bot casts in combat.

A hunter who is alone on an enemy's threat list ends the fight when he feigns.
The check reads the threat lists (not the attackers: a dummy or a boss without
a victim counts too), and the threat drop, the traps and the immune-boss
victim's escape all ask it.

Run: python3 -m unittest tools/test_hunter_feign_death_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ACTION = ROOT / "ai/playerbot/strategy/hunter/HunterActions.cpp"
ACTION_H = ROOT / "ai/playerbot/strategy/hunter/HunterActions.h"
FACTS = ROOT / "forever/src/host/TbFeignDeath.h"
ESCAPE = ROOT / "forever/src/slice/SliceVictimEscape.cpp"


def body(path, signature):
    code = path.read_text()
    start = code.index(signature)
    return code[start:code.index("\n}\n", start)]


class HunterFeignDeathWiringTest(unittest.TestCase):
    def test_threat_drop_asks(self):
        self.assertIn("FeignDeathKeepsFight(bot)", body(ACTION, "bool CastFeignDeathAction::isUseful"))

    def test_traps_ask_walking_or_not(self):
        fn = body(ACTION, "bool TrapOnTargetAction::isUseful")
        self.assertIn("return TortoiseBots::FeignDeathKeepsFight(bot);", fn)
        self.assertNotIn("return true;", fn)
        # No trap action goes past the base's check.
        self.assertIn("bool isUseful() override;", ACTION_H.read_text().split("class TrapOnTargetAction", 1)[1]
                      .split("class TrapOnCcTargetAction", 1)[0])

    def test_victim_escape_asks(self):
        fn = body(ESCAPE, "VictimEscapeReady ReadyOf(Player* member)")
        self.assertIn("FeignDeathKeepsFight(member)", fn)

    def test_reads_the_threat_lists_not_the_attackers(self):
        code = FACTS.read_text()
        self.assertIn("GetThreatenedByMeList()", code)
        self.assertIn("GetUnsortedThreatList()", code)
        self.assertIn("IsInSameRaidWith(owner)", code)
        self.assertNotIn("getAttackers", code)
        self.assertNotIn("enemy->GetVictim", code)


if __name__ == "__main__":
    unittest.main()
