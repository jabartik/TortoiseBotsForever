"""Wiring checks for the player-floor rule (#1319); the rule is tools/test_leader_floor_policy.cpp.

The scope is a real player's party and never a bot-led run; the formation station and every follow walk ask it.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"
REACH = (ACTIONS / "ReachTargetActions.cpp").read_text()
MOVE = (ACTIONS / "MovementActions.cpp").read_text()
FOLLOW = (ACTIONS / "FollowActions.cpp").read_text()
TRIGGERS = (ROOT / "ai/playerbot/strategy/triggers/RangeTriggers.h").read_text()


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class LeaderFloorWiringTest(unittest.TestCase):
    def test_scope_is_a_real_players_party_outside_bot_led_runs(self):
        scope = body(REACH, "bool ai::LeaderFloorRuleApplies(")
        for key in ("TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed", "FormationPlayerLead(ai, bot, leader)",
                    "bot->InBattleground()", "bot->GetTransport()", "bot->IsInWater()"):
            self.assertIn(key, scope)
        for name in ("float ai::LeaderFloorApartYd(", "bool ai::LeaderFloorPlaceRefused("):
            self.assertIn("ai::LeaderFloorRuleApplies(ai, bot, leader)", body(REACH, name))

    def test_the_height_is_asked_before_the_scope(self):
        apart = body(REACH, "float ai::LeaderFloorApartYd(")
        self.assertLess(apart.index("ai::LeaderFloorApart("), apart.index("LeaderFloorRuleApplies("))

    def test_the_station_asks(self):
        station = body(TRIGGERS, "class FormationStationTrigger", "class ExitFollowTrigger")
        self.assertIn("botStillSinceSettle && !(apartYd > 0.0f)", station)
        self.assertLess(station.index("FormationStationInReach("), station.index("ai::LeaderFloorPlaceRefused("))
        self.assertLess(station.index("ai::LeaderFloorPlaceRefused("), station.index("FormationStationTick("))
        self.assertIn("}, apartYd);", station)

    def test_every_follow_walk_asks(self):
        follow = body(MOVE, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        at = follow.index("ai::LeaderFloorPlaceRefused(")
        self.assertLess(follow.index("ai::LeaderFloorRuleApplies(ai, bot, target)"), at)
        self.assertLess(at, follow.index("Unit* currentTarget = sServerFacade.GetChaseTarget(bot);"))
        self.assertIn("MoveTo2(WorldPosition(target)", follow[at:at + 400])
        self.assertEqual(FOLLOW.count("!ai::LeaderFloorPlaceRefused("), 2)
        self.assertIn("ai::LeaderFloorApartYd(ai, bot, followTarget) > 0.0f", body(FOLLOW, "bool FollowAction::isUseful()"))


if __name__ == "__main__":
    unittest.main()
