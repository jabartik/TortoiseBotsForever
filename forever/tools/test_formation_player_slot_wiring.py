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
        # One scope helper for both bundles: Q's FormationStationPlayerLedApplies through its glue.
        self.assertIn("FormationPlayerLedScope(ai, bot)", read)
        self.assertIn("FormationStationPlayerLedApplies(", REACH)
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

    def test_a_players_refused_bot_takes_the_side_away_or_stops_keeps_its_meal(self):
        # One spot helper (Q's back spot) carries O's away-side cases: nearest pack that sees the player, 45 or 90 off.
        policy = (ROOT / "ai/playerbot/FormationStationPolicy.h").read_text()
        back = policy[policy.index("inline bool FormationStationBackSpot("):]
        back = back[:back.index("\n    }\n")]
        self.assertIn("std::atan2(leaderY - packs[nearest].y, leaderX - packs[nearest].x)", back)
        self.assertIn("sees(packs[p], leaderX, leaderY, leaderZ)", back)
        self.assertIn("std::cos(away + turn)", back)
        # FollowAction stops once for NoSpot, holds the meal through isUseful, and looks again soon.
        follow = (ROOT / "ai/playerbot/strategy/actions/FollowActions.cpp").read_text()
        at = follow.index("if (stationStop)")
        stopped = follow[at:follow.index("else if (station.slotRead", at)]
        self.assertIn("StopMoving", stopped)
        self.assertIn("SetDuration(ai->GetAIInternalUpdateDelay());", stopped)
        self.assertIn("moved = true;", stopped)
        refused = follow[follow.index("if (station.slotRead != FormationSlotRead::Clear && station.formation == formation->GetSerial())"):]
        refused = refused[:refused.index("formation->getOffset()")]
        self.assertIn('moved = Follow(followTarget, ai->GetRange("follow"), static_cast<float>(M_PI));', refused)
        self.assertIn("FormationStationStopHoldsFollow(PlayerLedFormationStop(ai, bot, followTarget, formation),", follow)
        self.assertNotIn("FormationAwaySpotKept", follow)
        # The spot behind the player asks the pack check too, also from far behind him; a walking player is followed.
        self.assertLess(refused.index("FormationPackReadLive(read,"), refused.index("backClear = ai::FormationFallbackClear("))
        self.assertIn("!sServerFacade.isMoving(followTarget)", refused)
        self.assertLess(refused.index("if (backClear)"), refused.index("moved = Follow(followTarget,"))

    def test_the_check_counts_only_for_a_player_who_stands(self):
        station = TRIGGERS[TRIGGERS.index("class FormationStationTrigger"):]
        due = station.index("if (FormationPlayerStandDue(ai, bot, followTarget))")
        self.assertIn("memory.settled = false;", station[due:due + 200])
        self.assertLess(due, station.index("FormationIdlePacksRead(ai, bot, followTarget, idle);"))
        self.assertLess(due, station.index("leaderStillSinceSettle &&"))
        read = read_body()
        self.assertLess(read.index("formationStand.stands"), read.index("FormationPackReadDue("))
        self.assertIn("formationStand = other.formationStand;", LAST_MOVE)


if __name__ == "__main__":
    unittest.main()
