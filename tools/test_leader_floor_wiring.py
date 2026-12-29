"""Wiring checks for the player-floor rule (#1319); the rule is tools/test_leader_floor_policy.cpp.

The scope is a real player's party and never a bot-led run; the formation station asks it, and the walks record their
wanted place only when a trace runs.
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
        scope = body(REACH, "static bool LeaderFloorScope(")
        for key in ("TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed", "FormationPlayerLead(ai, bot, leader)",
                    "bot->InBattleground()", "bot->GetTransport()", "bot->IsInWater()"):
            self.assertIn(key, scope)

    def test_the_height_is_asked_before_the_scope(self):
        apart = body(REACH, "float ai::LeaderFloorApartYd(")
        self.assertLess(apart.index("ai::LeaderFloorApart("), apart.index("LeaderFloorScope("))

    def test_a_route_that_stops_short_is_no_way(self):
        route = body(REACH, "float IdleClearRouteYd(")
        self.assertIn("*end = path.size() < 2 ? from : path.back();", route)
        apart = body(REACH, "float ai::LeaderFloorApartYd(")
        self.assertIn("IdleClearRouteYd(bot, leader, &end)", apart)
        self.assertIn("ai::LeaderFloorRoute{", apart)

    def test_the_station_asks_and_walks_to_the_player_after_giving_up(self):
        station = body(TRIGGERS, "class FormationStationTrigger", "class ExitFollowTrigger")
        self.assertIn("!(apartYd > 0.0f) && (memory.gaveUp || botStillSinceSettle)", station)
        self.assertLess(station.index("FormationStationWalksToLeader("), station.index("formation->GetLocation()"))
        self.assertIn("}, apartYd, correcting);", station)
        due = station[station.index("FormationStationWalksToLeader("):station.index("formation->GetLocation()")]
        for key in ("memory.slotX = leaderX;", "memory.slotY = leaderY;", "memory.slotFresh = true;",
                    "memory.wantWalk = true;", "return true;"):
            self.assertIn(key, due)

    def test_the_trace_record_costs_nothing_without_a_trace(self):
        note = body(MOVE, "void ai::NoteFollowPlace(")
        self.assertLess(note.index("Active()"), note.index("NoteFollowPlace(bot,"))
        follow = body(MOVE, "bool MovementAction::Follow(Unit* target, float distance, float angle)")
        at = follow.index('ai::NoteFollowPlace(bot, target, spotX, spotY, spotZ, "follow");')
        self.assertIn("RunTraceService::Instance().Active()", follow[at - 400:at])
        for why in ("follow-trail", "follow-rescue", "follow-hold"):
            self.assertIn(why, FOLLOW)


if __name__ == "__main__":
    unittest.main()
