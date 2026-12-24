"""Wiring checks: a real player's party reads the formation slot against sleeping packs too.

Run: python3 -m unittest forever/tools/test_formation_player_slot_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
REACH = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
TRIGGERS = (ROOT / "ai/playerbot/strategy/triggers/RangeTriggers.h").read_text()
LAST_MOVE = (ROOT / "ai/playerbot/strategy/values/LastMovementValue.h").read_text()


def read_body():
    body = REACH[REACH.index("void ai::FormationIdlePacksRead("):]
    return body[:body.index("\n}\n")]


class PlayerSlotWiringTest(unittest.TestCase):
    def test_the_leader_is_handed_to_both_reads(self):
        station = TRIGGERS[TRIGGERS.index("class FormationStationTrigger"):]
        self.assertEqual(station.count("FormationIdlePacksRead(ai, bot, followTarget, idle);"), 2)

    def test_the_rule_picks_the_read(self):
        read = read_body()
        self.assertIn("ai::FormationPackRuleFor(", read)
        self.assertIn("TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed", read)
        self.assertIn("FormationPlayerLead(ai, bot, leader)", read)
        # the bot-led read is the old one, whole and every tick
        self.assertLess(read.index("StandLeashIdlePacksOf(ai, bot, out);"), read.index("FormationPackReadDue("))

    def test_a_players_party_reads_once_a_second_and_a_capped_list(self):
        read = read_body()
        due = read[read.index("FormationPackReadDue("):]
        self.assertLess(due.index("ai::FormationPackNearest("), due.index("StandPullIdlePackRadius(ai, bot, guid)"))
        self.assertIn("ai::FormationPlayerPack(", due)
        self.assertIn("formationPacks = other.formationPacks;", LAST_MOVE)

    def test_a_players_refused_bot_takes_the_side_away_from_the_pack(self):
        follow = (ROOT / "ai/playerbot/strategy/actions/FollowActions.cpp").read_text()
        at = follow.index("if (station.slotRead != FormationSlotRead::Clear && station.formation == formation->GetSerial())")
        refused = follow[at:follow.index("formation->getOffset()", at)]
        self.assertIn("ai::FormationPackReadLive(", refused)
        self.assertIn("ai::FormationAwaySpot(", refused)
        self.assertIn("ai->StopMoving();", refused)


if __name__ == "__main__":
    unittest.main()
